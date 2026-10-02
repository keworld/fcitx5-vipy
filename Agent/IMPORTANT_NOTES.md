# IMPORTANT_NOTES.md

> Persistent engineering memory for the current project.
>
> Record only information that can prevent mistakes, preserve discoveries,
> or improve future implementation decisions.
>
> Do not use this file as a general development diary.

## Categories

| Category       | Purpose                                                        |
| -------------- | -------------------------------------------------------------- |
| `INVARIANT`    | Behavior or property that must never be broken                 |
| `CONSTRAINT`   | Technical limitation or project restriction                    |
| `DISCOVERY`    | Important fact discovered through investigation or measurement |
| `BOTTLENECK`   | Confirmed performance bottleneck                               |
| `FAILED`       | Approach tested and proven ineffective or harmful              |
| `DECISION`     | Important engineering decision and its reason                  |
| `WARNING`      | Known risk or easily repeated mistake                          |
| `DEPENDENCY`   | Important dependency or interaction between components         |
| `BASELINE`     | Important measured baseline                                    |
| `OPTIMIZATION` | Confirmed optimization and measured result                     |

## Rules

1. Record only verified or explicitly stated information.
2. Never record guesses as facts.
3. Record failed approaches so they are not repeated.
4. Record important constraints before implementing changes that depend on them.
5. Performance claims must include measurements.
6. Keep entries concise and actionable.
7. Update an existing entry instead of creating duplicates when possible.
8. Remove obsolete information when it is proven no longer valid.
9. Do not record temporary implementation details unless they are important for future work.

## Notes

| ID   | Category   | Component | Importance | Note | Evidence / Measurement | Date | Status |
| ---- | ---------- | --------- | ---------- | ---- | ---------------------- | ---- | ------ |
| N001 | INVARIANT  | Fcitx input state | Critical | Composition state belongs to each `VipyState`/input context. Before applying configuration changes, `resetAllStates()` commits and resets each state, then synchronizes its config; preserve this ordering so pending input is not discarded and contexts do not share composition. | `src/engine/vipy_engine.cpp`: `stateFactory_`, `resetAllStates()`; `src/engine/vipy_state.cpp`: `syncConfig()` | 2026-10-03 | Active |
| N002 | CONSTRAINT | Build | Critical | The project requires C++20, CMake 3.16+, Fcitx5 Core and Utils, ICU `uc`/`i18n`, and `rsvg-convert` at build time. Keep README's stated CMake minimum synchronized with `CMakeLists.txt`. | `CMakeLists.txt`, `src/CMakeLists.txt`, `data/CMakeLists.txt`, `README.md` | 2026-10-03 | Active |
| N003 | WARNING | Spell-check dictionary | High | `SyllableDict` is a process-wide singleton and loads only the first readable candidate. `FCITX_TELEX_DICT` overrides default lookup; otherwise `$XDG_CONFIG_HOME/fcitx5-vipy/data/` or `~/.config/fcitx5-vipy/data/` is checked before system/build paths. If no dictionary loads, core `isValidWord()` accepts all words; the Fcitx adapter now emits a once-per-process warning. | `src/vietnamese/syllable_dict.cpp`: `load()`, `isValidWord()`; `src/engine/vipy_state.cpp`: warning | 2026-10-03 | Active |
| N004 | DISCOVERY | Data lookup | High | Macro selection checks the XDG/HOME user macro before the compiled system path. Dictionary lookup now follows the same user-first priority unless `FCITX_TELEX_DICT` overrides it; macro and dictionary files still use separate resolvers. | `src/engine/vipy_state.cpp`: `macroFilePath()`; `src/vietnamese/macro.cpp`: `resolve()`; `src/vietnamese/syllable_dict.cpp`: `load()` | 2026-10-03 | Active |
| N005 | INVARIANT | Vietnamese text processing | High | Phonology normalizes Vietnamese text and performs case conversion through ICU Unicode helpers. Keep character-level transformations Unicode-aware; UTF-8 byte offsets are not interchangeable with character positions. | `src/vietnamese/unicode.hpp`; `src/vietnamese/vietnamese_phonology.cpp` | 2026-10-03 | Active |
| N006 | INVARIANT | Commit behavior | High | `commitText()` uses dictionary membership for validity when spell-check is enabled and phonological shape when it is disabled. With automatic decomposition enabled, invalid marked text falls back to raw keystrokes when stripping marks changes the text; with decomposition disabled, spell-check still falls back to raw input for invalid words. Preserve the independent switches and regression coverage. | `src/vietnamese/vietnamese_input_method.cpp`: `commitText()`; `tests/vietnamese_regression.cpp`: spell-check/decomposition cases | 2026-10-03 | Active |
| N007 | INVARIANT | Backspace / commit | Critical | After editing the displayed composition with Backspace, `raw_` no longer reliably represents that composition. Invalid-word/decomposition fallback and macro retry must not commit or expand stale pre-edit keystrokes; prefer the current preedit once raw input is desynchronized. | `src/vietnamese/vietnamese_input_method.cpp`: BackSpace branch and `commitText()`; `tests/vietnamese_regression.cpp`: desynchronization regression | 2026-10-03 | Active |
| N008 | DISCOVERY | Fcitx cursor | High | `fcitx::Text::setCursor()` is documented as a byte offset. `VipyState::updatePreedit()` correctly uses `preeditStr.size()`; do not replace it with the core result's code-point cursor without converting units. | `/usr/include/Fcitx5/Core/fcitx/text.h`; `src/engine/vipy_state.cpp`; `src/vietnamese/vietnamese_input_method.cpp` | 2026-10-03 | Active |
| N009 | DISCOVERY | Performance profiling | Medium | Instrumented Release `gprof` showed `finalOf()` at 17.24% sampled self-time (3,682,004 calls) and ICU `normalize()` at 15.52% (3,181,559 calls). A direct suffix-check rewrite removed `finalOf()` from the sampled top list but was slower/noisy in paired uninstrumented tests, so it was rejected; these profiler percentages are not end-to-end latency shares. | GCC 16.2.1 `-pg` profile, 0.58s sampled run; paired benchmark result P001 | 2026-10-03 | Active |
| N010 | OPTIMIZATION | Unicode phonology path | High | Keep phonology prefix/rhyme checks in `std::u32string` once input has been decoded; normalize `UnicodeString` directly to code points rather than serializing normalized output through UTF-8 and decoding it again. This removes repeated UTF-8/ICU/code-point round trips from nested `canGrow()` checks without changing the public UTF-8 API. | P004: 7 alternating Release benchmark pairs; Telex `tieengs` median -46.8%, p95 -33.2%; VNI `du7ng2` median -39.8%, p95 -27.0%; Unicode parity regression passes | 2026-10-03 | Active |

