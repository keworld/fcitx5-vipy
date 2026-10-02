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
| Cấu hình build | C++20; `-O3` được thêm mặc định; `-march=native` và LTO tùy chọn `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`, mặc định OFF. Phụ thuộc Fcitx5 Core/Utils, ICU và `rsvg-convert`. | So sánh build phải ghi rõ cấu hình; không mặc định bật cờ CPU-specific cho build phân phối. |
| Test | `vipy-vietnamese-regression` bao phủ Telex/VNI, dấu, macro, spell-check, auto-decompose, final endings và Backspace; thêm hai regression executable cho dictionary XDG/HOME/missing. | Bug commit raw stale sau Backspace đã sửa: khi raw không còn đáng tin, commit dùng nội dung composition hiện tại. |
| Fcitx cursor | `fcitx::Text::setCursor()` trong header Fcitx5 được định nghĩa theo byte; adapter dùng `preeditStr.size()`. | Giữ cách tính hiện tại; không truyền trực tiếp `ProcessResult.cursor` (code point) vì khác đơn vị. |

## 3. Nguyên tắc bắt buộc

1. Tuân thủ chu trình: **đo baseline → xác định bottleneck → ghi giả thuyết →
   thay đổi nhỏ nhất → đo lại cùng workload → quyết định giữ/bỏ**.
2. Trước mọi thử nghiệm hiệu năng, ghi cấu hình máy, OS/kernel, compiler, CMake
   build type/cờ, phiên bản Fcitx5/ICU, workload, dữ liệu dictionary/macro và
   số lần chạy.
3. Mỗi lần chỉ thay một biến hiệu năng có ý nghĩa; không gộp tối ưu ICU, cache,
   cập nhật UI và build flags trong một lượt.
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
3,000+ mẫu cho hầu hết metric; các binary được chạy 5 lượt xen kẽ baseline/
candidate và raw samples được lưu dưới `/tmp/fcitx5-vipy-controlled-*.csv`.
Benchmark Release baseline/candidate được build với cùng compiler/cờ và ép
cùng dictionary bằng `FCITX_TELEX_DICT`. Không trộn workload thành một trung
bình chung. Sau tối ưu đường Unicode P004, baseline/candidate được build ở hai
thư mục Release riêng và chạy bảy cặp xen kẽ; mỗi lượt vẫn dùng đúng protocol
5 warm-up + 30×100 chuỗi. Chi tiết median/p95 ghi ở P004 và N010.

### 4.3 Đo đường Fcitx đầu-cuối

Chưa hoàn tất phép đo end-to-end. Môi trường có Fcitx5 5.1.23 và engine
`vi-vipy` đang hoạt động, nhưng addon đang chạy là bản đã cài trong hệ thống,
không phải module build trong branch này. Không thay thế/restart input method
server người dùng. Ba lần thử daemon isolated D-Bus/Xvfb với staged paths,
explicit addon enable và profile tạm đều chỉ nạp keyboard IM; `vi-vipy` không
được discover/load. Các lần thử và kết quả ghi ở F004; dừng sau ba lần theo
loop guard, không suy đoán đây là lỗi source module. Vì vậy chưa đo latency
adapter, UI hay pixel-display; benchmark engine không được dùng thay thế.

Để hoàn tất phép đo này sau khi có harness cô lập, chạy addon trong một phiên
Fcitx5 kiểm thử riêng với client hỗ trợ client
preedit và một client/đường fallback dùng input panel nếu môi trường cho phép.
Đo từ thời điểm nhận key event đến khi commit/preedit được cập nhật bằng cách
dùng tracing/instrumentation tạm thời, đặt ở adapter `VipyState` và không để
log đồng bộ hoặc instrumentation đó trong build production. Ghi riêng:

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

### Giai đoạn 3 — Tối ưu adapter/UI Fcitx5 theo số liệu — chưa tối ưu vì thiếu E2E measurement

Không thay đổi `VipyState::updatePreedit()`/key handling: chưa có adapter/UI
trace end-to-end để xác nhận bottleneck hoặc chứng minh lợi ích.

Đã kiểm tra header Fcitx5 `fcitx/text.h`: `Text::setCursor()` dùng byte offset;
`preeditStr.size()` trong adapter đúng với API. Core result cursor tính code
point nên không dùng thay trực tiếp. Addon được build thành công ở Debug và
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
preedit/fallback, focus, config/mode, key forwarding và actual UI update. Staged
package cài đúng đường dẫn nhưng ba lần isolated activation không discover
`vi-vipy`; cần harness/profile hợp lệ. Không thay instance hiện đang chạy.

