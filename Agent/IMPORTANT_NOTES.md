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
| N002 | CONSTRAINT | Build | Critical | The project requires C++20, CMake 3.16+, Fcitx5 Core and Utils, ICU `uc`/`i18n`, and `rsvg-convert` at build time. The CMake minimum is 3.16 even though README currently says 3.10. | `CMakeLists.txt`, `src/CMakeLists.txt`, `data/CMakeLists.txt`, `README.md` | 2026-10-03 | Active |
| N003 | WARNING | Spell-check dictionary | High | `SyllableDict` is a process-wide singleton and loads only the first readable dictionary candidate. If none is loaded, `isValidWord()` treats words as valid; verify that dictionary data is installed or found when validating spell-check behavior. In the default candidate list the user dictionary under `~/.config/fcitx5-vipy/data/` comes after install/build paths, so it does not necessarily override them. | `src/vietnamese/syllable_dict.cpp`: `instance()`, `load()`, `isValidWord()` | 2026-10-03 | Active |
| N004 | DISCOVERY | Data lookup | High | Macro selection in `macroFilePath()` prefers a user macro under `$XDG_CONFIG_HOME/fcitx5-vipy/data/` (or `~/.config/...`) and otherwise selects the compiled system data path. This selection differs from the syllable dictionary's candidate order. | `src/engine/vipy_state.cpp`: `macroFilePath()`; `src/vietnamese/macro.cpp`: `resolve()` | 2026-10-03 | Active |
| N005 | INVARIANT | Vietnamese text processing | High | Phonology normalizes Vietnamese text and performs case conversion through ICU Unicode helpers. Keep character-level transformations Unicode-aware; UTF-8 byte offsets are not interchangeable with character positions. | `src/vietnamese/unicode.hpp`; `src/vietnamese/vietnamese_phonology.cpp` | 2026-10-03 | Active |
| N006 | INVARIANT | Commit behavior | High | `commitText()` uses dictionary membership for validity when spell-check is enabled and phonological shape when it is disabled. With automatic decomposition enabled, invalid marked text falls back to raw keystrokes when stripping marks changes the text; with decomposition disabled, spell-check still falls back to raw input for invalid words. Preserve the independent switches and regression coverage. | `src/vietnamese/vietnamese_input_method.cpp`: `commitText()`; `tests/vietnamese_regression.cpp`: spell-check/decomposition cases | 2026-10-03 | Active |

## Performance Records

| ID   | Target | Bottleneck | Hypothesis | Change | Baseline | Result | Decision |
| ---- | ------ | ---------- | ---------- | ------ | -------- | ------ | -------- |
| P001 | Chưa có benchmark hiệu năng được ghi nhận | Chưa đo bằng profiler/benchmark | Chưa có giả thuyết dựa trên số liệu | Không ghi nhận tối ưu nào là đã được xác nhận; comment tối ưu trong source không thay thế phép đo | Chưa đo (thiếu workload, môi trường và số lần chạy) | Chưa đo | Không kết luận hiệu năng; lập baseline và xác định bottleneck trước khi tối ưu |

## Critical Warnings

| ID   | Component | Warning | Why It Matters | Required Action | Status |
| ---- | --------- | ------- | -------------- | --------------- | ------ |
| W001 | Dictionary / spell-check | Nếu không tìm thấy file từ điển, `words_` rỗng và `isValidWord()` chấp nhận mọi từ; đường dẫn dữ liệu người dùng chỉ được thử sau các candidate mặc định. | Spell-check có thể trông như đang bật nhưng không từ chối từ sai; file người dùng không nhất thiết được ưu tiên. | Khi kiểm tra hành vi spell-check, xác minh candidate nào đã được đọc và đảm bảo dữ liệu đã cài đúng đường dẫn. | Active |
| W002 | Macro loading | `loadMacros()` trả về `0` khi không mở được file, nhưng `setMacroFile()` bỏ qua giá trị trả về; việc không tìm thấy file không được báo lỗi tại đây. | Macro có thể không hoạt động mà không có tín hiệu lỗi rõ ràng cho caller. | Khi chẩn đoán macro, xác minh file thực tế được resolve/tồn tại; không xem việc cấu hình macro là bằng chứng file đã nạp. | Active |
| W003 | Backspace / commit | Backspace xóa một byte ASCII khỏi `raw_` nhưng xóa một ký tự Unicode hiển thị khỏi `base_`; test hiện ghi nhận sau khi xóa từ preedit `tiến` thành `tiế`, `commitText()` trả lại `tieensfj`. | Raw keystrokes và preedit có thể lệch nhau, khiến nội dung commit sau Backspace không khớp với phần đang hiển thị. | Giữ regression test này; nếu sửa phải kiểm tra đồng thời preedit, raw input và kết quả commit sau nhiều lần Backspace. | Active |

## Failed Approaches

| ID   | Component | Approach | Observed Result | Reason Rejected | Do Not Repeat |
| ---- | --------- | -------- | --------------- | --------------- | ------------- |
| — | — | Chưa có failed approach nào được ghi nhận hoặc chứng minh trong tài liệu/mã nguồn đã kiểm tra. | Không có kết quả thử nghiệm thất bại được xác minh để trích dẫn. | Không được suy diễn từ comment, giả thuyết hoặc regression test thành lịch sử thử nghiệm. | N/A |

## Decisions

| ID   | Date | Decision | Reason | Alternatives Rejected | Status |
| ---- | ---- | -------- | ------ | --------------------- | ------ |
| D001 | 2026-10-03 | Build mặc định không bật `-march=native` và LTO; chỉ bật qua `VIPY_ENABLE_NATIVE_OPTIMIZATIONS`. | CMake ghi rõ để giữ build portable, không ép CPU target của máy build lên package/CI. | Source không ghi lại lựa chọn/thử nghiệm nào đã bị loại khác. | Active |
| D002 | 2026-10-03 | Dùng `/usr` làm install prefix mặc định khi CMake vẫn ở giá trị mặc định; cho phép packager override. | Comment CMake nêu Fcitx5 thường cài addon hệ thống dưới `/usr` và cần hỗ trợ prefix tùy chỉnh. | Source không ghi lại lựa chọn/thử nghiệm nào đã bị loại khác. | Active |
