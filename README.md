# fcitx5-vipy
Fcitx5 Vietnamese Input Method \
Bộ gõ tiếng Việt dành cho Fcitx5 trên Linux.

## 🛠 Tính năng chính
- Hỗ trợ kiểu gõ Telex/VNI cơ bản.
- Tích hợp trực tiếp với bộ gõ Fcitx5.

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
4. Cài đặt vào hệ thống: 
```

Khi đóng gói cho Arch Linux, package nên phụ thuộc `icu` lúc chạy và
`librsvg` lúc build (project dùng `rsvg-convert` để tạo status icon).
sudo make install
