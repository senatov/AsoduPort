cmake_minimum_required(VERSION 3.20)
project(AsoduPort CXX)

# tvision: собираем только библиотеку, без примеров и тестов
set(TV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TV_BUILD_TESTS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(tvision
  GIT_REPOSITORY https://github.com/magiblot/tvision.git
  GIT_TAG a098e9a7b97254bb9f7a36f7b2b4e697561ba27a
)
FetchContent_MakeAvailable(tvision)

add_executable(asodu src/main.cpp src/emulator.cpp src/graph.cpp src/sld.cpp src/mimic.cpp)
target_compile_definitions(asodu PRIVATE ASODU_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/legacy/data")
target_compile_features(asodu PRIVATE cxx_std_20)
target_link_libraries(asodu PRIVATE tvision::tvision)
