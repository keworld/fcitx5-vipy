# Kế hoạch tối ưu hiệu năng, độ trễ và tích hợp native Fcitx5

## 1. Mục tiêu

Tối ưu đường xử lý gõ tiếng Việt để giảm độ trễ mỗi phím và chi phí cập nhật
preedit, đồng thời bảo đảm addon hoạt động đúng theo vòng đời và API của
Fcitx5. Chỉ giữ thay đổi hiệu năng khi benchmark cùng workload cho thấy cải
thiện có thể lặp lại và các kiểm tra chức năng không hồi quy.

"Native với Fcitx5" trong kế hoạch này có nghĩa là:

* Giữ addon C++ `InputMethodEngineV2`, trạng thái theo từng input context và
  cách commit/preedit theo API Fcitx5; không chuyển xử lý sang tiến trình hay
  runtime bên ngoài.
* Xử lý key event, modifiers, reset, activate/deactivate, commit và preedit
  theo đúng vòng đời Fcitx5; không nuốt phím mà addon không xử lý.
* Dùng cấu hình, đường dẫn dữ liệu, addon metadata và cơ chế cài đặt của
  Fcitx5/distro một cách nhất quán.
* Không đồng nhất “native” với `-march=native`: tùy chọn đó phụ thuộc CPU máy
  build và không phù hợp làm mặc định cho package phân phối.

Không đặt trước mục tiêu phần trăm tăng tốc. Các số liệu thu được bên dưới là
engine-only, không phải độ trễ hiển thị Fcitx/client. Thử rewrite `finalOf()`
và cờ native/LTO không cho kết quả đủ nhất quán; tối ưu đường dữ liệu Unicode
nội bộ sau đó giảm latency engine rõ rệt và được giữ theo benchmark lặp.

## 2. Hiện trạng đã xác minh

| Khu vực | Hiện trạng trong mã | Ý nghĩa cho kế hoạch |
| ------- | ------------------- | -------------------- |
| Fcitx engine | `VietnameseInputMethodEngine` kế thừa `fcitx::InputMethodEngineV2`; đăng ký `VipyState` qua `FactoryFor` và property của input context. | Giữ mô hình engine/state hiện tại trừ khi có bằng chứng API/vòng đời đang dùng sai. |
| Luồng phím | `VipyState::keyEvent()` lọc key release/modifier, ánh xạ `KeySym`, gọi `processKey()`, có thể commit và gọi cập nhật preedit. | Đo riêng engine thuần và toàn bộ đường adapter Fcitx; độ trễ đầu-cuối có thể nằm ngoài engine. |
| Cập nhật preedit | `updatePreedit()` reset input panel, tạo `fcitx::Text`, chọn client preedit theo capability rồi gọi update UI. | Đây là ứng viên cần đo chi phí; chưa được coi là bottleneck nếu chưa profiling. |
| Xử lý tiếng Việt | Biên engine/Fcitx vẫn nhận/trả UTF-8; nhánh phonology nội bộ dùng `u32string` khi đã decode để tra prefix/rhyme, còn ICU normalize trả trực tiếp code points thay vì round-trip kết quả qua UTF-8. | Benchmark cần bao gồm từ Telex/VNI có dấu và đường commit, không chỉ input ASCII đơn giản; tránh lặp encode/decode trong nested helpers. |
| Kiểm tra chính tả | `SyllableDict` là singleton; `FCITX_TELEX_DICT` override tìm kiếm, nếu không thì XDG/HOME dictionary được ưu tiên trước system/build paths. Không tìm thấy dictionary thì core `isValidWord()` chấp nhận mọi từ; Fcitx adapter phát cảnh báo một lần. | Benchmark truyền cùng một file dictionary tường minh; test path cô lập xác minh XDG, HOME, precedence và trường hợp thiếu file. |
| Macro | Nạp từ file và áp dụng khi commit; `VipyState::syncConfig()` gọi đặt file macro. | Đo riêng startup/config reload/commit có macro; không đưa I/O nạp file vào đường gõ nếu chưa có bằng chứng cần thiết. |
| InputSchema ↔ Engine | Engine chỉ đưa token ASCII một ký tự vào `match()` sau kiểm tra `asciiAlnum()`, nhưng Schema gọi ICU lowercase; Telex fallback và nhánh lone-W của Engine lại lowercase token lần nữa. | Fast-path ASCII có ICU fallback giữ semantics Unicode công khai; đo Telex/VNI và uppercase/lone-W cùng regression. |
| Cấu hình build | C++20; `-O3` được thêm mặc định; `-march=native` và LTO tùy chọn `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`, mặc định OFF. Phụ thuộc Fcitx5 Core/Utils, ICU và `rsvg-convert`. | So sánh build phải ghi rõ cấu hình; không mặc định bật cờ CPU-specific cho build phân phối. |
| Test | `vipy-vietnamese-regression` bao phủ Telex/VNI, dấu, macro, spell-check, auto-decompose, final endings và Backspace; thêm hai regression executable cho dictionary XDG/HOME/missing. | Bug commit raw stale sau Backspace đã sửa: khi raw không còn đáng tin, commit dùng nội dung composition hiện tại. |
| Fcitx cursor | `fcitx::Text::setCursor()` trong header Fcitx5 được định nghĩa theo byte; adapter dùng `preeditStr.size()`. | Giữ cách tính byte UTF-8 ở adapter. `ProcessResult` không cần mang preedit/cursor vì adapter lấy preedit trực tiếp từ engine và tự tính cursor đúng đơn vị. |

### Sơ đồ luồng xử lý phonology

```text
Fcitx KeyEvent
  -> VipyState::keyEvent (lọc release/modifier, KeySym -> key token)
  -> VietnameseInputMethod::processKey
       -> special key: commit/reset, Escape, Backspace, navigation
       -> ASCII key: raw_ += key
            -> literal đang mở: nối literal
            -> InputSchema::match(base_, key)
                 -> Tone: wordTone -> hasVowel + canGrow -> placeTone
                 -> Mark: stripTone + wordMark + vowelComponents
                           -> pair lookup + canPlaceMark/markPosition
                           -> placeMark hoặc ToggleMark/ToggleTone
                 -> None/LoneW
            -> canGrow(word + key) nếu action None
            -> reconstructCached(word)
                 -> reconstruction: bare -> wordMark/placeMark -> wordTone/placeTone
            -> sync(base_ + literal_) -> preedit_
  -> ProcessResult(consumed, commit)
  -> VipyState đọc engine.preedit(), gọi commitString/updatePreedit

Commit path:
  commitText -> dictionary validity (spell-check) hoặc isValidShape
             -> decomposition/raw fallback -> macro expansion
```

`isValidShape()` bắt đầu bằng `stripTone()`, mà bên trong đã NFD-normalize input
và NFC-normalize kết quả; không cần NFC-normalize input trước đó. Trái lại,
`validToneIndex()` cần NFC text vì chỉ số code point của nguyên âm được dùng
để thay dấu thanh, nên không được bỏ normalize ở đường đó mà không có chứng minh
tương đương riêng.

