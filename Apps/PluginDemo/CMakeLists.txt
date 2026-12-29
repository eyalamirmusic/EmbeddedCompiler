# Apart from the app, for the tests.
add_library(plugin-demo-content STATIC
        DemoContent.cpp
        EditableDemo.cpp
        SourceEditor.cpp)

target_include_directories(plugin-demo-content PUBLIC "${EmbeddedCompiler_SOURCE_DIR}/Apps")
target_link_libraries(plugin-demo-content PUBLIC
        embedded-compiler-hot-reload
        embedded-compiler-window
        eacp-ui)

set_default_target_setting(plugin-demo-content)

eacp_add_app(PluginDemo Main.cpp
        BUNDLE_ID com.eyalamir.embeddedcompiler.plugindemo
        DISPLAY_NAME "Plugin Demo"
        DESCRIPTION "Shows a text from a plugin that EmbeddedCompiler compiles on each save.")

target_link_libraries(PluginDemo PRIVATE plugin-demo-content)
set_target_properties(PluginDemo PROPERTIES MACOSX_BUNDLE TRUE)

embedded_compiler_add_hot_reload(PluginDemo PluginDemoPlugin EACP SOURCES Plugin.cpp)

eacp_set_gui_subsystem(PluginDemo)
set_default_target_setting(PluginDemo)
