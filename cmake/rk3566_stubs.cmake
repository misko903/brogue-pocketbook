# Empty libinkview.so and libcurl.so.4 to link against; on the reader its own ones are loaded. A function missing here
# fails the linking.
set(STUBS ${CMAKE_BINARY_DIR}/stubs)
set(INKVIEW_CALLS ClearScreen CloseApp Dialog FullUpdate GetDeviceModel GetSleepmode GetSoftwareVersion HideHourglass
    InkViewMain Message
    NetConnect OpenKeyboard PartialUpdate QueryNetwork ScreenHeight ScreenWidth SetHardTimer SetPanelType ShowHourglass
    Stretch currentLang iv_sleepmode)
set(CURL_CALLS curl_easy_cleanup curl_easy_getinfo curl_easy_init curl_easy_perform curl_easy_setopt curl_easy_strerror
    curl_global_init)
function(add_stub name calls)
    set(code "")
    foreach(call ${calls})
        string(APPEND code "void ${call}(void) {}\n")
    endforeach()
    file(WRITE ${STUBS}/${name}.c "${code}")
    add_library(${name} SHARED ${STUBS}/${name}.c)
    set_target_properties(${name} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${STUBS})
    target_compile_options(${name} PRIVATE -fno-builtin)
endfunction()
add_stub(inkview "${INKVIEW_CALLS}")
add_stub(curl "${CURL_CALLS}")
set_target_properties(curl PROPERTIES SOVERSION 4)
