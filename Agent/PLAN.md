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

Không đặt trước mục tiêu phần trăm tăng tốc. Hiện chưa có số liệu benchmark
được ghi nhận; mọi mục dưới đây là kế hoạch kiểm chứng, không phải kết luận
rằng một đoạn code đã được xác nhận là bottleneck.

## 2. Hiện trạng đã xác minh

| Khu vực | Hiện trạng trong mã | Ý nghĩa cho kế hoạch |
| ------- | ------------------- | -------------------- |
| Fcitx engine | `VietnameseInputMethodEngine` kế thừa `fcitx::InputMethodEngineV2`; đăng ký `VipyState` qua `FactoryFor` và property của input context. | Giữ mô hình engine/state hiện tại trừ khi có bằng chứng API/vòng đời đang dùng sai. |
| Luồng phím | `VipyState::keyEvent()` lọc key release/modifier, ánh xạ `KeySym`, gọi `processKey()`, có thể commit và gọi cập nhật preedit. | Đo riêng engine thuần và toàn bộ đường adapter Fcitx; độ trễ đầu-cuối có thể nằm ngoài engine. |
| Cập nhật preedit | `updatePreedit()` reset input panel, tạo `fcitx::Text`, chọn client preedit theo capability rồi gọi update UI. | Đây là ứng viên cần đo chi phí; chưa được coi là bottleneck nếu chưa profiling. |
| Xử lý tiếng Việt | `processKey()` gọi schema/phonology, ICU normalization/case conversion, tái dựng chuỗi và tính cursor theo số code point trong kết quả. | Benchmark cần bao gồm từ Telex/VNI có dấu và đường commit, không chỉ input ASCII đơn giản. |
| Kiểm tra chính tả | `SyllableDict` là singleton; đọc dictionary khi khởi tạo, ưu tiên candidate đầu tiên mở được. Không tìm thấy dictionary thì `isValidWord()` trả true khi tập từ rỗng. | Baseline phải xác minh đúng dictionary đã nạp để so sánh hợp lệ; kiểm thử dữ liệu không được nhầm thành kiểm thử tốc độ. |
| Macro | Nạp từ file và áp dụng khi commit; `VipyState::syncConfig()` gọi đặt file macro. | Đo riêng startup/config reload/commit có macro; không đưa I/O nạp file vào đường gõ nếu chưa có bằng chứng cần thiết. |
| Cấu hình build | C++20; `-O3` được thêm mặc định; `-march=native` và LTO tùy chọn `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`, mặc định OFF. Phụ thuộc Fcitx5 Core/Utils, ICU và `rsvg-convert`. | So sánh build phải ghi rõ cấu hình; không mặc định bật cờ CPU-specific cho build phân phối. |
| Test hiện có | `vipy-vietnamese-regression` bao phủ Telex/VNI, dấu, macro, spell-check, auto-decompose và Backspace. Một test xác nhận hiện tượng commit raw sau Backspace bị lệch với preedit. | Khóa hành vi hiện tại bằng test; trước khi sửa phải chốt hành vi đúng mong muốn và cập nhật test tương ứng, không xem assertion mô tả lỗi là chuẩn UX. |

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

### 4.1 Ghi lại môi trường

Tạo bảng kết quả ban đầu với các trường sau; lấy giá trị thật tại thời điểm đo,
không điền suy đoán:

| Thông tin | Giá trị cần ghi |
| --------- | --------------- |
| Máy | CPU model, số core/thread, RAM |
| Hệ điều hành | Distro/version, kernel |
| Toolchain | Compiler/version, CMake/version, linker |
| Fcitx/ICU | Phiên bản Fcitx5 Core/Utils và ICU |
| Build | Generator, build type, `BUILD_TESTING`, `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`, các cờ compile/link thực tế |
| Dữ liệu | Đường dẫn dictionary/macro được nạp, kích thước file; xác minh bằng cấu hình/trace hiện có hoặc instrumentation chỉ dùng khi đo |
| Tải hệ thống | Trạng thái nguồn điện/CPU governor nếu có, workload nền đáng kể, cách cố định hoặc ghi nhận trạng thái |

### 4.2 Benchmark engine thuần

Thêm một benchmark executable riêng, chỉ build khi tùy chọn benchmark được
bật; không đặt assertion thời gian trong regression test và không thêm chi phí
đo vào addon production. Dùng `std::chrono::steady_clock` hoặc công cụ profiler
đã có. Trước khi viết harness, kiểm tra khả năng tái sử dụng target test hiện
tại và tránh nhân bản logic gõ phím.