### Giai đoạn 5 — So sánh build flags — đã đo

So sánh portable Release và `VIPY_ENABLE_NATIVE_OPTIMIZATIONS=ON`, năm lượt
xen kẽ cùng workload. Native flags cải thiện nhẹ một số Telex/VNI median
(-0.50% đến -2.38%), nhưng `plain-literal` tăng +35.84% (median tuyệt đối vài
trăm ns), commit spell-check tăng +7.32%, commit không spell-check +2.67%, và
macro key processing +2.48%. Module giảm từ 358,472 xuống 272,216 bytes trên
máy này; cả hai cấu hình build và test thành công. Do ảnh hưởng latency không
nhất quán và CPU matrix chưa có, `VIPY_ENABLE_NATIVE_OPTIMIZATIONS` vẫn OFF
mặc định; không tuyên bố các flags này tối ưu phổ quát.

### Giai đoạn 6 — Xác nhận cuối và cập nhật tài liệu — source checks hoàn tất; UI E2E còn pending

* Debug build addon + benchmark + regression; CTest 4/4 pass.
* Release portable và native/LTO build addon + benchmark + tests; CTest 4/4
  pass ở cả hai cấu hình.
* Build toàn bộ targets và stage install thành công; staged module, addon/input
  method metadata, dictionary/macro và icon assets nằm tại các Fcitx paths dự
  kiến. `ldd -r` không báo unresolved dependency trên cả hai module.
* Cold constructor: 30 process mỗi bản, cùng explicit dictionary; baseline
  median 24.50 ms/p95 27.57 ms, current 23.77 ms/p95 26.75 ms. Dải min/max
  rộng/chồng lấp; không đủ cơ sở tuyên bố startup nhanh hơn.
* `Agent/IMPORTANT_NOTES.md` ghi baseline, P004, rejected approaches, build
  flag decision, warnings và verified cursor API; README đồng bộ
  XDG/CMake/benchmark.
* End-to-end UI/client test vẫn pending; ba lần smoke test không discover staged
  input method, chi tiết F004. Không claim verified runtime integration.

## 6. Cổng quyết định (go/no-go)

| Cổng | GO khi | NO-GO khi |
| ---- | ------ | --------- |
| Baseline | Workload, build, data và máy có thể lặp lại; correctness oracle đã xác định. | Không rõ dữ liệu được nạp, workload thay đổi hoặc test đang mã hóa bug chưa được phân loại. |
| Chọn bottleneck | Profile chỉ ra hotspot bằng số liệu trên workload đại diện. | Chỉ dựa vào cảm giác, source comment hoặc số dòng code. |
| Giữ optimization | Cùng workload cho thấy cải thiện ổn định vượt dao động; correctness giữ nguyên; chi phí bảo trì hợp lý. | Kết quả nằm trong nhiễu, regression khác bị bỏ qua hoặc thay đổi quá rộng. |
| Gọi là native Fcitx5 | Vòng đời/API/config/package/preedit/key forwarding hoạt động qua Fcitx thực. | Chỉ unit test engine độc lập hoặc build thành công nhưng chưa kiểm tra tích hợp. |
| Phát hành portable | Không phụ thuộc CPU build host; config/data/install paths và dependencies được xác minh. | Release bật CPU-specific flag mà không đảm bảo máy đích tương thích. |

## 7. Thứ tự ưu tiên và phạm vi thay đổi

1. **Hoàn tất:** Baseline engine, benchmark/profile, Unicode representation
   optimization P004, Backspace correction, XDG dictionary priority,
   missing-data warning, Release flag comparison.
2. **Đã đo:** direct suffix rewrite bị benchmark bác bỏ; tối ưu Unicode giữ
   lại vì benchmark lặp cho thấy cải thiện lớn. Build flags native/LTO vẫn OFF
   mặc định do không cải thiện nhất quán.
3. **Pending:** E2E Fcitx/client trace và live behavior của branch module trong
   isolated daemon. Các claim hiệu năng hiện chỉ giới hạn ở engine-only.

Mọi optimization engine/flag được quyết định theo benchmark và giữ portable
default. Không gọi toàn bộ native end-to-end “xác minh xong” cho tới khi bước
Fcitx isolated E2E được chạy; không dùng phép đo engine để đại diện UI latency.
