set(CMAKE_HOST_SYSTEM "Darwin-25.6.0")
set(CMAKE_HOST_SYSTEM_NAME "Darwin")
set(CMAKE_HOST_SYSTEM_VERSION "25.6.0")
set(CMAKE_HOST_SYSTEM_PROCESSOR "arm64")

set(_CMAKE_INPUT_TOOLCHAIN_FILE [==[cmake/mingw-win64.toolchain.cmake]==])
set(_CMAKE_SYSTEM_TOOLCHAIN_FILE "/Users/tom/Documents/GitHub/Arctic-L4D/cmake/mingw-win64.toolchain.cmake")
include("${_CMAKE_SYSTEM_TOOLCHAIN_FILE}")

set(CMAKE_SYSTEM "Windows")
set(CMAKE_SYSTEM_NAME "Windows")
set(CMAKE_SYSTEM_VERSION "")
set(CMAKE_SYSTEM_PROCESSOR "x86_64")

set(CMAKE_CROSSCOMPILING "TRUE")

set(CMAKE_SYSTEM_LOADED 1)
