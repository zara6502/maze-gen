cmake_minimum_required(VERSION 3.16)
project(maze_gen VERSION 0.2.0 LANGUAGES CXX)

option(MAZE_GEN_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

add_executable(maze-gen src/main.cpp)
target_compile_features(maze-gen PRIVATE cxx_std_17)

if(MSVC)
  target_compile_options(maze-gen PRIVATE /W4 /permissive-)
  if(MAZE_GEN_WARNINGS_AS_ERRORS)
    target_compile_options(maze-gen PRIVATE /WX)
  endif()
else()
  target_compile_options(maze-gen PRIVATE -Wall -Wextra -Wpedantic)
  if(MAZE_GEN_WARNINGS_AS_ERRORS)
    target_compile_options(maze-gen PRIVATE -Werror)
  endif()
endif()

include(CTest)
find_package(Python3 COMPONENTS Interpreter)
if(BUILD_TESTING AND Python3_Interpreter_FOUND)
  add_test(NAME maze-gen-smoke
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.py $<TARGET_FILE:maze-gen>)
endif()
