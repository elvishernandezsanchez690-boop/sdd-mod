cmake_minimum_required(VERSION 3.18)
project(mod)

set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
add_subdirectory(Dobby)

add_library(mod SHARED mod.cpp)
target_include_directories(mod PRIVATE Dobby/include)
target_link_libraries(mod dobby log)