## 3. Nguyên tắc bắt buộc

1. Tuân thủ chu trình: **đo baseline → xác định bottleneck → ghi giả thuyết →
   thay đổi nhỏ nhất → đo lại cùng workload → quyết định giữ/bỏ**.
2. Trước mọi thử nghiệm hiệu năng, ghi cấu hình máy, OS/kernel, compiler, CMake
   build type/cờ, phiên bản Fcitx5/ICU, workload, dữ liệu dictionary/macro và
   số lần chạy.
3. Mỗi lần chỉ thay một biến hiệu năng có ý nghĩa; không gộp tối ưu ICU, cache,
   InputSchema dispatch, cập nhật UI và build flags trong một lượt.
4. Không thêm thư viện benchmark/runtime nếu C++ standard library và công cụ
   sẵn có đáp ứng phép đo. Benchmark không được chạy trong đường production.
5. Không giảm chính xác Telex/VNI, Unicode, commit, cursor, modifier, focus,
   reset hoặc preedit để đổi lấy số đo tốt hơn.
6. Bất kỳ bug chức năng được sửa trong quá trình này phải có regression test.
   Đặc biệt, xác minh kết quả Backspace/commit trước khi dùng đường đó làm
   correctness oracle cho benchmark.
7. Không dùng số đo benchmark engine thuần để tuyên bố độ trễ Fcitx đầu-cuối
   đã giảm; báo cáo riêng hai lớp.
8. Nếu kết quả không vượt dao động đo, không giữ độ phức tạp mới và không tuyên
   bố tối ưu.

## 4. Baseline trước khi sửa code

### 4.1 Ghi lại môi trường — đã đo

Môi trường baseline của lần triển khai:

| Thông tin | Giá trị cần ghi |
| --------- | --------------- |
| Máy | Intel Core i5-3570, 4 core/4 thread, RAM 15 GiB |
| Hệ điều hành | Arch Linux, kernel `6.18.54-1-lts-custom`, x86_64 |
| Toolchain | GCC 16.2.1, CMake 4.4.4, Ninja; linker GCC default |
| Fcitx/ICU | Fcitx5 Core/Utils 5.1.23; ICU 78.3 |
| Build benchmark | Release, GCC defaults plus project `-O3 -fvisibility=hidden -fvisibility-inlines-hidden`; no `-march=native`/LTO for portable run |
| Baseline test build | Existing `cmake-build-debug`: Debug (`-g`) plus project `-O3`, Ninja, `VIPY_ENABLE_NATIVE_OPTIMIZATIONS=OFF` |
| Dữ liệu benchmark | `FCITX_TELEX_DICT` ép tới `data/dict/vietnamese.cm.dict` (47,455 bytes); macro `data/dict/vietnamese.macro` (169 bytes). Dùng cùng dictionary tuyệt đối ở cặp baseline/candidate. |
| Tải hệ thống | CPU governor `schedutil`; CPU frequency báo 95% scaling. Kết quả được chạy xen kẽ baseline/candidate để giảm drift; không pin core. |

### 4.2 Benchmark engine thuần

Đã thêm executable `vipy-vietnamese-benchmark`, chỉ build khi bật
`VIPY_BUILD_BENCHMARKS`; nó không được link vào addon production và không đặt
assertion thời gian vào CTest. Harness dùng `std::chrono::steady_clock`, có thể
ghi raw samples qua `--raw-file`, và có `--startup-only` để đo constructor lạnh
trong process mới.

Đo các workload độc lập:

| ID | Workload | Hành động đo | Mục tiêu bắt được |
| -- | -------- | ------------ | ----------------- |
| B1 | Telex thường: `tieengs`, `dduowngf` | Thời gian từng `processKey()` và toàn chuỗi | Luồng gõ dấu phổ biến |
| B2 | VNI: `du7ng2`, `a8` | Từng phím và toàn chuỗi | Schema VNI, chữ số làm dấu |
| B3 | Chuỗi không tạo dấu / preedit literal | Gõ ký tự hợp lệ và ký tự chuyển literal | Chi phí nhánh thường và fallback |
| B4 | Backspace | Gõ từ có dấu rồi xóa 1 hoặc nhiều ký tự | Tái dựng, chuyển UTF-8/code point và tính đúng raw/preedit |
| B5 | Commit spell-check bật/tắt | Gõ rồi commit từ hợp lệ/không hợp lệ với dictionary được xác minh | Chi phí lookup positive/negative và nhánh commit |
| B6 | Macro bật/tắt | Commit trigger khi macro bật/tắt | Chi phí tra macro; không đo nhầm thời gian đọc file |
| B7 | Từ dài / nhiều lần xử lý dấu | Chuỗi cố định được ghi vào benchmark | Độ nhạy với độ dài và tail latency |

Protocol đã chạy: 5 batch warm-up, 30 batch đo, 100 chuỗi/batch; latency cho
từng `processKey()`, Backspace và commit được tách metric. Mỗi process cho
3,000+ mẫu cho hầu hết metric; các binary được chạy nhiều lượt xen kẽ baseline/
candidate.
Benchmark Release baseline/candidate được build với cùng compiler/cờ và ép
cùng dictionary bằng `FCITX_TELEX_DICT`. Không trộn workload thành một trung
bình chung. Tối ưu đường Unicode P004 và InputSchema P006 được chạy bảy cặp
xen kẽ; bỏ result payload dư thừa P005 được chạy 11 cặp xen kẽ. Mỗi lượt dùng
đúng protocol 5 warm-up + 30×100 chuỗi. Chi tiết median/p95 ghi ở
P004/P005/P006 và N010/N011/N012.

### 4.3 Đo đường Fcitx đầu-cuối

Fcitx5 5.1.23 đang chạy PID 25549, `fcitx5-remote -n` trả `vi-vipy`, và
`/proc/25549/maps` xác nhận module đang load từ `/usr/lib/fcitx5/vipy.so`.
Theo xác nhận của người dùng, gói đang cài được build từ trạng thái source
hiện tại bằng PKGBUILD tại `/home/keworld/test-aur/fcitx5-vipy-git/`; do đó
coi runtime là phiên bản source hiện tại. Build ID/SHA-256 khác với module
Release benchmark riêng là do đây là các lần build riêng, không phải bằng
chứng source khác nhau. Không restart/cài đè phiên người dùng.

Trong lượt đánh giá ngày 2026-10-03, không có `perf`, `strace`, `bpftrace`,
`xdotool` hay `ydotool`; chỉ truy vấn được tên IM và mapping module. Không
gắn debugger, không gửi phím tổng hợp vào ứng dụng người dùng. Vì vậy phép đo
đã hoàn tất cho engine source Release, nhưng event→adapter/UI/client latency
và pixel-display vẫn chưa đo được. `gprof -pg` có instrumentation intrusive
và chỉ dùng xếp hạng source hotspots, không phải latency thật hoặc phân bổ
event-to-UI.

