cmake_minimum_required(VERSION 3.21)

project(cardiac_sim_3d
  VERSION 0.1.0
  DESCRIPTION "Simulador cardíaco 3D interativo (educacional) em C++20"
  LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

option(CARDIAC_BUILD_APP "Compila o aplicativo gráfico (SDL2 + OpenGL + ImGui)" ON)
option(CARDIAC_BUILD_TESTS "Compila os testes unitários (Catch2)" ON)
option(CARDIAC_WARNINGS_AS_ERRORS "Trata avisos do compilador como erros" OFF)
option(CARDIAC_ENABLE_CLANG_TIDY "Executa o clang-tidy durante a compilação" OFF)

include(cmake/CompilerOptions.cmake)
include(cmake/EmbedFile.cmake)
include(cmake/Dependencies.cmake)

add_subdirectory(src)

if(CARDIAC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
