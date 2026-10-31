cmake_minimum_required(VERSION 3.16)
project(crosspoint_reader_tests C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(crosspoint_test_common INTERFACE)
target_include_directories(crosspoint_test_common INTERFACE
  ${REPO_ROOT}
  ${REPO_ROOT}/lib
)
target_compile_options(crosspoint_test_common INTERFACE
  -Wall
  -Wextra
  -pedantic
)

enable_testing()
include(GoogleTest)

add_subdirectory(streaming_json_parser)
add_subdirectory(release_json_parser)
add_subdirectory(differential_rounding)
add_subdirectory(hyphenation_eval)
add_subdirectory(utf8_compose)
add_subdirectory(opds_filename)
add_subdirectory(html_to_plain_text)
add_subdirectory(library_text)
add_subdirectory(library_format)
add_subdirectory(library_index_file)
add_subdirectory(library_builder)
add_subdirectory(minibidi_arabic)
add_subdirectory(combining_marks)
add_subdirectory(credential_integrity)
add_subdirectory(xml_parser_utils)
add_subdirectory(token_boundary)
add_subdirectory(koreader_xpath_resolver)
add_subdirectory(progress_comparison)
add_subdirectory(font_cache_manager)
add_subdirectory(css_parser)
# --- golf (fork) ---
add_subdirectory(golf_rules)
add_subdirectory(golf_stats)
add_subdirectory(golf_career_stats)
add_subdirectory(golf_validate)
add_subdirectory(golf_paths)
add_subdirectory(golf_csv)
FetchContent_Declare(ArduinoJson GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git GIT_TAG v7.4.2 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(ArduinoJson)
add_subdirectory(golf_course_validate)
add_subdirectory(golf_course_order)
add_subdirectory(golf_round_players)
add_subdirectory(golf_glance_tees)
add_subdirectory(golf_history)
add_subdirectory(golf_confirm)
add_subdirectory(golf_round_file)
add_subdirectory(golf_round_json)
add_subdirectory(golf_trends)
add_subdirectory(golf_review_format)
add_subdirectory(golf_layout)
add_subdirectory(golf_player_select)
add_subdirectory(golf_penalty)
add_subdirectory(golf_index_migrate)
add_subdirectory(golf_tips)
add_subdirectory(golf_directory_scan)
add_subdirectory(golf_quotes)
add_subdirectory(golf_export)

add_subdirectory(golf_nine_picker)
add_subdirectory(golf_catalog_check)

add_subdirectory(golf_catalog)

add_subdirectory(golf_archive)
add_subdirectory(golf_edit)
add_subdirectory(golf_qr)
add_subdirectory(sleep_log)
add_subdirectory(chapter_html_slim_parser)
add_subdirectory(korean_line_breaking)
add_subdirectory(ligature_guard)
add_subdirectory(page_link)
add_subdirectory(content_opf_parser)
add_subdirectory(chapter_position)
add_subdirectory(home_button)

add_subdirectory(inflate_stream)
add_subdirectory(fs_helpers)

add_subdirectory(absolute_grayscale)

add_subdirectory(sd_card_font)
add_subdirectory(glyph_bitmap)

add_subdirectory(hal_clock)
