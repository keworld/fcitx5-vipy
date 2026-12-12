cmake_minimum_required(VERSION 3.16)
project(fcitx5-vipy VERSION 1.2.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Fcitx5 normally installs system addons below /usr, so use that as the
# default while still allowing packagers to override the prefix.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Default install prefix" FORCE)
endif()

# Cấu hình tối ưu hóa biên dịch theo hướng build ổn định và portable.
# -march=native / -flto được bật tùy chọn để dễ publish trên máy local mà không
# ép buộc mọi distro/CI đều phải build theo CPU target cụ thể.
option(VIPY_ENABLE_NATIVE_OPTIMIZATIONS "Enable native CPU tuning and LTO for local release builds" OFF)
option(VIPY_BUILD_BENCHMARKS "Build standalone Vietnamese input latency benchmarks" OFF)

add_compile_options(-O3 -fvisibility=hidden -fvisibility-inlines-hidden)
if(VIPY_ENABLE_NATIVE_OPTIMIZATIONS)
    add_compile_options(-march=native -flto)
    add_link_options(-flto)
endif()

include(GNUInstallDirs)

# Tìm kiếm các phụ thuộc bắt buộc
find_package(Fcitx5Utils REQUIRED)
find_package(Fcitx5Core REQUIRED)
find_package(ICU COMPONENTS uc i18n REQUIRED)
set(VIPY_DATA_DIR "${CMAKE_INSTALL_DATADIR}/fcitx5-vipy/data"
        CACHE PATH "System directory for Vipy data files")

include(CTest)

# Load thư mục con
add_subdirectory(src)
add_subdirectory(data)
if(BUILD_TESTING)
    add_executable(vipy-vietnamese-regression
            tests/vietnamese_regression.cpp
            src/vietnamese/vietnamese_phonology.cpp
            src/vietnamese/input_schema.cpp
            src/vietnamese/syllable_dict.cpp
            src/vietnamese/macro.cpp
            src/vietnamese/vietnamese_input_method.cpp)
    target_include_directories(vipy-vietnamese-regression PRIVATE src)
    target_compile_definitions(vipy-vietnamese-regression PRIVATE
            VIPY_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DICT_DIR="${CMAKE_SOURCE_DIR}/data/dict")
    target_link_libraries(vipy-vietnamese-regression PRIVATE ICU::uc ICU::i18n)
    target_compile_options(vipy-vietnamese-regression PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    add_test(NAME vipy-vietnamese-regression COMMAND vipy-vietnamese-regression)

    add_executable(vipy-config-regression tests/vipy_config_test.cpp)
    target_include_directories(vipy-config-regression PRIVATE src)
    target_link_libraries(vipy-config-regression PRIVATE
            Fcitx5::Core Fcitx5::Utils)
    target_compile_options(vipy-config-regression PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    add_test(NAME vipy-config-regression COMMAND vipy-config-regression)

    add_executable(vipy-charset-regression
            tests/output_charset_test.cpp
            src/vietnamese/output_charset.cpp)
    target_include_directories(vipy-charset-regression PRIVATE src)
    target_link_libraries(vipy-charset-regression PRIVATE ICU::uc ICU::i18n)
    target_compile_options(vipy-charset-regression PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    add_test(NAME vipy-charset-regression COMMAND vipy-charset-regression)

    add_executable(vipy-bamboo-parity-regression
            tests/bamboo_parity_test.cpp
            src/vietnamese/vietnamese_phonology.cpp
            src/vietnamese/input_schema.cpp
            src/vietnamese/syllable_dict.cpp
            src/vietnamese/macro.cpp
            src/vietnamese/vietnamese_input_method.cpp)
    target_include_directories(vipy-bamboo-parity-regression PRIVATE src)
    target_compile_definitions(vipy-bamboo-parity-regression PRIVATE
            VIPY_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DICT_DIR="${CMAKE_SOURCE_DIR}/data/dict")
    target_link_libraries(vipy-bamboo-parity-regression PRIVATE ICU::uc ICU::i18n)
    target_compile_options(vipy-bamboo-parity-regression PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    add_test(NAME vipy-bamboo-parity-regression
            COMMAND vipy-bamboo-parity-regression)

    add_executable(vipy-dictionary-path-regression
            tests/dictionary_path_regression.cpp
            src/vietnamese/syllable_dict.cpp)
    target_include_directories(vipy-dictionary-path-regression PRIVATE src)
    target_compile_definitions(vipy-dictionary-path-regression PRIVATE
            VIPY_DATA_DIR="${CMAKE_SOURCE_DIR}/data/dict"
            VIPY_SOURCE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DICT_DIR="${CMAKE_SOURCE_DIR}/data/dict")
    target_link_libraries(vipy-dictionary-path-regression PRIVATE ICU::uc ICU::i18n)
    target_compile_options(vipy-dictionary-path-regression PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    add_test(NAME vipy-dictionary-xdg-path
            COMMAND vipy-dictionary-path-regression xdg)
    add_test(NAME vipy-dictionary-home-path
            COMMAND vipy-dictionary-path-regression home)
    add_test(NAME vipy-dictionary-missing
            COMMAND vipy-dictionary-path-regression missing)
    add_test(NAME vipy-dictionary-shared-instance
            COMMAND vipy-dictionary-path-regression shared-instance)
endif()

if(VIPY_BUILD_BENCHMARKS)
    add_executable(vipy-vietnamese-benchmark
            tests/vietnamese_benchmark.cpp
            src/vietnamese/vietnamese_phonology.cpp
            src/vietnamese/input_schema.cpp
            src/vietnamese/syllable_dict.cpp
            src/vietnamese/macro.cpp
            src/vietnamese/vietnamese_input_method.cpp)
    target_include_directories(vipy-vietnamese-benchmark PRIVATE src)
    target_compile_definitions(vipy-vietnamese-benchmark PRIVATE
            VIPY_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
            VIPY_SOURCE_DICT_DIR="${CMAKE_SOURCE_DIR}/data/dict")
    target_link_libraries(vipy-vietnamese-benchmark PRIVATE ICU::uc ICU::i18n)
    target_compile_options(vipy-vietnamese-benchmark PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
