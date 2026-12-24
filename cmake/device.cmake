# PocketBook build (toolchain: SDK-B288/share/cmake/arm_conf.cmake after SDK-B288/bin/update_path.sh).
add_executable(brogue src/device.c src/net.c)
target_include_directories(brogue PRIVATE src ${CMAKE_FIND_ROOT_PATH}/usr/local/include
    ${CMAKE_FIND_ROOT_PATH}/usr/include ${FREETYPE_INCLUDE_DIRS})
target_compile_definitions(brogue PRIVATE BP_VERSION="${BP_VERSION}")
target_link_directories(brogue PRIVATE ${PB_LINK_DIRECTORIES})
target_link_libraries(brogue PRIVATE game update inkview curl pthread)