## Performance Records

| ID   | Target | Bottleneck | Hypothesis | Change | Baseline | Result | Decision |
| ---- | ------ | ---------- | ---------- | ------ | -------- | ------ | -------- |
| P001 | Tra cứu âm cuối trong Telex/VNI | `finalOf()` có 17.24% sampled self-time trong `gprof` Release `-pg` (3,682,004 calls; instrumentation is intrusive). | Tránh substring/binary-search bằng kiểm tra suffix trực tiếp sẽ giảm latency phím. | Thử viết lại `finalOf()` bằng so sánh ký tự cuối trực tiếp; sau đo không giữ thay đổi. | Release GCC 16.2.1, 5 lần chạy xen kẽ, 30 batch × 100 chuỗi/lượt, cùng dictionary `data/dict/vietnamese.cm.dict`: Telex `tieengs` 11,329 ns median / 24,937 ns p95; Telex `dduowngf` 11,856 / 26,967; VNI `du7ng2` 8,976 / 21,922. | Thử nghiệm lần lượt +2.01%, +1.89%, +1.75% median latency; p95 cũng tăng ở các workload này. | REJECT: không có cải thiện; khôi phục implementation gốc và ghi F002. |
| P002 | Build flags `-march=native` + LTO | Chưa xác định bottleneck riêng cho build flags; so sánh là thử nghiệm cấu hình. | CPU tuning/LTO có thể cải thiện latency mà không đổi code. | So portable Release với `VIPY_ENABLE_NATIVE_OPTIMIZATIONS=ON`; giữ mặc định OFF. | 5 lần xen kẽ; Telex `tieengs` 11,124 ns median, VNI `du7ng2` 8,820 ns, module portable 358,472 bytes. | Native median lần lượt 10,992 ns (-1.19%), 8,776 ns (-0.50%); các workload khác từ -2.81% tới +35.84% (plain literal có median rất nhỏ); module native 272,216 bytes. | Không bật mặc định: latency không cải thiện nhất quán và có workload hồi quy; chỉ để tùy chọn cho local target đã xác định. |
| P003 | Khởi tạo engine/dictionary | Singleton dictionary load và prefix build nằm trong constructor đầu tiên; gprof instrumentation ghi total 19.33 ms. | Đo cold constructor trước khi quyết định thay đổi thời điểm nạp dữ liệu. | Chưa thay đổi thời điểm nạp. | 30 tiến trình mỗi bản, cùng file dictionary qua `FCITX_TELEX_DICT`, Release GCC 16.2.1; baseline median 24.50 ms, p95 27.57 ms. | Bản hiện tại median 23.77 ms, p95 26.75 ms; dải min/max rộng và chồng lấp, không đủ bằng chứng cho cải thiện. | Chưa tối ưu startup; không chuyển chi phí giữa startup/first-use khi chưa có Fcitx end-to-end đo được. |
| P004 | Đường phonology/Unicode trong `processKey()` | `canGrow()` và `isRhymePrefix()` liên tục đổi cùng chuỗi giữa UTF-8, ICU `UnicodeString` và `u32string`; chuẩn hóa còn round-trip output ICU qua UTF-8 trước khi tạo code points. | Giữ prefix/rhyme nội bộ ở `u32string` và trả kết quả normalize ICU trực tiếp thành code points sẽ giảm encode/decode và nested helper work đáng kể mà không đổi API UTF-8. | Normalize string/U32 trực tiếp từ ICU; dùng helper rhyme/prefix trên bare `u32string`; xóa các chuyển đổi UTF-8 ở nhánh `canGrow()`. | Release GCC 16.2.1, project `-O3`, cùng bundled dictionary, 5 warm-up + 30×100 chuỗi, 7 cặp chạy baseline/candidate xen kẽ. Median/p95: Telex `tieengs` 11,201/25,033 ns; `dduowngf` 11,731/27,023; VNI `du7ng2` 8,869/21,573; `a8` 10,457/11,239. | Median/p95 lần lượt 5,959 (-46.8%)/16,724 (-33.2%); 6,515 (-44.5%)/18,958 (-29.8%); 5,337 (-39.8%)/15,758 (-27.0%); 8,356 (-20.1%)/8,902 (-20.8%). Plain literal +1.8% từ median 169 ns (khác biệt tuyệt đối 3 ns). | KEEP: cải thiện lớn và nhất quán trên Telex/VNI dấu và tail latency; correctness regression + benchmark outputs pass; không suy rộng thành claim Fcitx/UI E2E. |

