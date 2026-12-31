# The window of Apps/EmbeddedCompiler on a page of its own, WebWindow.html. The compiler is
# not part of it: that is WebCompiler's module, whose folder the page is put in, as it loads
# the compiler from beside it.
get_target_property(site WebCompiler BINARY_DIR)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${site}")

# eacp makes the page from this template when this folder has been configured. It has no
# documented option for that: if the variable's name changes, the page is eacp's own
# again, and the test of the page's title fails.
set(EACP_WEB_PAGE_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/Page.html")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EACP_WEB_PAGE_TEMPLATE}")

eacp_add_app(WebWindow Main.cpp
        DISPLAY_NAME "EmbeddedCompiler"
        DESCRIPTION "A C++ editor and compiler.")

target_link_libraries(WebWindow PRIVATE embedded-compiler-window)
add_dependencies(WebWindow WebCompilerPage)

set_default_target_setting(WebWindow)

set(license_page "${site}/Licenses.html")

add_custom_command(
        OUTPUT "${license_page}"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/WriteLicensePage.cjs" "${license_page}" "${site}/licenses"
        DEPENDS WriteLicensePage.cjs WebCompiler-licenses "${site}/WebCompiler-licenses.stamp"
        VERBATIM)

# The window as a folder for any web server, which is what CI publishes. All that the page
# loads is listed here, and its test, which uses this folder, fails without one of them.
set(published "${CMAKE_BINARY_DIR}/WebSite")
set(published_files
        "${site}/eacp-app.js"
        "$<TARGET_FILE:WebWindow>"
        "${site}/Downloads.js"
        "${site}/RunCompiler.js"
        "${site}/WebCompiler.json"
        "$<TARGET_FILE:WebCompiler>"
        "${site}/WebCompiler.wasm"
        "$<TARGET_PROPERTY:WebCompiler,SYSROOT_PACKAGE>"
        "${license_page}")

add_custom_command(
        OUTPUT "${published}/index.html"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/AssembleSite.cjs"
        "${published}" "${site}/WebWindow.html" ${published_files}
        DEPENDS AssembleSite.cjs WebWindow WebCompilerPage
        "${site}/WebWindow.html" "${site}/eacp-app.js" "${site}/Downloads.js"
        "${site}/RunCompiler.js" "${site}/WebCompiler.json" "${license_page}"
        COMMENT "Assembling the web site"
        VERBATIM)

add_custom_target(WebSite ALL DEPENDS "${published}/index.html")