Đo các workload độc lập:

| ID | Workload | Hành động đo | Mục tiêu bắt được |
| -- | -------- | ------------ | ----------------- |
| B1 | Telex thường: `tieengs`, `dduowngf` | Thời gian từng `processKey()` và toàn chuỗi | Luồng gõ dấu phổ biến |
| B2 | VNI: `du7ng2`, `a8` | Từng phím và toàn chuỗi | Schema VNI, chữ số làm dấu |
| B3 | Chuỗi không tạo dấu / preedit literal | Gõ ký tự hợp lệ và ký tự chuyển literal | Chi phí nhánh thường và fallback |
| B4 | Backspace | Gõ từ có dấu rồi xóa 1/many ký tự | Tái dựng, chuyển UTF-8/code point và tính đúng raw/preedit |
| B5 | Commit spell-check bật/tắt | Gõ rồi commit từ hợp lệ và không hợp lệ với dictionary được xác minh | Chi phí lookup và nhánh commit |
| B6 | Macro bật/tắt | Commit trigger có/không macro | Chi phí tra macro; không đo nhầm thời gian đọc file |
| B7 | Từ dài / nhiều lần xử lý dấu | Chuỗi cố định được ghi vào benchmark | Độ nhạy với độ dài và tail latency |

Protocol đề xuất: 5 lượt warm-up không ghi kết quả; tối thiểu 30 batch đo độc
lập cho mỗi workload, với số thao tác mỗi batch đủ lớn để vượt độ phân giải
đồng hồ. Ghi số thao tác, thời gian tổng và phân phối latency từng phím (median,
p95, p99 nếu số mẫu đủ lớn), min/max và độ phân tán. Lưu raw samples cùng
summary để tránh kết luận từ một lần chạy. Không trộn kết quả workload khác
nhau thành một trung bình duy nhất.

### 4.3 Đo đường Fcitx đầu-cuối

Chạy addon trong một phiên Fcitx5 kiểm thử tách biệt, với client hỗ trợ client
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

Baseline chưa được tạo trong lần lập kế hoạch này. Không được ghi số liệu giả
vào `IMPORTANT_NOTES.md`; cập nhật Performance Records sau khi phép đo thật
được chạy.

## 5. Các giai đoạn thực hiện

### Giai đoạn 0 — Chốt oracle chức năng và phép đo

**Phạm vi:** Không thay đổi hành vi sản phẩm, chưa tối ưu code.

1. Chuẩn bị cấu hình build benchmark và các workload B1–B7.
2. Xác định dictionary/macro thực dùng; chạy regression test hiện tại.
3. Làm rõ test Backspace đang khẳng định hành vi gì: hiện test xác nhận raw
   commit sau Backspace còn giữ phím đã xóa. Trước khi sửa, chốt oracle dựa trên
   UX mong muốn (commit phần đang hiển thị hay giữ lại chuỗi phím gốc) và viết
   test theo oracle đó. Không âm thầm đổi assertion chỉ để test xanh.
4. Ghi baseline engine và adapter theo mục 4.

**Điều kiện hoàn tất:** Có môi trường/workload lặp lại được, kết quả correctness
được lưu, và bảng số đo có raw data. Nếu chưa có Fcitx client/headless harness
tái lập, giới hạn tuyên bố độ trễ vào điểm đo thực sự có thể quan sát.

### Giai đoạn 1 — Xác định bottleneck bằng profiling

Profile cùng workloads, tập trung phân tách:

* `VietnameseInputMethod::processKey()` và `result()`;
* `InputSchema::match()` và `VietnamesePhonology`/ICU normalization;
* `reconstructCached()` (cache hiện chỉ giữ một key/value);
* `SyllableDict::isValidWord()` trên đường commit;
* `applyMacro()`/file loading (phân biệt I/O nạp config với lookup commit);
* `VipyState::keyEvent()` và `updatePreedit()`/Fcitx input panel.

Dùng profiler sampling hoặc instrumentation có chi phí đã đánh giá; khi
instrumentation làm thay đổi latency, dùng profiling để tìm hotspot và benchmark
không instrument để xác nhận tác động. Không suy ra bottleneck chỉ từ số lần
gọi ICU hoặc từ comment tối ưu sẵn có trong source.

**Điều kiện hoàn tất:** Báo cáo top hotspot với thời gian/tỷ trọng hoặc số lần
gọi trên workload cụ thể, cùng giới hạn/độ nhiễu. Chỉ chọn một bottleneck
đáng kể cho mỗi lượt tối ưu.

