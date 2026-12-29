cmake_minimum_required(VERSION 3.20)
project(AsoduPort CXX)

find_package(SQLite3 REQUIRED)

# Build only the tvision library, without its examples and tests.
set(TV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TV_BUILD_TESTS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(tvision
  GIT_REPOSITORY https://github.com/magiblot/tvision.git
  GIT_TAG a098e9a7b97254bb9f7a36f7b2b4e697561ba27a
)
FetchContent_MakeAvailable(tvision)

add_executable(asodu
  src/main.cpp
  src/layout.cpp
  src/database.cpp
  src/runtime_repository.cpp
  src/legacy_repository.cpp
  src/mimic_model.cpp
  src/emulator.cpp
  src/demo_runtime.cpp
  src/processing.cpp
  src/processing_repository.cpp
  src/shift_repository.cpp
  src/processing_view.cpp
  src/graph.cpp
  src/slide.cpp
  src/mimic.cpp
)
target_compile_definitions(asodu PRIVATE
  ASODU_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/slides"
)
target_compile_features(asodu PRIVATE cxx_std_20)
target_link_libraries(asodu PRIVATE tvision::tvision SQLite3::SQLite3)

# Color GUI mimic viewer (SDL2), reusing the vector-slide loader and emulator.
find_program(SDL2_CONFIG_EXECUTABLE sdl2-config REQUIRED)
execute_process(COMMAND "${SDL2_CONFIG_EXECUTABLE}" --cflags
                OUTPUT_VARIABLE SDL2_CFLAGS OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND "${SDL2_CONFIG_EXECUTABLE}" --libs
                OUTPUT_VARIABLE SDL2_LIBS OUTPUT_STRIP_TRAILING_WHITESPACE)
separate_arguments(SDL2_CFLAGS)
separate_arguments(SDL2_LIBS)
add_executable(asodu-mimic
  src/gui/mimic_gui.cpp
  src/gui/mimic_renderer.cpp
  src/database.cpp
  src/runtime_repository.cpp
  src/legacy_repository.cpp
  src/mimic_model.cpp
  src/slide.cpp
  src/emulator.cpp
  src/demo_runtime.cpp
  src/processing.cpp
  src/processing_repository.cpp
  src/shift_repository.cpp
)
target_compile_features(asodu-mimic PRIVATE cxx_std_20)
target_compile_definitions(asodu-mimic PRIVATE
  ASODU_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/slides"
)
target_compile_options(asodu-mimic PRIVATE ${SDL2_CFLAGS})
target_link_libraries(asodu-mimic PRIVATE ${SDL2_LIBS} SQLite3::SQLite3)

include(CTest)
if(BUILD_TESTING)
  add_executable(asodu-core-tests
    tests/core_tests.cpp
    src/database.cpp
    src/runtime_repository.cpp
    src/legacy_repository.cpp
    src/mimic_model.cpp
    src/slide.cpp
    src/emulator.cpp
    src/demo_runtime.cpp
    src/gui_backend.cpp
    src/ffi/demo_ffi.cpp
    src/processing.cpp
    src/processing_repository.cpp
    src/shift_repository.cpp
    src/layout.cpp
  )
  target_compile_features(asodu-core-tests PRIVATE cxx_std_20)
  target_include_directories(asodu-core-tests PRIVATE src)
  target_compile_definitions(asodu-core-tests PRIVATE
    ASODU_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/slides"
    ASODU_DB_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/asodu.db"
  )
  target_link_libraries(asodu-core-tests PRIVATE SQLite3::SQLite3)
  add_test(NAME asodu-core-tests COMMAND asodu-core-tests)
endif()

# Rust tool (Cargo): SLD -> color SVG + asodu-vector-1 JSON. It is part of
# the common build; the C++ targets remain independent of the converter.
add_custom_target(sld-svg ALL
  COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_svg.sh
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  COMMENT "Rust sld2svg: render original slides to old-paper SVG and runtime JSON"
)