Để hoàn tất E2E khi có harness input client cô lập, chạy addon trong một phiên
Fcitx5 kiểm thử riêng với client hỗ trợ client preedit và một client/đường
fallback dùng input panel nếu môi trường cho phép. Đo từ thời điểm nhận key
event đến khi commit/preedit được cập nhật bằng tracing/instrumentation tạm
thời tại `VipyState`; không để log đồng bộ/instrumentation đó trong production.
Ghi riêng:

* latency key event → kết thúc `processKey()`;
* latency key event → hoàn tất `updatePreedit()`/commit call;
* latency event → UI/client thực sự phản ánh preedit nếu harness Fcitx/client
  có thể quan sát được.

Không gọi thời điểm API trả về là thời điểm pixel đã hiển thị. Nêu rõ giới hạn
của từng điểm đo, client, capability preedit, số lần gõ và cách lấy timestamp.
Nếu không thể đo UI end-to-end tái lập, ghi rõ chưa có số liệu UI thay vì dùng
benchmark engine thay thế.

### 4.4 Baseline chức năng và build

Trước tối ưu:

1. Build đúng target theo CMake project hiện tại.
2. Chạy `ctest --test-dir <build-dir> --output-on-failure` và lưu kết quả.
3. Xác minh dictionary/macro test thực sự sử dụng dữ liệu dự kiến.
4. Lưu output preedit/commit của workload benchmark để đối chiếu sau sửa.
5. Kiểm tra manual trong Fcitx5 các luồng focus, client preedit/fallback,
   commit bằng Space/Enter/dấu câu, Escape, Backspace, navigation/modifier,
   đổi mode và config.

Đã build addon module và chạy regression trước/sau. Kiểm thử tương tác UI,
focus, config/mode và key forwarding trong một Fcitx instance cô lập chưa chạy;
không tuyên bố native end-to-end hoàn tất cho tới khi có harness/runtime riêng.

## 5. Các giai đoạn thực hiện

### Giai đoạn 0 — Chốt oracle chức năng và phép đo — hoàn tất

Đã xác nhận test cũ ghi rõ assertion commit `tieensfj` là symptom bug, không
phải output UX đúng. Oracle được chọn là khi Backspace đã làm raw keystrokes
không còn ánh xạ đáng tin cậy, commit phải dùng preedit hiện tại. Regression
được cập nhật theo quyết định này.

Benchmark B1–B7 được thêm, data path được cố định cho phép so sánh, regression
baseline pass. Baseline engine thuần đã đo; Fcitx adapter/UI baseline vẫn thiếu
do không có phiên test cô lập.

**Kết quả:** Workload benchmark có output preedit được kiểm tra. Hai expected
value ban đầu sai đã ghi trong Failed Approaches F001 và được sửa trước baseline.

### Giai đoạn 1 — Xác định bottleneck bằng profiling — engine đã đo

Release benchmark được chạy với `gprof -pg` để xác định hotspot trong engine.
Baseline sampled run tổng 0.58s:

* `finalOf()` 17.24% self-time, 3,682,004 calls;
* ICU `unicode::normalize()` 15.52%, 3,181,559 calls;
* `onsetOf()` 10.00% trong profile rewrite candidate;
* `SyllableDict::load()` total 19.33ms có instrumentation.

`gprof` có function instrumentation và thay đổi workload/timing; các tỉ lệ trên
chỉ dùng để chọn thử nghiệm, không phải end-to-end attribution. Sau rewrite
candidate, `finalOf()` không còn trong top sampled functions, nhưng benchmark
engine không-instrument cho thấy kết quả không có lợi (Giai đoạn 2). Chưa có
profiler/tracing Fcitx UI, nên chưa xác định bottleneck adapter/UI.

**Kết quả:** Đạt cho engine; adapter/UI còn pending harness cô lập.

### Giai đoạn 2 — Tối ưu engine thuần theo số liệu — một thử nghiệm bác bỏ, một tối ưu giữ lại

**Observation:** `finalOf()` có 17.24% sampled self-time trong gprof Release
`-pg` và hơn 3.6 triệu lần gọi trên workload.

**Hypothesis:** Tránh cấp phát substring và binary search bằng cách so sánh
suffix trực tiếp sẽ giảm thời gian xử lý key.

**Change:** Thử rewrite `finalOf()` với direct character checks; thêm regression
cho các final `c/m/n/p/t/ch/nh/ng`. Code rewrite đã được revert; tests hình dạng
âm cuối vẫn được giữ vì tăng coverage và pass với implementation gốc.

**Measurement:** Năm lượt xen kẽ Release baseline/candidate, cùng GCC 16.2.1,
cùng `FCITX_TELEX_DICT`, 30 batch × 100 chuỗi. Median `tieengs` tăng từ
11,329 ns lên 11,557 ns (+2.01%); `dduowngf` 11,856 → 12,080 ns (+1.89%);
VNI `du7ng2` 8,976 → 9,133 ns (+1.75%). p95 cũng tăng ở ba workload này;
dải kết quả từng lượt chồng lấp và cho thấy không có cải thiện có thể lặp lại.

**Decision: REJECT.** Revert rewrite theo quy tắc optimization; không tuyên bố
engine nhanh hơn. Chi tiết nằm ở P001/F002 trong `IMPORTANT_NOTES.md`.

#### P004 — Giữ dữ liệu code point qua các helper phonology

**Observation:** `canGrow()` đưa dữ liệu qua `bare32()`, sau đó đổi các
substring `u32string` về UTF-8 để gọi `isOnsetPrefix()`/`isRhymePrefix()`;
`isRhymePrefix()` tiếp tục mã hóa/giải mã cho nucleus/vowel checks. Bên cạnh
đó `unicode::normalize()` chuyển output ICU thành UTF-8 rồi lại decode thành
code points. Đây là các lượt chuyển đổi trên đường chạy mỗi phím, không phải
chỉ data boundary Fcitx.

**Hypothesis:** Giữ prefix/rhyme checks trên `u32string` xuyên suốt, và đổi
output `Normalizer2` trực tiếp sang code points sẽ bỏ các vòng encode/decode
lặp, giảm median và p95 Telex/VNI mà không đổi API UTF-8 hay quy tắc Unicode.

**Change:** Thêm chuyển đổi helper `UnicodeString` ↔ `u32string`, normalize
trực tiếp sang code points, dùng bare prefix/rhyme helpers trong `canGrow()`,
và bổ sung regression so sánh NFD của string-vs-codepoint inputs.

