# CMake runs Emscripten's targets with node.
add_test(NAME WebCompiler
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/WebCompilerTests.cjs"
        $<TARGET_FILE:WebCompiler>
        $<TARGET_PROPERTY:WebCompiler,SYSROOT_PACKAGE>)

add_test(NAME Wasi
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/WasiTests.mjs"
        $<TARGET_FILE:WebCompiler>
        $<TARGET_PROPERTY:WebCompiler,SYSROOT_PACKAGE>)

# The page is tested only where there is a browser.
find_program(EMBEDDED_COMPILER_CHROME
        NAMES google-chrome chromium chromium-browser
        DOC "Chrome or Chromium, to test the web page with")

if (EMBEDDED_COMPILER_CHROME)
    add_test(NAME WebCompilerPage
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/PageTests.cjs"
            "${EMBEDDED_COMPILER_CHROME}"
            $<TARGET_FILE_DIR:WebCompiler>)
    set_tests_properties(WebCompilerPage PROPERTIES TIMEOUT 300)
endif ()
