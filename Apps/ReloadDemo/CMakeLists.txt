# What the windows of PluginDemo and ViewDemo share.
add_library(reload-demo STATIC
        EditableSource.cpp
        ReloadPanel.cpp
        SourceEditor.cpp)

target_include_directories(reload-demo PUBLIC "${EmbeddedCompiler_SOURCE_DIR}/Apps")
target_link_libraries(reload-demo PUBLIC
        embedded-compiler-hot-reload
        embedded-compiler-window
        eacp-ui)

set_default_target_setting(reload-demo)
