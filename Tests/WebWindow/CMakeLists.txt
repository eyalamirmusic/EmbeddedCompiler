# Tests/WebCompiler looks for the browser.
if (EMBEDDED_COMPILER_CHROME)
    add_test(NAME WebWindow
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/WindowTests.cjs"
            "${EMBEDDED_COMPILER_CHROME}"
            "${CMAKE_BINARY_DIR}/WebSite")
    set_tests_properties(WebWindow PROPERTIES TIMEOUT 600)
endif ()
