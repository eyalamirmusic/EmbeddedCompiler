# Tests/WebCompiler looks for the browser.
if (EMBEDDED_COMPILER_CHROME)
    add_test(NAME WebViewDemo
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/DemoTests.cjs"
            "${EMBEDDED_COMPILER_CHROME}"
            "${CMAKE_BINARY_DIR}/WebSite"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/ViewDemo/Views.cpp")
    set_tests_properties(WebViewDemo PROPERTIES TIMEOUT 600)
endif ()