## Critical Warnings

| ID   | Component | Warning | Why It Matters | Required Action | Status |
| ---- | --------- | ------- | -------------- | --------------- | ------ |
| W001 | Dictionary / spell-check | Nếu không tìm thấy file từ điển, `words_` rỗng và core `isValidWord()` chấp nhận mọi từ; adapter Fcitx phát warning một lần nhưng core caller độc lập không phát log. | Spell-check không từ chối từ sai nếu thiếu dữ liệu. | Xác minh dictionary được cài/đọc trong package và benchmark; không coi warning là thay thế cho dữ liệu cần thiết. | Active |
| W002 | Macro loading | `loadMacros()` trả về `0` khi không mở được file, nhưng `setMacroFile()` bỏ qua giá trị trả về; việc không tìm thấy file không được báo lỗi tại đây. | Macro có thể không hoạt động mà không có tín hiệu lỗi rõ ràng cho caller. | Khi chẩn đoán macro, xác minh file thực tế được resolve/tồn tại; không xem việc cấu hình macro là bằng chứng file đã nạp. | Active |

## Failed Approaches

| ID   | Component | Approach | Observed Result | Reason Rejected | Do Not Repeat |
| ---- | --------- | -------- | --------------- | --------------- | ------------- |
| F001 | Benchmark workload | Giả định rằng Backspace sau `tieengs` cho preedit `tiế`, và chuỗi Telex `nguyeenxthij` cho `nguyễnthị`. | Harness dừng vì output thực tế lần lượt là `tiếng` và `nguyễnthij`; các workload không khớp input/output được kiểm chứng sẵn trong test. | Các expected values ban đầu là phỏng đoán, không phải hành vi đã xác minh; sửa fixture theo output/sequence đã kiểm tra trước khi lấy baseline. | Không dùng các expected values sai làm oracle; xác minh preedit mỗi workload trước khi benchmark. | Yes |
| F002 | Phonology / `finalOf()` | Thay tạo substring + binary search bằng nhánh so sánh trực tiếp 3 phụ âm cuối ghép và 5 phụ âm cuối đơn. | Dù `gprof` giảm phần trăm self-time được lấy mẫu của `finalOf()` từ 17.24% xuống không còn ở top, benchmark không-instrument cho latency Telex/VNI chậm hơn khoảng 0.68–2.22% median tùy workload; p95 không cải thiện. | Thay đổi bị revert vì không cải thiện end-to-end engine latency; kết quả profiler không đại diện lợi ích thật. | Không giữ hoặc lặp lại rewrite này nếu không có workload/profile mới phân biệt được kết quả. | Yes |
| F003 | Build flags | So sánh bật `-march=native` + LTO cho tất cả workload. | Một số workload nhanh hơn nhẹ, nhưng spell-check commit, macro và literal có workload chậm hơn; kết quả không nhất quán. | Không đủ cơ sở bật làm mặc định portable; option local đã có vẫn OFF mặc định. | Không dùng benchmark một CPU để mặc định phát hành binary CPU-specific. | Yes |
| F004 | Isolated Fcitx smoke test | Ba lần chạy daemon trong private D-Bus/Xvfb với staged paths; lần lượt thử paths mặc định, `--enable vipy`, và profile tạm. | Fcitx chỉ đăng ký keyboard input methods; `vi-vipy` không xuất hiện và addon branch không được nạp. Profile tạm bị Fcitx xem là không hợp lệ; một lần dùng `fcitx5-remote -q` đọc group thay vì quit, lần sau daemon được thoát bằng `-e`. | Chưa xác lập được config/profile activation cho isolated Fcitx; không thể kết luận module có lỗi runtime vì nó chưa được load. Dừng sau ba lần để tránh thử cấu hình ngẫu nhiên. | Không lặp lại các lệnh smoke test này nguyên trạng; cần harness/profile Fcitx hợp lệ có thể chọn staged `vi-vipy`. | Yes |

