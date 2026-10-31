cmake_minimum_required(VERSION 4.3)
project(rtsync C)

set(CMAKE_C_STANDARD 11)

add_library(rtsync STATIC library.c)
