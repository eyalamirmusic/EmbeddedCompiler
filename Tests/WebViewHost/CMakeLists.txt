get_target_property(site WebCompiler BINARY_DIR)

# Fails when the compiler, the headers and the page do not fit together.
add_test(NAME WebViewCompile
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/CompileTests.cjs"
        "${site}"
        "${EmbeddedCompiler_SOURCE_DIR}/Apps/ViewDemo/Views.cpp")
set_tests_properties(WebViewCompile PROPERTIES TIMEOUT 300)

# Tests/WebCompiler looks for the browser.
if (EMBEDDED_COMPILER_CHROME)
    add_test(NAME WebViewHost
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/HostTests.cjs"
            "${EMBEDDED_COMPILER_CHROME}"
            "${CMAKE_BINARY_DIR}/WebSite"
            "${site}"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/ViewDemo/Views.cpp")
    set_tests_properties(WebViewHost PROPERTIES TIMEOUT 600)

    add_test(NAME WebLiveView
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/LiveViewTests.cjs"
            "${EMBEDDED_COMPILER_CHROME}"
            "${CMAKE_BINARY_DIR}/WebSite"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/ViewDemo/Views.cpp"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/DirectoryDemo/Sample")
    set_tests_properties(WebLiveView PROPERTIES TIMEOUT 600)
endif ()
