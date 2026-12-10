cmake_minimum_required(VERSION 3.24)

project(StreamDownloader
    VERSION 2.0.0
    DESCRIPTION "Download manager for authorized content"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${_cfg} "${CMAKE_BINARY_DIR}/bin/${_cfg}")
endforeach()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network Test)
qt_standard_project_setup(REQUIRES 6.5)

get_filename_component(YTD_QT_PREFIX_DIR "${Qt6_DIR}/../../.." ABSOLUTE)
set(YTD_QT_BIN_DIR "${YTD_QT_PREFIX_DIR}/bin")

# ---------------------------------------------------------------------------
# Core library: model, engines, persistence (no GUI dependency except QtCore)
# ---------------------------------------------------------------------------
set(YTD_CORE_SOURCES
    src/core/Types.cpp
    src/core/Formatting.cpp
    src/core/UrlValidator.cpp
    src/core/ErrorUtils.cpp
    src/core/Settings.cpp
    src/core/HistoryStore.cpp
    src/core/DownloadTask.cpp
    src/core/ToolResolver.cpp
    src/core/Logging.cpp
    src/core/MetadataFetcher.cpp
    src/core/DownloadEngine.cpp
    src/core/YtDlpEngine.cpp
    src/core/HttpDownloadEngine.cpp
    src/core/DownloadManager.cpp
)

set(YTD_CORE_HEADERS
    include/ytdownloader/core/Types.h
    include/ytdownloader/core/Formatting.h
    include/ytdownloader/core/UrlValidator.h
    include/ytdownloader/core/ErrorUtils.h
    include/ytdownloader/core/Settings.h
    include/ytdownloader/core/HistoryStore.h
    include/ytdownloader/core/DownloadTask.h
    include/ytdownloader/core/ToolResolver.h
    include/ytdownloader/core/Logging.h
    include/ytdownloader/core/MetadataFetcher.h
    include/ytdownloader/core/DownloadEngine.h
    include/ytdownloader/core/YtDlpEngine.h
    include/ytdownloader/core/HttpDownloadEngine.h
    include/ytdownloader/core/DownloadManager.h
)

add_library(ytd_core STATIC ${YTD_CORE_SOURCES} ${YTD_CORE_HEADERS})
target_include_directories(ytd_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(ytd_core PUBLIC Qt6::Core Qt6::Network)
target_compile_definitions(ytd_core PUBLIC
    YTD_VERSION="${PROJECT_VERSION}"
    YTD_APP_NAME="Stream Downloader"
)

# ---------------------------------------------------------------------------
# User interface library
# ---------------------------------------------------------------------------
set(YTD_UI_SOURCES
    src/ui/IconFactory.cpp
    src/ui/DownloadTableModel.cpp
    src/ui/ProgressDelegate.cpp
    src/ui/AddTaskDialog.cpp
    src/ui/SettingsDialog.cpp
    src/ui/HistoryDialog.cpp
    src/ui/HelpDialog.cpp
    src/ui/Theme.cpp
    src/ui/MainWindow.cpp
)

set(YTD_UI_HEADERS
    include/ytdownloader/ui/IconFactory.h
    include/ytdownloader/ui/DownloadTableModel.h
    include/ytdownloader/ui/ProgressDelegate.h
    include/ytdownloader/ui/AddTaskDialog.h
    include/ytdownloader/ui/SettingsDialog.h
    include/ytdownloader/ui/HistoryDialog.h
    include/ytdownloader/ui/HelpDialog.h
    include/ytdownloader/ui/Theme.h
    include/ytdownloader/ui/MainWindow.h
)

add_library(ytd_ui STATIC ${YTD_UI_SOURCES} ${YTD_UI_HEADERS})
target_link_libraries(ytd_ui PUBLIC ytd_core Qt6::Widgets)
target_include_directories(ytd_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
add_executable(StreamDownloader WIN32
    src/main.cpp
    resources/resources.qrc
)
target_link_libraries(StreamDownloader PRIVATE ytd_ui)

if(WIN32)
    target_sources(StreamDownloader PRIVATE resources/app.rc)
    target_link_options(StreamDownloader PRIVATE
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/resources/app.manifest"
    )
endif()

set_target_properties(StreamDownloader PROPERTIES
    OUTPUT_NAME "StreamDownloader"
    WIN32_EXECUTABLE TRUE
)

# Copy the runtime helper binaries next to the executable when available.
if(WIN32)
    add_custom_command(TARGET StreamDownloader POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -DTOOLS_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tools
            -DTOOLS_DESTINATION=$<TARGET_FILE_DIR:StreamDownloader>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyRuntimeTools.cmake
        COMMENT "Copying runtime components (yt-dlp, ffmpeg)"
        VERBATIM
    )
endif()

if(MSVC)
    target_compile_options(ytd_core PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /MP)
    target_compile_options(ytd_ui PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /MP)
    target_compile_options(StreamDownloader PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /MP)
    target_compile_definitions(ytd_core PUBLIC _CRT_SECURE_NO_WARNINGS)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# ---------------------------------------------------------------------------
# Installation (used by scripts/deploy.ps1 and the installer)
# ---------------------------------------------------------------------------
install(TARGETS StreamDownloader RUNTIME DESTINATION .)
install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    DESTINATION .
    OPTIONAL
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/docs" DESTINATION . OPTIONAL)
install(PROGRAMS
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/yt-dlp.exe"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/ffmpeg.exe"
    DESTINATION .
    OPTIONAL
)
