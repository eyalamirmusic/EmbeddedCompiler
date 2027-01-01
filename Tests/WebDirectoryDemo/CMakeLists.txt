# Tests/WebCompiler looks for the browser.
if (EMBEDDED_COMPILER_CHROME)
    foreach (name IN ITEMS Project Folder Copy)
        add_test(NAME WebDirectoryDemo${name}
                COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
                "${CMAKE_CURRENT_SOURCE_DIR}/${name}Tests.cjs"
                "${EMBEDDED_COMPILER_CHROME}"
                "${CMAKE_BINARY_DIR}/WebSite"
                "${EmbeddedCompiler_SOURCE_DIR}/Apps/DirectoryDemo/Sample")
        set_tests_properties(WebDirectoryDemo${name} PROPERTIES TIMEOUT 600)
    endforeach ()
endif ()
