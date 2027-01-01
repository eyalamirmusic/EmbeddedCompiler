# Apps/ViewDemo on a page of its own, WebViewDemo.html: an editor with the source of a View
# beside the View, which LiveView.js of Apps/WebViewHost compiles and shows. It is built
# into the folder that has these files, and uses the page of Apps/WebWindow with a title,
# links and a script of its own.
get_target_property(site WebCompiler BINARY_DIR)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${site}")

# What this page and that of Apps/WebDirectoryDemo share, with ViewPane.js.
add_library(web-live-pane STATIC LivePane.cpp ViewPane.cpp)
target_include_directories(web-live-pane PUBLIC "${EmbeddedCompiler_SOURCE_DIR}/Apps")
target_link_libraries(web-live-pane PUBLIC embedded-compiler-window)
set_default_target_setting(web-live-pane)

set(EACP_WEB_PAGE_TEMPLATE "${EmbeddedCompiler_SOURCE_DIR}/Apps/WebWindow/Page.html")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EACP_WEB_PAGE_TEMPLATE}")

set(PAGE_TITLE "EmbeddedCompiler: live view")
set(PAGE_LINKS
        "<a href=\"WebWindow.html\">Compiler</a>\n  <a href=\"WebDirectoryDemo.html\">Live project</a>")
set(PAGE_SCRIPTS
        "<script src=\"SaveShortcut.js\"></script>\n<script src=\"ViewPane.js\"></script>")

eacp_add_app(WebViewDemo Main.cpp LiveViewDemo.cpp
        DISPLAY_NAME "${PAGE_TITLE}"
        DESCRIPTION "An eacp View beside its source, compiled in the browser on each save.")

target_link_libraries(WebViewDemo PRIVATE web-live-pane)
res_embed_add(WebViewDemo
        FILES "${EmbeddedCompiler_SOURCE_DIR}/Apps/ViewDemo/Views.cpp"
        CATEGORY "ViewDemo")

set_default_target_setting(WebViewDemo)

set(script "${site}/ViewPane.js")

add_custom_command(
        OUTPUT "${script}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/ViewPane.js" "${script}"
        DEPENDS ViewPane.js
        VERBATIM)

add_custom_target(WebViewDemoPage ALL DEPENDS "${script}")
add_dependencies(WebViewDemo WebViewDemoPage WebViewHost)
set_target_properties(WebViewDemo PROPERTIES SITE_FILES "${script}")