### Giai đoạn 2 — Tối ưu engine thuần theo số liệu

Với hotspot được xác nhận:

1. Viết một giả thuyết cụ thể theo format:
   * **Observation:** workload, build, số liệu profile/benchmark.
   * **Hypothesis:** hoạt động nào gây chi phí và vì sao thay đổi đề xuất giảm
     đúng hoạt động đó.
   * **Expected effect:** metric sẽ thay đổi và mức ước lượng có cơ sở.
2. Chọn thay đổi nhỏ nhất trong đúng component (ví dụ giảm chuyển đổi/chuẩn
   hóa trùng lặp chỉ khi profile xác nhận; không mặc định thêm cache).
3. Thêm/sửa test correctness nếu thay đổi ảnh hưởng đến behavior; chạy toàn bộ
   regression target liên quan.
4. Đo lại B1–B7 trên cùng máy, cùng compiler/build flags, cùng dữ liệu và cùng
   protocol; so median/tail latency và variation.
5. Ghi change, số liệu, correctness và KEEP/REJECT trong Performance Records.
   Nếu cải thiện nằm trong nhiễu hoặc có regression chức năng/tail latency,
   revert phần tối ưu đó và ghi kết quả đã xác minh vào Failed Approaches khi
   thực sự là một hướng thử thất bại.

Các vị trí như cache reconstruction, bảng phonology đã precompute và tra cứu
dictionary là những phần hiện có trong source; chúng không được xem là bằng
chứng rằng còn có thể tối ưu thêm. Đo trước khi thay đổi hoặc mở rộng chúng.

### Giai đoạn 3 — Tối ưu adapter/UI Fcitx5 theo số liệu

Chỉ thực hiện nếu profiling đầu-cuối cho thấy adapter/UI chiếm phần đáng kể:

1. Đo riêng cost của reset/set preedit/update UI và khác biệt client preedit
   so với fallback input panel.
2. Kiểm tra hợp đồng Fcitx5 cho lifetime của `fcitx::Text`, cursor unit,
   `InputPanel` reset/update và `filterAndAccept()` trước khi đổi cách gọi.
   `updatePreedit()` hiện đặt cursor bằng `preeditStr.size()` (byte UTF-8),
   trong khi core `ProcessResult::cursor` tính số code point nhưng adapter
   hiện không dùng giá trị đó; xác minh API yêu cầu đơn vị nào và tạo test Unicode
   phù hợp trước khi sửa.
3. Giảm cập nhật thừa/chỉ cập nhật thành phần thay đổi nếu Fcitx API cho phép
   và trace chứng minh có lợi. Không bỏ cập nhật bắt buộc của client hay làm
   preedit stale để giảm số lần gọi.
4. Kiểm chứng phím được consume/forward đúng, commit không mất/nhân đôi, input
   panel/client preedit sạch khi reset/activate/deactivate/focus change.
5. Đo lại end-to-end trên cùng client/capability; giữ thay đổi chỉ khi cải thiện
   có thể lặp lại.

Không thêm thread/asynchronous processing cho từng phím nếu chưa có vấn đề
được đo và mô hình đồng bộ/lifetime Fcitx đã được thiết kế rõ. Xử lý phím đồng
bộ giúp giữ thứ tự event; thay đổi sang async có rủi ro UX/concurrency lớn và
không phải mục tiêu mặc định.

### Giai đoạn 4 — Native packaging, cấu hình và vòng đời

Rà soát theo checklist tương thích trước khi sửa:

* Addon được đăng ký, load on demand, metadata `Addon`/`InputMethod` và entry
  cài đặt khớp với tên module/config.
* Mọi state composition vẫn gắn với input context; đổi cấu hình/mode commit
  hoặc reset theo invariant N001 trong `IMPORTANT_NOTES.md`.
* Chuyển tiếp phím không được addon xử lý; modifier/release, keypad, navigation,
  Escape, Backspace, Enter/Space, dấu câu được kiểm thử trong Fcitx thật.
* Preedit hỗ trợ cả client có `CapabilityFlag::Preedit` lẫn fallback panel;
  cursor Unicode, underline/format và reset UI hoạt động nhất quán.
* Dictionary, macro, icon và config paths phù hợp XDG/Fcitx packaging, có kiểm
  tra lỗi/diagnostic khi tài nguyên cần thiết không nạp được. Cần phân biệt
  “spell-check không thể hoạt động do thiếu dictionary” với từ hợp lệ.
* Cài đặt module dùng `${FCITX_INSTALL_ADDONDIR}`, config dùng các thư mục
  Fcitx, data dùng `${VIPY_DATA_DIR}`, và install prefix có thể override.