**Measurement:** Release GCC 16.2.1, project `-O3`, cùng dictionary/workload,
5 warm-up + 30×100 chuỗi, 7 cặp chạy xen kẽ. Telex `tieengs`: median
11,201→5,959 ns (-46.8%), p95 25,033→16,724 ns (-33.2%); `dduowngf` median
11,731→6,515 (-44.5%), p95 27,023→18,958 (-29.8%). VNI `du7ng2` median
8,869→5,337 (-39.8%), p95 21,573→15,758 (-27.0%); `a8` median
10,457→8,356 (-20.1%), p95 11,239→8,902 (-20.8%). Backspace median giảm
18.7%; long input giảm 45.6%. Plain literal tăng 3 ns (169→172 ns, +1.8%),
ở mức latency rất nhỏ. Các lượt đo có dải median không chồng lấp ở workload
Telex/VNI có dấu.

**Decision: KEEP.** Cải thiện lặp lại, rõ ràng ở luồng gõ dấu và tail latency;
regression tests/benchmark outputs pass. Đây chỉ là engine `processKey()`
latency, không phải Fcitx UI end-to-end.

Các cache reconstruction, bảng precompute phonology và dictionary lookup sẵn
có trong source không được mở rộng khi profile/benchmark chưa chứng minh lợi ích.

#### P005 — Thu gọn hợp đồng kết quả Engine → Adapter

**Observation:** Mỗi `processKey()` tạo `ProcessResult` bằng copy `preedit_` và
gọi `unicode::fromUtf8(preedit_)` để đếm code points. `VipyState::keyEvent()`
chỉ đọc `consumed`/`commit`; preedit được đọc riêng qua `engine_.preedit()`,
còn cursor được tính từ số byte UTF-8 tại adapter theo API Fcitx.

**Hypothesis:** Bỏ preedit/cursor khỏi result sẽ loại một copy và một lần
decode Unicode không được dùng trên mỗi key event; move commit string sẽ tránh
copy bổ sung trên nhánh commit.

**Change:** `ProcessResult` chỉ còn `consumed` và `commit`; hàm tạo kết quả move
commit, và caller kiểm thử/benchmark lấy preedit trực tiếp từ engine.

**Measurement:** Release GCC 16.2.1, project `-O3`, cùng bundled dictionary,
5 warm-up + 30×100 chuỗi, 11 cặp baseline/candidate xen kẽ. Median `tieengs`
5,958→5,816 ns (-2.4%; candidate thấp hơn ở 8/11 cặp);
`dduowngf` 6,543→6,345 ns (-3.0%; 9/11);
VNI `du7ng2` 5,328→5,252 ns (-1.4%; 8/11);
long input 2,997→2,908 ns (-3.0%; 11/11). P95 lần lượt +0.5%, 0%, -1.0%,
và +0.3%: không kết luận p95 cải thiện. Backspace median giảm dưới 1%.
`plain-literal` giảm 166→58 ns, nhưng mức tuyệt đối chỉ 108 ns.

**Decision: KEEP, narrowly.** Bỏ payload không dùng giảm chi phí trung bình
nhất quán ở text workloads mà không thay đổi commit/preedit behavior; không
tuyên bố cải thiện tail latency hay Fcitx end-to-end. Các phím gõ dấu còn tốn
khoảng 5–6 µs engine-only, phần lớn không nằm trong result assembly; cần profile
Fcitx adapter/UI riêng trước khi tối ưu `updatePreedit()`.

#### P006 — Tránh ICU lowercase cho key ASCII giữa Engine và InputSchema

**Observation:** Engine chỉ gọi `schema_->match()` với một phím ASCII
alphanumeric đã được `asciiAlnum()` kiểm tra. `InputSchema::match()` vẫn gọi
ICU lowercase để lookup map; với Telex, fallback Lone-W lại lowercase cùng
key, và Engine có thêm lowercase Unicode cho nhánh `lonePending_`.

**Hypothesis:** ASCII key có thể lower trực tiếp theo byte; chỉ giữ ICU cho
non-ASCII callers của public schema methods. So sánh `w`/`W` trực tiếp ở
Telex/Engine bỏ các lượt normalize lặp mà không đổi thứ tự ưu tiên Mark →
LoneW hoặc xử lý Unicode ngoài đường input thông thường.

**Change:** Thêm `lowerKey()` ASCII fast-path với fallback `unicode::lower()`;
áp dụng cho schema map lookups. Telex Lone-W và engine pending-W dùng so sánh
ASCII trực tiếp. Regression bao phủ Telex uppercase S/W, Lone-W fallback,
Unicode non-ASCII input, VNI và các hành vi Telex hiện hữu.

**Measurement:** Release GCC 16.2.1, project `-O3`, bundled dictionary,
5 warm-up + 30×100 chuỗi, 7 cặp chạy xen kẽ. Telex `tieengs` median
5,851→5,447 ns (-6.9%), p95 16,650→16,310 (-2.0%);
`dduowngf` median 6,322→6,089 (-3.7%), p95 18,843→18,508 (-1.8%);
VNI `du7ng2` median 5,229→4,968 (-5.0%), p95 15,392→15,139 (-1.6%);
`a8` median 8,291→8,132 (-1.9%), p95 8,787→8,554 (-2.7%). Commit workload
median giảm 4.8–8.5%; long input giảm 12.1% median. Plain literal thay đổi
-1 ns ở khoảng 57 ns median.

**Decision: KEEP.** Cải thiện cùng hướng trên Telex, VNI và commit; regression
phải chạy cả Debug (assertions hoạt động) lẫn Release. Đo vẫn là engine-only,
không bao gồm adapter/UI Fcitx.

#### P007 — Bỏ NFC đầu vào dư thừa trước `stripTone()` trong `isValidShape()`

**Observation:** `isValidShape()` gọi `nfc(s)` rồi gọi `stripTone()`. Nhưng
`stripTone()` phân rã đầu vào bằng NFD, bỏ tone combining marks, rồi dựng lại
NFC. NFC đầu tiên vì thế bị phân rã ngay và không ảnh hưởng kết quả.

**Hypothesis:** Gọi `stripTone(s)` trực tiếp bỏ một lượt ICU normalization,
giữ nguyên byte/codepoint sequence ở `noTone`, và giảm latency commit nhánh
spell-check tắt, nơi `commitText()` kiểm tra phonological shape.

**Change:** Bỏ `nfc(s)` ở đầu `isValidShape()`; giữ nguyên lower, bare shape,
onset/rhyme/final validation. Thêm regressions cho cùng từ tiếng Việt dạng
precomposed và NFD decomposed, cả shape hợp lệ lẫn không hợp lệ.

**Measurement:** Portable Release GCC 16.2.1, project `-O3`, 5 warm-up +
30×100 chuỗi, 7 cặp chạy xen kẽ. Commit spell-check tắt:
2,347→2,054 ns median (-12.48%), p95 2,477→2,133 ns (-13.89%), cải thiện cả
7/7 cặp. Commit macro 1,298→1,079 ns (-16.87%), p95 -16.79%; commit không
macro 1,288→1,046 ns (-18.79%), p95 -17.81%; đều cải thiện 7/7. Nhánh
spell-check bật vốn tra dictionary thay vì `isValidShape()` nên kết quả gần
như không đổi, đúng theo giả thuyết.

