# PocketBook build. Toolchain: SDK-B288/share/cmake/arm_conf.cmake after SDK-B288/bin/update_path.sh.
# For the readers with RK3566: cmake/rk3566.cmake and -DPB_SDK=<SDK-B288>.
set(BP_PLATFORM allwinner CACHE STRING "Platform of the reader: allwinner or rk3566")
if(BP_PLATFORM STREQUAL "rk3566")
    include(cmake/rk3566_stubs.cmake)
    set(PB_INCLUDE ${STUBS}/include)
    # only these headers; the rest of the sysroot belongs to another libc
    set(SYSROOT ${PB_SDK}/usr/arm-obreey-linux-gnueabi/sysroot/usr)
    file(COPY ${SYSROOT}/local/include/inkview.h ${SYSROOT}/local/include/hwconfig.h ${SYSROOT}/include/curl
        ${SYSROOT}/include/zlib.h ${SYSROOT}/include/zconf.h DESTINATION ${PB_INCLUDE})
else()
    set(PB_INCLUDE ${CMAKE_FIND_ROOT_PATH}/usr/local/include ${CMAKE_FIND_ROOT_PATH}/usr/include)
endif()
add_executable(brogue src/device.c src/net.c)
set_target_properties(brogue PROPERTIES OUTPUT_NAME brogue-${BP_PLATFORM})
target_include_directories(brogue PRIVATE src ${PB_INCLUDE} ${FREETYPE_INCLUDE_DIRS})
target_compile_definitions(brogue PRIVATE BP_VERSION="${BP_VERSION}" BP_PLATFORM="${BP_PLATFORM}")
target_link_directories(brogue PRIVATE ${PB_LINK_DIRECTORIES})
target_link_libraries(brogue PRIVATE game update inkview curl pthread dl)
