# Toolchain for the readers with RK3566 (InkPad One, Verta, PocketBook Q), whose libraries are hard-float.
# PocketBook publishes no SDK for them. The headers come from SDK-B288 (-DPB_SDK=...): the game calls no function of
# InkView with a float or double, so the calls look the same. See rk3566_stubs.cmake for the libraries.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER ${CMAKE_CURRENT_LIST_DIR}/../tools/zig-cc.sh)
set(CMAKE_AR ${CMAKE_CURRENT_LIST_DIR}/../tools/zig-ar.sh CACHE FILEPATH "")
set(CMAKE_RANLIB true CACHE FILEPATH "")
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PB_SDK)
# plain char is signed on a PC and in the other build; the engine and its saved games count on it
# 64-bit files: the storage may have such numbers of files, and a 32-bit readdir or stat then fails
set(CMAKE_C_FLAGS_INIT "-fsigned-char -D_FILE_OFFSET_BITS=64")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-s")
set(CMAKE_SKIP_RPATH ON)
set(BP_PLATFORM rk3566 CACHE STRING "Platform of the reader")