## Decisions

| ID   | Date | Decision | Reason | Alternatives Rejected | Status |
| ---- | ---- | -------- | ------ | --------------------- | ------ |
| D001 | 2026-10-03 | Build mặc định không bật `-march=native` và LTO; chỉ bật qua `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`. | CMake ghi rõ để giữ build portable, không ép CPU target của máy build lên package/CI. | Source không ghi lại lựa chọn/thử nghiệm nào đã bị loại khác. | Active |
| D002 | 2026-10-03 | Dùng `/usr` làm install prefix mặc định khi CMake vẫn ở giá trị mặc định; cho phép packager override. | Comment CMake nêu Fcitx5 thường cài addon hệ thống dưới `/usr` và cần hỗ trợ prefix tùy chỉnh. | Source không ghi lại lựa chọn/thử nghiệm nào đã bị loại khác. | Active |
| D003 | 2026-10-03 | Giữ cursor adapter Fcitx bằng `preeditStr.size()` (byte UTF-8). | Header Fcitx5 xác nhận `fcitx::Text::setCursor()` nhận byte offset; core `ProcessResult.cursor` đếm code point và không cùng đơn vị. | Không thay bằng cursor code-point trực tiếp; chưa có chuyển đổi cần thiết. | Active |
| D004 | 2026-10-03 | Ưu tiên user dictionary theo XDG config path, rồi HOME fallback, trước dữ liệu hệ thống/build; giữ `FCITX_TELEX_DICT` override riêng. | README đã cam kết user data ưu tiên; hỗ trợ XDG tránh bỏ sót config directory tùy chỉnh. | Candidate hệ thống-first bị loại vì không khớp docs và không cho user override hiệu quả. | Active |
