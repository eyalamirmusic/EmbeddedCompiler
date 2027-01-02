# Apps/DirectoryDemo on a page of its own, WebDirectoryDemo.html: a list of a project's
# files, an editor for one of them, and the View that they make together. Built as
# Apps/WebViewDemo is, and has the same scripts, and two for folders of the computer.
get_target_property(site WebCompiler BINARY_DIR)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${site}")

set(EACP_WEB_PAGE_TEMPLATE "${EmbeddedCompiler_SOURCE_DIR}/Apps/WebWindow/Page.html")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EACP_WEB_PAGE_TEMPLATE}")

set(PAGE_TITLE "EmbeddedCompiler: live project")
set(PAGE_LINKS
        "<a href=\"WebWindow.html\">Compiler</a>\n  <a href=\"WebViewDemo.html\">Live view</a>")
set(PAGE_SCRIPTS
        "<script src=\"SaveShortcut.js\"></script>\n<script src=\"ViewPane.js\"></script>")
string(APPEND PAGE_SCRIPTS
        "\n<script src=\"Zip.js\"></script>\n<script src=\"FolderAccess.js\"></script>")

eacp_add_app(WebDirectoryDemo
        Main.cpp
        BrowserStore.cpp
        EditableProject.cpp
        FolderAccess.cpp
        FolderStore.cpp
        Project.cpp
        ProjectPanel.cpp
        "${EmbeddedCompiler_SOURCE_DIR}/Apps/DirectoryDemo/FolderPanel.cpp"
        "${EmbeddedCompiler_SOURCE_DIR}/Lib/EmbeddedCompiler/HotReload/SourceFolderRules.cpp"
        DISPLAY_NAME "${PAGE_TITLE}"
        DESCRIPTION "An eacp View and the files of its project, compiled in the browser.")

target_link_libraries(WebDirectoryDemo PRIVATE web-live-pane)

include("${EmbeddedCompiler_SOURCE_DIR}/Apps/DirectoryDemo/StarterFiles.cmake")

res_embed_add(WebDirectoryDemo
        FILES          ${directory_demo_starter_files}
        BASE_DIRECTORY "${directory_demo_starter_folder}"
        NAMESPACE      DirectoryDemoStarter
        CATEGORY       DirectoryDemoStarter)

set_default_target_setting(WebDirectoryDemo)

set(scripts "")

foreach (name IN ITEMS FolderAccess.js Zip.js)
    add_custom_command(
            OUTPUT "${site}/${name}"
            COMMAND "${CMAKE_COMMAND}" -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/${name}" "${site}/${name}"
            DEPENDS "${name}"
            VERBATIM)
    list(APPEND scripts "${site}/${name}")
endforeach ()

add_custom_target(WebDirectoryDemoPage ALL DEPENDS ${scripts})
add_dependencies(WebDirectoryDemo WebDirectoryDemoPage WebViewDemoPage WebViewHost)
set_target_properties(WebDirectoryDemo PROPERTIES SITE_FILES "${scripts}")
