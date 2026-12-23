# Android CI trigger: keep this library in the native APK build.
cmake_minimum_required(VERSION 3.16)
project(nectar_modstudio CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(nectar_modstudio STATIC src/project.cpp)
target_include_directories(nectar_modstudio PUBLIC include)
target_include_directories(nectar_modstudio PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../games/pikmin1/third_party/nlohmann/include")
target_compile_options(nectar_modstudio PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wno-missing-field-initializers>)