**Decision: KEEP.** Tương đương được củng cố bởi test NFD/NFC; lợi ích tập
trung đúng nhánh shape-validation commit, không gán tăng tốc cho các workload
không gọi hàm này.

#### P008 — Đo lại hotspot phonology và đánh giá ứng viên kế tiếp

**Môi trường/workload:** GCC 16.2.1, Linux x86_64, portable Release `-O3`,
bundled dictionary 47,455 bytes; benchmark 5 warm-up + 30×100, 7 process runs.
Thêm profile Release `-pg` trên 13 engine workloads; profile có function
instrumentation và khoảng 0.60 s sampled time.

**Current engine baseline (median của bảy process summaries):**

| Workload | processKey median | p95 |
| -------- | ----------------: | --: |
| Telex `tieengs` | 5.58 µs | 16.72 µs |
| Telex `dduowngf` | 6.12 µs | 18.98 µs |
| VNI `du7ng2` | 5.14 µs | 15.68 µs |
| VNI `a8` | 8.18 µs | 8.80 µs |
| Commit spell-check OFF | 2.06 µs commit | 2.28 µs commit |

**Profile signal:** `stripTone()` 10.0% sampled self time (252,000 calls),
`unicode::toUtf8(u32string)` 8.3% (3,055,504 calls), `stripCombining()` 6.7%
(1,277,556), `finalOf()` 5.0% (1,316,001), `prefixOf()` 5.0% (234,500),
`isValidShape()` 5.0% (206,500). `restoreCase()` and `InputSchema::match()`
each accounted for 1.7% sampled self time. These percentages include `-pg`
distortion and sampling effects; they are not direct user-latency attribution.

**Assessment:** `restoreCase()` and `InputSchema::match()` are not priorities
from this profile. `updatePreedit()` is outside the standalone engine
benchmark; do not optimize its Fcitx text setters based on source appearance.
`stripTone()` and Unicode conversion are measurable engine candidates, but
the profile alone does not prove which simplification is equivalent. Any next
change needs a focused benchmark and exact NFC/NFD/tone regressions.

**Decision: NO CODE CHANGE.** Keep the current implementation. Next focused
measurement target is `stripTone()`; defer adapter/UI decisions until safe
E2E instrumentation is available in a controlled Fcitx client.

#### P009 — NFC-normalize filtered code points directly in `stripTone()`

**Observation:** `stripTone()` NFD-normalized its input to U32, removed tone
marks, encoded the result to UTF-8, then called `nfc()` which decoded and
normalized those bytes again.

**Hypothesis:** Normalize the filtered U32 sequence directly to NFC, then
encode once. This removes one intermediate UTF-8 encode/decode pair without
changing the public UTF-8 result or canonical output.

**Change:** Replace `nfc(toUtf8(out))` with
`toUtf8(unicode::normalize(out, false))`. Regression coverage asserts exact
outputs for NFC and NFD forms of `tiếng` and `nguyễnđường`. Added the
`--strip-tone-only` benchmark mode to measure four fixed NFC/NFD workloads and
validate their expected outputs before timing.

**Measurement:** GCC 16.2.1 portable Release `-O3`; same build, machine, data,
benchmark executable, 7 process runs per version. Each focused run uses 5
warm-up batches followed by 30 measured batches of 100,000 calls per input.
Median of per-run medians/p95, in ns/call:

| Workload | Before | After | Median change | p95 change |
| -------- | -----: | ----: | ------------: | ---------: |
| `tiếng` NFC | 698 / 705 | 602 / 610 | -13.8% | -13.5% |
| `tiếng` NFD | 693 / 704 | 604 / 612 | -12.8% | -13.1% |
| `nguyễnđường` NFC | 1,288 / 1,296 | 1,136 / 1,144 | -11.8% | -11.7% |
| `nguyễnđường` NFD | 1,292 / 1,297 | 1,142 / 1,150 | -11.6% | -11.3% |

All four focused workloads improved in all 7 paired process runs. The full
engine benchmark showed commit-no-spellcheck median/p95 changing from
2,055/2,283 ns to 1,969/2,071 ns, and macro commit from 1,115/1,237 ns to
1,048/1,097 ns. Ordinary Telex/VNI processKey medians were mixed and changed
by at most about 1.4%, so this is not a general per-key latency claim. CTest
passed 4/4, including the new NFC/NFD behavior assertions.

**Decision: KEEP.** The direct target improves reproducibly and the Unicode
oracle remains exact. Attribute the gain to `stripTone()` and affected commit
paths only. Adapter/UI remains unmeasured and unchanged.

#### P010 — Đánh giá giới hạn độ dài và automaton tăng dần

**Câu hỏi:** Có thể dùng quan sát “nghiêng” dài 7 chữ cái để đặt giới hạn
phonology và tạo cải thiện lớn không?

**Kết quả kiểm tra source:** Không được chặn cứng ở 7. `canGrow()` là bộ nhận
diện tiền tố, không phải chỉ kiểm tra âm tiết hoàn chỉnh. Bảng hiện tại có
onset dài tối đa 3, vowel nucleus dài tối đa 3, final dài tối đa 2; do đó
`isRhymePrefixBare()` chấp nhận `iêu` + prefix final `ng`, và
`canGrow("nghiêung")` được chấp nhận ở độ dài 8 dù `isValidShape()` bác bỏ
triple vowel có final. Đây là hành vi hiện tại phải giữ, không phải khẳng định
đó là âm tiết tiếng Việt hợp lệ. Khi một ký tự không thể grow, `processKey()`
đưa ký tự sang `literal_`; các phím tiếp theo chỉ nối literal, không tiếp tục
gọi phonology. Vì vậy giới hạn độ dài không tạo lợi ích tương ứng trên văn bản
dài/arbitrary literal.

**Measurement:** Profile `-pg` Release sau P009, 13 engine workloads,
khoảng 0.56 giây sampled: `canGrow()` 231,000 calls, 11.4% inclusive time
trong call graph nhưng 0.00% sampled self time dưới độ phân giải profile;
`isRhymePrefixBare()` chiếm 4.1% sampled self time. Do instrumentation,
không dùng các tỷ lệ này làm latency attribution thực tế. Đây là tín hiệu
đáng điều tra, không đủ chứng minh hard cap hoặc cache sẽ tăng tốc end-to-end.

**Các thử nghiệm:** Heap-built trie cho trạng thái growable tăng steady-state
nhưng tốn 6.4–6.7 ms ở lần gọi đầu; loại bỏ theo F006 vì có thể biến thành
first-key latency hoặc phải trả chi phí khi load/khởi tạo. Không giữ trie.
Sau đó thay repeated onset/rhyme substring operations bằng `u32string_view`
comparisons, đồng thời giữ nguyên logic recognizer. Differential test so với
reference cũ bao phủ toàn bộ 16,104 chuỗi ASCII qua độ dài 1–4 với alphabet
`aeioubcdghn`, cùng casing/NFC/NFD và case độ dài 8 `nghiêung`.

