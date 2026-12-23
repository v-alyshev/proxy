cmake_minimum_required(VERSION 3.10)
project(proxy C)

set(CMAKE_C_STANDARD 11)

add_executable(proxy net.c
        http.c
        net.h
        http.h
        proxy.c)
