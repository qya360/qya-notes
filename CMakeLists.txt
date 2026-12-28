cmake_minimum_required(VERSION 3.24)
project(qya_notes LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus /external:anglebrackets /external:W0)
    add_compile_definitions(UNICODE _UNICODE NOMINMAX WINVER=0x0A00 _WIN32_WINNT=0x0A00)
endif()

if(NOT TARGET qya_ui_ext)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../qya-viewer" "${CMAKE_BINARY_DIR}/_deps/qya-viewer" EXCLUDE_FROM_ALL)
endif()
if(NOT TARGET qya_core_base)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../qya-core" "${CMAKE_BINARY_DIR}/_deps/qya-core" EXCLUDE_FROM_ALL)
endif()
if(NOT TARGET qya_platform_config)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../qya-platform" "${CMAKE_BINARY_DIR}/_deps/qya-platform" EXCLUDE_FROM_ALL)
endif()

set(QYA_NOTES_LIBS
    qya_ui_base qya_ui_theme qya_ui_render qya_ui_layout qya_ui_window qya_ui_controls qya_ui_ext
    qya_core_base qya_core_notes qya_core_settings
    qya_platform_config qya_platform_fs
)
set(QYA_NOTES_WIN_LIBS user32 gdi32 gdiplus imm32 shlwapi dwmapi comdlg32)

function(qya_notes_dll target output_name)
    add_library(${target} SHARED ${ARGN})
    set_target_properties(${target} PROPERTIES OUTPUT_NAME "${output_name}")
    target_include_directories(${target} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

qya_notes_dll(qya_notes_page "QYaNotes.Page"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/pages/common/feature_page.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/pages/items_page.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/pages/note_card_page.cpp"
)
target_link_libraries(qya_notes_page PUBLIC ${QYA_NOTES_LIBS})

qya_notes_dll(qya_notes_shell "QYaNotes.Shell"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/notes_host.cpp"
)
target_link_libraries(qya_notes_shell PUBLIC qya_notes_page ${QYA_NOTES_LIBS} PRIVATE ${QYA_NOTES_WIN_LIBS})

set(QYA_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/qya-notes-plate.ico")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc.in" "${CMAKE_BINARY_DIR}/resources/app.rc" @ONLY)
set(QYA_APP_RC "${CMAKE_BINARY_DIR}/resources/app.rc")
add_executable(qya_notes WIN32 "${CMAKE_CURRENT_SOURCE_DIR}/app/main.cpp" "${QYA_APP_RC}")
set_target_properties(qya_notes PROPERTIES OUTPUT_NAME "QYaNotes")
target_link_libraries(qya_notes PRIVATE qya_notes_shell ${QYA_NOTES_LIBS} ${QYA_NOTES_WIN_LIBS})