**Sửa số liệu:** các bản ghi trước ghi phạm vi differential oracle là
`22,620` chuỗi. Đếm lại từ generator thực tế (`aeioubcdghn`, độ dài 1–4) cho
`16,104`; con số cũ không khớp generator nào trong repo. Số chuỗi không ảnh
hưởng kết luận của P011 nhưng cần được sửa để các phiên sau không dựa vào
phạm vi sai.

**P011 — Tối ưu representation trong `canGrow()`:** Candidate tiếp theo fuse
Unicode lowercase + NFD + bỏ combining marks + map `đ`→`d` trong ICU/U32
thẳng, thay vì `lower()` encode UTF-8 rồi decode và gọi NFD thêm lần nữa.
`canGrow()` chỉ còn xử lý skeleton U32 và so sánh prefix qua string views.

**Measurement:** Candidate trước bước fuse, 7-run Release `-O3`, median/p95
đạt `can-grow-valid-rhyme` 862/875 ns và tone-marked 848/866 ns; sau fuse là
490/493 (-43.2%/-43.7%) và 495/511 (-41.6%/-41.0%). Tất cả 8 focused
workloads nhanh hơn 7/7 runs, median giảm 26.5–44.2%, p95 giảm 26.4–46.5%.
Full engine cùng build/workload: Telex `tieengs` median/p95
5,500/16,695→5,219/16,170 ns (-5.1%/-3.1%); `dduowngf`
6,034/18,772→5,780/18,341 (-4.2%/-2.3%); VNI `du7ng2`
5,070/15,367→4,845/14,888 (-4.4%/-3.1%). Cả ba median đều tốt hơn trong
7/7 process pairs. VNI `a8` không cải thiện đáng kể; commit-only workload gần
như neutral như dự đoán vì không dùng `canGrow()`.

**Decision: KEEP P011; REJECT hard cap/trie.** Đây là mức giảm đo được ở engine
key latency (khoảng 4–5% trên workload Telex/VNI có dấu), không tuyên bố
“đột phá” toàn chương trình. Không đổi semantics giới hạn syllable và không
thêm runtime trie/cache initialization. Adapter/UI latency vẫn chưa đo.

**P012 — Tối ưu `toUtf8()` và các nhánh ASCII trong Unicode helpers:**
`gprof` từ P008 đã xếp `toUtf8(u32string)` vào nhóm cao (3,055,504 calls) nhưng
chưa chu kỳ nào tối ưu nó. Call count của full benchmark hiện tại:
`toUtf8(U32)` 2,803,504, `normalize(string)` 864,502, `normalize(u32string)`
164,500 — đây là tín hiệu đáng tin; self-time thì không, vì ICU nằm trong shared
library ngoài ảnh được profile và các helper `inline` bị tính nhầm vào caller
(xem W004).

Hai thay đổi, cùng một header, không đổi API/semantics:

* Encode UTF-8 trực tiếp, chỉ fallback về `detail::toUtf8ViaIcu()` cho surrogate
  lẻ và code point ngoài Unicode. Vì byte đầu ra giống hệt ICU, cursor byte của
  adapter Fcitx giữ nguyên.
* ASCII fast path cho `normalize()`, `nfc()`, `lower()`, `upper()`; ASCII không có
  canonical decomposition, không có combining class và ICU chỉ map `A-Z ↔ a-z`.

**Measurement:** 12 vòng xen kẽ trong *một* phiên, ba nhánh — baseline, một bản
sao giống hệt từng byte (nhánh đối chứng nhiễu) và candidate. Tổng median của 13
workload: baseline 70,959 ns, clone 71,149.5 ns, candidate 45,977 ns. Nhánh đối
chứng dao động -5.5%..+5.7% mỗi vòng (median -0.2%); candidate -37.5%..-33.1%
(median -35.6%), chậm hơn ở 0/12 vòng. Tốt nhất `commit-macro`
3,637→1,342 ns (-63.1%) và `commit-no-macro` (-63.3%); yếu nhất `telex-dduowngf`
-12.8%; `plain-literal` +0.9% vì vốn đã đi literal fast path. 150/156 phép so
sánh thắng. Thời gian tiết kiệm tỷ lệ thuận với tỷ lệ ASCII của từng workload và
khớp đúng số đo focused (`toUtf8("tieng")` 81→23 ns, `lower("NGHIEENG")`
~158→17 ns), nên là hiệu ứng có cơ chế chứ không phải artefact của harness.
Checksum mọi output micro khớp baseline (267,120,000). CTest Debug và Release
4/4; differential oracle 200.000 chuỗi ngẫu nhiên có định cho `toUtf8` và
100.000 cho các nhánh ASCII.

Hai phiên đo trước đó cho kết quả trái ngược (-35%, rồi +2.1%) là do lỗi thiết
kế thí nghiệm: đổi thứ tự chạy nhưng vẫn đặt tên file theo vị trí, khiến cả ba
binary trộn chung một nhãn; đồng thời thiếu nhánh đối chứng. Đã ghi F007/W003.

**Decision: KEEP P012.** Đây là mức giảm engine-only lặp lại được lớn nhất đã đo
trên cây này, có nhánh đối chứng nhiễu hợp lệ và output byte-identical. Vẫn
không phải claim về Fcitx adapter/UI.

**P013 — So khớp phím đặc biệt (`processKey()`):** Profile HEAD sau P012 xếp
`std::operator==(std::string const&, char const*)` **đầu bảng phẳng, 10.45% self
time, 2,684,513 calls** (≈8.6 mỗi `processKey`, tổng 311,500 calls). Đọc source
xác nhận nguyên nhân: trước khi chạy bất kỳ logic tiếng Việt nào,
`vietnamese_input_method.cpp:104-136` chạy `std::find` trên `vector<string>` 9
phím điều hướng, rồi so với `"Tab"`, `"Escape"`, `"Return"`, `"Space"`,
`"BackSpace"` — 14 phép so sánh chuỗi đầy đủ, mỗi cái gồm `strlen` + `memcmp`.
Mọi tên phím đặc biệt dài ≥2 trừ `w`/`W`; một kiểm tra `key.size()` loại bỏ ~12/14
phép so sánh với phím chữ cái thường. Giữ nguyên kết quả dispatch.

