cmake_minimum_required(VERSION 3.21)
project(insert-rack LANGUAGES CXX)

# Standalone build: cmake -S . -B build -G "NMake Makefiles" [-DCUBAYS_ROOT=<path to Cubays>]
if(NOT CUBAYS_ROOT)
  set(CUBAYS_ROOT "${CMAKE_CURRENT_LIST_DIR}" CACHE PATH "Folder with cmake/CubaysMod.cmake and sdk/ (this repository)")
endif()
include("${CUBAYS_ROOT}/cmake/CubaysMod.cmake")

cubays_add_mod(insert-rack SOURCES src/insertrack.cpp LIBS user32)
