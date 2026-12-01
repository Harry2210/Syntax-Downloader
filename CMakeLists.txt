cmake_minimum_required(VERSION 3.20)
project(SyntaxDownloader VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CORE_SOURCES
    src-cpp/core/json.cpp
    src-cpp/core/utf8.cpp
    src-cpp/win32/win32_file.cpp
    src-cpp/win32/win32_registry.cpp
    src-cpp/win32/win32_clipboard.cpp
    src-cpp/win32/win32_tray.cpp
    src-cpp/win32/win32_native_messaging.cpp
    src-cpp/engine/sha256.cpp
    src-cpp/engine/http_socket.cpp
    src-cpp/engine/download_types.cpp
    src-cpp/engine/media_downloader.cpp
    src-cpp/engine/download_engine.cpp
    src-cpp/engine/url_tools.cpp
    src-cpp/bridge/extension_bridge.cpp
)

add_library(syntax_core STATIC ${CORE_SOURCES})
target_include_directories(syntax_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src-cpp)
target_compile_definitions(syntax_core PUBLIC UNICODE _UNICODE NOMINMAX)
target_link_libraries(syntax_core PUBLIC
    ws2_32
    secur32
    crypt32
    shell32
    ole32
    advapi32
    user32
    shlwapi
    uuid
)

add_executable(syntax-downloader WIN32
    src-cpp/main.cpp
    src-cpp/ui/mfc_win32.cpp
    src-cpp/ui/theme.cpp
    src-cpp/ui/speed_graph_ctrl.cpp
    src-cpp/ui/progress_dialog.cpp
    src-cpp/ui/drop_basket.cpp
    src-cpp/ui/dialogs.cpp
    src-cpp/ui/main_frame.cpp
    src-cpp/resources/resource.rc
)
target_link_libraries(syntax-downloader PRIVATE
    syntax_core
    comctl32
    comdlg32
    gdi32
    gdiplus
)
if(MINGW)
    target_link_options(syntax-downloader PRIVATE -municode -static -static-libgcc -static-libstdc++ "-specs=${CMAKE_CURRENT_SOURCE_DIR}/src-cpp/resources/no_default_manifest.specs")
endif()

enable_testing()
add_executable(syntax-downloader-tests
    src-cpp/tests/engine_tests.cpp
)
target_link_libraries(syntax-downloader-tests PRIVATE syntax_core)
if(MINGW)
    target_link_options(syntax-downloader-tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME SyntaxDownloaderUnitTests COMMAND syntax-downloader-tests)