**P014 — `InputSchema::match()`:** 269,500 calls, **10.45% self-time** — hàm do
project tự viết có self-time cao nhất. P008 từng ghi "no supported case for
optimizing" khi mới ở 1.7%; nay các bước rẻ đã lấy hết nên cần đo lại. Cấu trúc
hiện tại tra **tối đa 3 hash-map mỗi lần gọi**: `tones_.find(k)`, rồi
`marks_.find(k)`, còn `pairs_` tra bằng khoá 2 ký tự dựng động. Bộ khoá của
`tones_` và `marks_` rời nhau và đều dài đúng 1 (Telex: `s f r x j` vs
`w a e o d`; VNI: `1-5` vs `6-9`), nên gộp hai bảng thành một bảng có nhãn loại
và chặn theo độ dài khoá là tương đương ngữ nghĩa.

**P015 — `stripCombining()`:** 1,046,556 calls, 7.46% self-time. Hàm lọc dấu
tổ hợp sau NFD; hiện `out` không `reserve()` nên mỗi lần gọi phải cấp phát lại
vài lần, và vẫn gọi `isCombining()` cho từng code point kể cả khi chuỗi thuần
ASCII — mà ASCII thì không thể có dấu tổ hợp (cùng dữ kiện Unicode P012 dùng).
Thêm `reserve()` và early-out ASCII.

**Thứ tự thực hiện P013–P015:** mỗi cái một chu kỳ đo riêng theo quy tắc 1; micro
đo từng hàm trước, rồi xác nhận bằng engine benchmark xen kẽ có nhánh đối chứng
(W003). Không gộp ba thay đổi vào một phép đo. Không cái nào được ghi KEEP cho
tới khi vượt sàn nhiễu đo được.

**Kết quả chu kỳ P013–P015 (16 vòng xen kẽ, 5 nhánh: baseline / clone đối chứng
/ P013 / P015 / cả hai):** delta ghép cặp theo vòng so baseline — clone `+0.2%`
(đối chứng, 9/16 vòng chậm hơn), **P013 `-0.4%` (7/16 chậm hơn)**, **P015 `-1.8%`
(1/16 chậm hơn)**, cả hai `-3.1%` (3/16 chậm hơn). Tổng median 34.036 / 34.241 /
33.708 / 33.563 / 33.438 ns; cả hai so clone `-2.3%`.

- **P015 — KEEP.** Early-out ASCII là toàn bộ lợi ích; đo tách bốn nhánh cho thấy
  `reserve()` một mình gần như vô ích (205→201 ns) nên đã bỏ. Micro `-32%`
  (`strip-ascii`), `-38%` (`strip-long`); ở engine `-1.8%` nhưng nhanh hơn ở
  **15/16 vòng**.
- **P013 — KEEP, nhưng phải nói đúng.** Ở mức tổng P013 gần như vô hình (`-0.4%`,
  tương đương nhánh đối chứng). Giá trị thật nằm ở `plain-literal` — phím chữ
  thường, phím người dùng gõ nhiều nhất: **44 ns so 56 ns của cả baseline lẫn
  clone, thắng 16/16 vòng (-21%)**; nhánh chỉ-P015 lại *làm chậm* đúng workload đó
  lên 59 ns, nên phần lợi ích quy được cho P013. Tổng bị che vì bị workload
  commit/spellcheck/backspace (2.300–5.000 ns) áp đảo, ở đó 12 ns chỉ là 0,3%.
- **P014 — đo rồi cố ý KHÔNG làm.** Micro dựng trước khi sửa cho thấy
  `match()` với khoá không thuộc bảng nào (trường hợp xấu nhất, phải trả cả hai
  phép find hỏng) chỉ tốn **88 ns cho cả hàm**; các đường khớp tốn 928–2.028 ns vì
  phải chạy `wordTone`/`stripTone`/`placeTone`. Hash lookup không phải nút thắt,
  nên gộp bảng không thể chạm tới phần tốn kém. Không refactor code dispatch dùng
  chung chỉ để mua một lượng không đo được.

**Oracle byte-identical:** cả 5 nhánh đều ra cùng hash `84692060dc764459` trên bộ
khoá phím đầy đủ (14 tên phím đặc biệt + mọi ký tự ASCII in được + tiếng Việt
dựng sẵn) × 6 tiền tố × (3 BackSpace rồi Escape) × Telex và VNI, băm
`consumed`/`commit`/`preedit` ở từng bước. Debug và Release đều CTest 4/4.

**E2E harness (F004) — đánh giá lại:** Máy đang chạy session **X11**
(`XDG_SESSION_TYPE=x11`, `DISPLAY=:0`), đã có `Xvfb` và `dbus-run-session`, và
Fcitx5 5.1.23 cài sẵn `libtestfrontend.so`/`libtestim.so`/`libtestui.so`. Thiếu
duy nhất là công cụ tiêm phím tổng hợp: `xdotool` chưa có (`xorg-xdotool` trên
Arch, cần sudo), hoặc `ydotool` nếu chuyển sang Wayland. Vì vậy F004 **không còn
bị chặn bởi gói thiếu hay bởi việc dựng Xvfb/D-Bus riêng**; phần khó còn lại là
thiết kế phép đo (Fcitx không có API tiêm phím được hỗ trợ, addon test không
phải harness tổng quát, và cần một client X11 có input context để nhận commit).
Vẫn hoãn sau P013–P015 vì đụng tới hạ tầng input method của máy đang chạy.

### Giai đoạn 3 — Adapter/UI Fcitx5 — chưa tối ưu UI vì thiếu E2E measurement

Không thay đổi `VipyState::updatePreedit()`/key handling: chưa có adapter/UI
trace end-to-end để xác nhận bottleneck `updatePreedit()` hoặc chứng minh lợi
ích. Ở ranh giới Engine → Adapter đã bỏ result payload thừa P005; ở
InputSchema → Engine đã bỏ ICU lowercase cho key ASCII P006.

Đã kiểm tra header Fcitx5 `fcitx/text.h`: `Text::setCursor()` dùng byte offset;
`preeditStr.size()` trong adapter đúng với API. Adapter đọc preedit trực tiếp
từ engine; result engine hiện chỉ mang trạng thái consumed và commit, không
copy thêm preedit hoặc tính code-point cursor mà adapter không dùng. Addon được build thành Debug và
Release với native flags OFF/ON. Chưa kiểm tra live interaction/UI của module
branch này vì Fcitx đang hoạt động bằng module đã cài; không restart/ghi đè
server người dùng.

Không thêm thread/asynchronous processing cho từng phím nếu chưa có vấn đề
được đo và mô hình đồng bộ/lifetime Fcitx đã được thiết kế rõ. Xử lý phím đồng
bộ giúp giữ thứ tự event; thay đổi sang async có rủi ro UX/concurrency lớn và
không phải mục tiêu mặc định.

### Giai đoạn 4 — Native packaging, cấu hình và vòng đời — phần source/build đã xác minh

Đã thực hiện các thay đổi native/config liên quan có bằng chứng:

* Dictionary mặc định nay ưu tiên `$XDG_CONFIG_HOME/fcitx5-vipy/data/`, sau đó
  `~/.config/fcitx5-vipy/data/`, trước system/build data; `FCITX_TELEX_DICT`
  vẫn override. README đã đồng bộ.
