# Apart from the app, for the tests.
add_library(directory-demo-content STATIC
        EditableFolder.cpp
        FolderPanel.cpp
        StarterFolder.cpp)

target_link_libraries(directory-demo-content PUBLIC view-demo-content)

include("${CMAKE_CURRENT_SOURCE_DIR}/StarterFiles.cmake")

res_embed_add(directory-demo-content
        FILES          ${directory_demo_starter_files}
        BASE_DIRECTORY "${directory_demo_starter_folder}"
        NAMESPACE      DirectoryDemoStarter
        CATEGORY       DirectoryDemoStarter)

set_default_target_setting(directory-demo-content)

eacp_add_app(DirectoryDemo Main.cpp
        BUNDLE_ID com.eyalamir.embeddedcompiler.directorydemo
        DISPLAY_NAME "Directory Demo"
        DESCRIPTION "Shows a GPU view that EmbeddedCompiler compiles from a folder.")

target_link_libraries(DirectoryDemo PRIVATE directory-demo-content eacp-gpu)
set_target_properties(DirectoryDemo PROPERTIES MACOSX_BUNDLE TRUE)

# The app names the sources.
embedded_compiler_add_hot_reload(DirectoryDemo DirectoryDemoPlugin HOST_EACP)
target_link_libraries(DirectoryDemoPlugin INTERFACE eacp-gpu)

eacp_set_gui_subsystem(DirectoryDemo)
set_default_target_setting(DirectoryDemo)
