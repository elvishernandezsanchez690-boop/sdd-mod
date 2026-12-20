cmake_minimum_required(VERSION 3.18)
project(mod)

add_library(mod SHARED mod.cpp And64InlineHook/And64InlineHook.cpp)
target_include_directories(mod PRIVATE And64InlineHook)
target_link_libraries(mod log)