* Nếu dictionary thiếu, Fcitx adapter cảnh báo một lần rằng core spell-check sẽ
  chấp nhận mọi từ; test bao phủ user XDG, HOME và missing dictionary.
* Regression sửa stale raw fallback sau Backspace; commit giờ dùng composition
  hiện tại sau khi raw keystrokes mất đồng bộ.
* Đã xác nhận `fcitx::Text::setCursor()` unit là byte và build module `vipy`.
* Build targets vẫn dùng Fcitx install/config/data paths hiện có; không thay
  `-march=native`/LTO mặc định OFF.

**Chưa xác minh live:** load module branch này vào isolated Fcitx daemon, client
preedit/fallback, focus, config/mode, key forwarding và actual UI update.
Người dùng đã xác nhận bản cài hiện hoạt động tốt; `fcitx5-remote -n` hiện trả
`vi-vipy`. Điều này xác nhận runtime hiện tại, nhưng chưa phải benchmark latency
instrumented của adapter/UI hoặc xác nhận binary đó đúng bằng build trong
worktree. Không thay/restart instance hiện đang chạy.

### Giai đoạn 5 — So sánh build flags — đã đo

So sánh portable Release và `VIPY_ENABLE_NATIVE_OPTIMIZATIONS=ON`, năm lượt
xen kẽ cùng workload. Native flags cải thiện nhẹ một số Telex/VNI median
(-0.50% đến -2.38%), nhưng `plain-literal` tăng +35.84% (median tuyệt đối vài
trăm ns), commit spell-check tăng +7.32%, commit không spell-check +2.67%, và
macro key processing +2.48%. Module giảm từ 358,472 xuống 272,216 bytes trên
máy này; cả hai cấu hình build và test thành công. Do ảnh hưởng latency không
nhất quán và CPU matrix chưa có, `VIPY_ENABLE_NATIVE_OPTIMIZATIONS` vẫn OFF
mặc định; không tuyên bố các flags này tối ưu phổ quát.

### Giai đoạn 6 — Xác nhận cuối và cập nhật tài liệu — source checks hoàn tất; UI latency E2E còn pending

* Debug build addon + benchmark + regression; CTest 4/4 pass (assertions enabled,
  includes uppercase Telex mark, Lone-W fallback, non-ASCII lowercase fallback,
  result consumed/commit checks, and precomposed/decomposed shape validation).
* Release portable và native/LTO build addon + benchmark + tests; CTest 4/4
  pass ở cả hai cấu hình. P005/P006/P007 built and tested in Debug, portable
  Release and native/LTO Release.
* Build toàn bộ targets và stage install thành công; staged module, addon/input
  method metadata, dictionary/macro và icon assets nằm tại các Fcitx paths dự
  kiến. `ldd -r` không báo unresolved dependency trên cả hai module.
* Cold constructor: 30 process mỗi bản, cùng explicit dictionary; baseline
  median 24.50 ms/p95 27.57 ms, current 23.77 ms/p95 26.75 ms. Dải min/max
  rộng/chồng lấp; không đủ cơ sở tuyên bố startup nhanh hơn.
* `Agent/IMPORTANT_NOTES.md` ghi baseline, P004/P005/P006/P007, rejected approaches,
  build flag decision, warnings và verified cursor API; README đồng bộ
  XDG/CMake/benchmark.
* Người dùng xác nhận bản đã cài gõ ổn; hiện tại IM là `vi-vipy` và PID Fcitx
  load `/usr/lib/fcitx5/vipy.so`. Adapter/UI latency vẫn chưa có số đo
  end-to-end. Người dùng xác nhận gói runtime được build từ source hiện tại qua
  `/home/keworld/test-aur/fcitx5-vipy-git/PKGBUILD`; Build ID/hash khác với
  benchmark module chỉ phản ánh các lần build riêng. Ba smoke-test daemon
  trước đó chưa discover staged branch addon, chi tiết F004; điều đó không
  phủ định xác nhận về gói đang chạy.

## 6. Cổng quyết định (go/no-go)

| Cổng | GO khi | NO-GO khi |
| ---- | ------ | --------- |
| Baseline | Workload, build, data và máy có thể lặp lại; correctness oracle đã xác định. | Không rõ dữ liệu được nạp, workload thay đổi hoặc test đang mã hóa bug chưa được phân loại. |
| Chọn bottleneck | Profile chỉ ra hotspot bằng số liệu trên workload đại diện. | Chỉ dựa vào cảm giác, source comment hoặc số dòng code. |
| Giữ optimization | Cùng workload cho thấy cải thiện ổn định vượt dao động; correctness giữ nguyên; chi phí bảo trì hợp lý. | Kết quả nằm trong nhiễu, regression khác bị bỏ qua hoặc thay đổi quá rộng. |
| Gọi là native Fcitx5 | Vòng đời/API/config/package/preedit/key forwarding hoạt động qua Fcitx thực. | Chỉ unit test engine độc lập hoặc build thành công nhưng chưa kiểm tra tích hợp. |
| Phát hành portable | Không phụ thuộc CPU build host; config/data/install paths và dependencies được xác minh. | Release bật CPU-specific flag mà không đảm bảo máy đích tương thích. |

## 7. Thứ tự ưu tiên và phạm vi thay đổi

1. **Hoàn tất:** Baseline engine, flow map phonology, P004/P005/P006/P007/P009,
   Backspace correction, XDG dictionary priority, missing-data warning,
   Release flag comparison. Người dùng xác nhận bản đang cài hoạt động tốt.
2. **Đã đo:** direct suffix rewrite và `canPlaceMark()` rewrite bị benchmark
   bác bỏ; Unicode path, result contract, ASCII schema dispatch và NFC
   simplification trong `isValidShape()` giữ lại theo bằng chứng. Build flags
   native/LTO vẫn OFF mặc định do không cải thiện nhất quán.
3. **Đã đo engine lại; pending E2E:** P008/P010/P011 ghi profile, reject hard
   cap/runtime trie, và giữ fused `canGrow()` representation với 4–5% giảm
   median trên phím Telex/VNI có dấu. P009 giảm 11.6–13.8% trong focused
   `stripTone()` workloads. P012 encode UTF-8 trực tiếp + ASCII fast paths trong
   `normalize`/`nfc`/`lower`/`upper`: -35.2% tổng median của 13 workload, có nhánh
   đối chứng nhiễu (+0.3%) và 150/156 phép so sánh thắng. Runtime cài đặt đang
   hoạt động, nhưng các claim hiệu năng định lượng vẫn chỉ giới hạn ở engine-only;
   chưa đo event-to-UI.

Mọi optimization engine/flag được quyết định theo benchmark và giữ portable
default. Không gọi toàn bộ native end-to-end “xác minh xong” cho tới khi bước
Fcitx isolated E2E được chạy; không dùng phép đo engine để đại diện UI latency.
