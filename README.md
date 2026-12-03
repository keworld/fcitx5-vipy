# fcitx5-vipy
Fcitx5 Vietnamese Input Method \
Bộ gõ tiếng Việt dành cho Fcitx5 trên Linux.

## 🛠 Tính năng chính
- Kiểu gõ Telex, VNI và custom keymap theo định dạng bamboo.
- Hỗ trợ dấu kiểu cũ/mới (`òa` hoặc `oà`), gõ tự do và tự khôi phục từ không hợp lệ.
- 7 bảng mã đầu ra: Unicode (UTF-8), TCVN3 (ABC), VNI Windows, VIQR,
  BKHCM 2, Unicode C string Hex và NCR Decimal.
- Kiểm tra chính tả, macro (tự đổi HOA/thường theo từ khóa) và khôi phục
  phím gõ gốc.
- Menu trạng thái giống fcitx5-bamboo: Input Method, Output charset,
  Spell check và Macro. Hai tùy chọn `Enable lone w` và
  `Enable automatic decomposition` chỉ nằm trong công cụ cấu hình.

## 📋 Yêu cầu hệ thống
- Linux (Arch Linux, Ubuntu, Debian,...)
- Fcitx5 development libraries (`fcitx5`, `libfcitx5utils-dev`)
- C++20 compiler (GCC / Clang)
- ICU (Unicode normalization and case conversion)
- CMake (>= 3.16)

## 👁️‍🗨️ Demo
![Demo](./assets/demo.GIF)

## 🚀 Hướng dẫn biên dịch và cài đặt
1. Cài đặt gói phụ thuộc:

**Arch Linux:**
```bash
sudo pacman -S fcitx5 cmake gcc icu
```
**Ubuntu/Debian:**
```bash
sudo apt install libfcitx5utils-dev libicu-dev cmake g++
```
2. Clone repository:
```bash
git clone https://github.com/keworld/fcitx5-vipy.git
cd fcitx5-vipy
```
3. Tạo thư mục build và biên dịch:
```bash
mkdir build && cd build
cmake ..
make
```
   Dữ liệu từ điển và macro mặc định được cài vào
   `/usr/share/fcitx5-vipy/data`. Engine là C++ native, không cần Python
   runtime; dữ liệu trong `$XDG_CONFIG_HOME/fcitx5-vipy/data/` (hoặc
   `~/.config/fcitx5-vipy/data/` nếu chưa đặt `XDG_CONFIG_HOME`) được ưu tiên.
   Nếu muốn tối ưu hóa cho local release build, có thể bật tùy chọn:
```bash
cmake .. -DVIPY_ENABLE_NATIVE_OPTIMIZATIONS=ON
make
```
4. Cài đặt vào hệ thống:
```bash
sudo make install
```

   Để build và chạy benchmark latency của engine thuần (không đo thời gian
   Fcitx/client cập nhật giao diện):
```bash
cmake -S . -B build-bench -DVIPY_BUILD_BENCHMARKS=ON -DBUILD_TESTING=OFF
cmake --build build-bench --target vipy-vietnamese-benchmark
./build-bench/vipy-vietnamese-benchmark --raw-file latency-samples.csv
./build-bench/vipy-vietnamese-benchmark --startup-only
./build-bench/vipy-vietnamese-benchmark --strip-tone-only
./build-bench/vipy-vietnamese-benchmark --can-grow-only
```
`--strip-tone-only` measures focused NFC/NFD `stripTone()` workloads. These
focused modes measure phonology/engine only, not Fcitx/client UI latency.

Khi đóng gói cho Arch Linux, package nên phụ thuộc `icu` lúc chạy và
`librsvg` lúc build (project dùng `rsvg-convert` để tạo status icon).

## ⚙️ Tùy chọn

Mở `fcitx5-configtool`, chọn addon **Vipy** để chỉnh các tùy chọn sau.
Các khóa cũ (`InputMethod`, `EnableLoneW`, `EnableSpellCheck`,
`EnableMacro`, `EnableAutoDecompose`) vẫn giữ nguyên tên và giá trị mặc định.

| Tùy chọn | Khóa config | Mặc định | Mô tả |
| --- | --- | --- | --- |
| Input Method | `InputMethod` | `Telex` | `Telex`, `VNI` hoặc `Custom` (custom keymap). |
| Enable lone w | `EnableLoneW` | bật | Cho phép `w` đứng một mình thành `ư`. |
| Enable spell checking | `EnableSpellCheck` | bật | Kiểm tra từ với từ điển tiếng Việt. |
| Enable macros | `EnableMacro` | bật | Bật macro. |
| Enable automatic decomposition | `EnableAutoDecompose` | bật | Tự tách ký tự có dấu khi cần. |
| Use oà, uý (instead of òa, úy) | `ModernStyle` | tắt | Đặt dấu kiểu mới. |
| Allow type with more freedom | `FreeMarking` | bật | Cho phép gõ dấu tự do hơn. |
| Auto restore keys with invalid words | `AutoNonVnRestore` | bật | Từ không hợp lệ được trả về đúng phím đã gõ; tắt thì giữ nguyên chữ đã biến đổi. |
| Output charset | `OutputCharset` | `Unicode` | Một trong 7 bảng mã bên dưới. |
| Underline the preedit text | `DisplayUnderline` | bật | Gạch chân chữ đang gõ (khi client hỗ trợ preedit). |
| Capitalize macro | `CapitalizeMacro` | bật | Từ khóa macro toàn thường/toàn HOA sẽ đổi macro theo. |
| Restore Key Stroke | `RestoreKeyStroke` | trống | Tổ hợp phím khôi phục nguyên văn phím đã gõ (ví dụ `Shift+space`). |
| Custom Keymap | `CustomKeymap` | trống | Bảng keymap riêng, xem bên dưới. |

### Bảng mã đầu ra

Danh sách cố định, đúng thứ tự trong menu **Output charset**:

1. Unicode (UTF-8)
2. TCVN3 (ABC)
3. VNI Windows
4. VIQR
5. BKHCM 2
6. Unicode C string Hex
7. NCR Decimal

Chỉ văn bản đã commit được chuyển bảng mã; chữ preedit trong lúc gõ luôn là
Unicode để không ảnh hưởng tới việc hiển thị và sửa từ.

### Custom keymap

Chọn `InputMethod = Custom`, sau đó thêm từng dòng key/giá trị trong mục
**Custom Keymap** của công cụ cấu hình. File được lưu tại
`$XDG_CONFIG_HOME/fcitx5/conf/vipy-custom-keymap.conf` (thường là
`~/.config/fcitx5/conf/vipy-custom-keymap.conf`) và có dạng:

```ini
[CustomKeymap/0]
Key=s
Value=DauSac

[CustomKeymap/1]
Key=f
Value=DauHuyen

[CustomKeymap/2]
Key=a
Value=A_Â

[CustomKeymap/3]
Key=d
Value=D_Đ
```

- `Key` là phím kích hoạt (một ký tự).
- `Value` là định nghĩa kiểu bamboo-core: `DauSac`, `DauHuyen`, `DauHoi`,
  `DauNga`, `DauNang`, hoặc dạng `A_Â` (ký tự gốc + ký tự có dấu).
- Với ví dụ trên: `aas` → `ấ`, `af` → `à`, `dd` → `đ`.

## 🧪 Kiểm thử
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
