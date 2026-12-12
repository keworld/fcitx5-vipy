add_library(vipy MODULE
        # Headers (Khai báo để CLion nhận diện project target)
        input_method.hpp
        engine/vipy_config.hpp
        engine/vipy_custom_keymap.hpp
        fcitx5/vipy-icon-resolver.hpp
        vietnamese/unicode.hpp
        vietnamese/config_keys.hpp
        vietnamese/output_charset.hpp
        vietnamese/data_paths.hpp
        vietnamese/key_tokens.hpp
        vietnamese/tone_tables.hpp
        vietnamese/vietnamese_phonology.hpp
        vietnamese/input_schema.hpp
        vietnamese/syllable_dict.hpp
        vietnamese/macro.hpp
        vietnamese/vietnamese_input_method.hpp

        # Sources
        fcitx5/vipy-icon-resolver.cpp
        vietnamese/vietnamese_phonology.cpp
        vietnamese/input_schema.cpp
        vietnamese/syllable_dict.cpp
        vietnamese/macro.cpp
        vietnamese/output_charset.cpp
        vietnamese/vietnamese_input_method.cpp
        engine/vipy_state.cpp
        engine/mode_action.cpp
        engine/vipy_engine.cpp
        engine/vipy_addon_factory.cpp
)

# Định nghĩa Include Directories
target_include_directories(vipy PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(vipy PRIVATE
        FCITX_VIPY_ICON_DIR="${CMAKE_INSTALL_FULL_DATADIR}/icons/hicolor/scalable/apps"
        VIPY_ICON_ROOT="${CMAKE_INSTALL_FULL_DATADIR}/icons/hicolor"
        VIPY_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/fcitx5-vipy/data"
        VIPY_SOURCE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
        VIPY_SOURCE_DICT_DIR="${CMAKE_SOURCE_DIR}/data/dict"
)

# Link thư viện Fcitx5
target_link_libraries(vipy PRIVATE
        Fcitx5::Core
        Fcitx5::Utils
        ICU::uc
        ICU::i18n
        ${CMAKE_DL_LIBS}
)

set(VIPY_WARNING_OPTIONS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

target_compile_options(vipy PRIVATE ${VIPY_WARNING_OPTIONS})

# Loại bỏ tiền tố 'lib' mặc định để sinh ra vipy.so thay vì libvipy.so
set_target_properties(vipy PROPERTIES PREFIX "")

# Cài đặt target module vào thư mục addon do Fcitx5 xác định.
# Biến này cũng xử lý đúng prefix tùy chỉnh và cấu hình multiarch của distro.
install(TARGETS vipy DESTINATION ${FCITX_INSTALL_ADDONDIR})