* Tùy chọn `VIPY_ENABLE_NATIVE_OPTIMIZATIONS` vẫn OFF mặc định cho package
  portable; đo riêng cấu hình native CPU/LTO chỉ cho binary dùng trên máy build.

Giai đoạn này là compatibility/correctness, không tự động được tính là tối ưu
độ trễ. Cần issue/đo riêng nếu có claim hiệu năng.

### Giai đoạn 5 — So sánh build flags

Chỉ benchmark cờ build sau khi có baseline cấu hình hiện tại:

1. Giữ nguyên source, compiler, dữ liệu và workload; so build mặc định với
   build bật `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`.
2. Ghi `-O3`, `-march=native`, LTO thực tế, thời gian build, kích thước module,
   latency/throughput và kết quả correctness.
3. Không dùng kết quả build `-march=native` để khẳng định cải thiện trên CPU
   khác; không bật cờ này trong release portable nếu không có matrix máy đích
   và chính sách package rõ ràng.
4. Giữ cờ tối ưu tùy chọn chỉ khi metric mục tiêu cải thiện đáng kể, không có
   lỗi tương thích/size/build unacceptable và lợi ích đúng với use case local.

### Giai đoạn 6 — Xác nhận cuối và cập nhật tài liệu

* Chạy build sạch/relevant build, `ctest`, regression Unicode/Telex/VNI, và
  kiểm tra thủ công trên Fcitx5 cho các client/capability đã xác định.
* Chạy lại benchmark cùng protocol; báo median và percentile, số lượt, độ phân
  tán, thay đổi tuyệt đối/tương đối, môi trường và commit/source state.
* Kiểm tra CPU/RAM/startup/config reload nếu thay đổi chạm tới các metric đó;
  không tuyên bố cải thiện chỉ từ metric không liên quan.
* Rà `git diff`, xác nhận không có thay đổi ngoài phạm vi.
* Cập nhật `Agent/IMPORTANT_NOTES.md`: Performance Records chỉ ghi số liệu đo
  thật; thêm BOTTLENECK/BASELINE/OPTIMIZATION khi đủ chứng cứ; Failed Approaches
  chỉ ghi hướng đã thử và kết quả thực; cập nhật Warning nếu đã được giải quyết.
* Nếu có thay đổi API/hành vi/package behavior, đồng bộ README/config docs
  trong cùng thay đổi.

## 6. Cổng quyết định (go/no-go)

| Cổng | GO khi | NO-GO khi |
| ---- | ------ | --------- |
| Baseline | Workload, build, data và máy có thể lặp lại; correctness oracle đã xác định. | Không rõ dữ liệu được nạp, workload thay đổi hoặc test đang mã hóa bug chưa được phân loại. |
| Chọn bottleneck | Profile chỉ ra hotspot bằng số liệu trên workload đại diện. | Chỉ dựa vào cảm giác, source comment hoặc số dòng code. |
| Giữ optimization | Cùng workload cho thấy cải thiện ổn định vượt dao động; correctness giữ nguyên; chi phí bảo trì hợp lý. | Kết quả nằm trong nhiễu, regression khác bị bỏ qua hoặc thay đổi quá rộng. |
| Gọi là native Fcitx5 | Vòng đời/API/config/package/preedit/key forwarding hoạt động qua Fcitx thực. | Chỉ unit test engine độc lập hoặc build thành công nhưng chưa kiểm tra tích hợp. |
| Phát hành portable | Không phụ thuộc CPU build host; config/data/install paths và dependencies được xác minh. | Release bật CPU-specific flag mà không đảm bảo máy đích tương thích. |

## 7. Thứ tự ưu tiên và phạm vi thay đổi

1. Tạo baseline + profiler/tracing tối thiểu; chưa thay logic production.
2. Phân loại và chốt correctness của Backspace/raw commit; chỉ sửa nếu hành vi
   hiện tại không đúng mong muốn đã thống nhất.
3. Tối ưu hotspot engine đã đo, từng thay đổi một.
4. Tối ưu Fcitx adapter/UI chỉ khi end-to-end trace xác nhận.
5. Rà native lifecycle/packaging và xác nhận trên Fcitx5.
6. Đánh giá build flags riêng, giữ portable default.

Kế hoạch này không phê duyệt trước bất kỳ thay đổi code cụ thể nào. Mỗi thay
đổi phải bắt đầu bằng quan sát đo được và có quyết định KEEP/REJECT sau đo lại.
