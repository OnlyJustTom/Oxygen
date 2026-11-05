cmake_minimum_required(VERSION 4.2)
project(oxygen)

set(CMAKE_CXX_STANDARD 20)


add_executable(oxy src/main.cpp
        src/Tokenize.hpp
        src/parser.hpp
        src/codeGen.hpp
        src/arenaAlloc.hpp
        cmake-build-debug-wsl/std.h
        src/typeCheck.hpp
        src/ident.hpp)