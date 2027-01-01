# Apart from the app, for the tests.
add_library(view-demo-content STATIC EditableViewDemo.cpp)

target_link_libraries(view-demo-content PUBLIC
        reload-demo
        embedded-compiler-view-reload)

set_default_target_setting(view-demo-content)

eacp_add_app(ViewDemo Main.cpp
        BUNDLE_ID com.eyalamir.embeddedcompiler.viewdemo
        DISPLAY_NAME "View Demo"
        DESCRIPTION "Shows a GPU view that EmbeddedCompiler compiles on each save.")

target_link_libraries(ViewDemo PRIVATE view-demo-content eacp-gpu)
set_target_properties(ViewDemo PROPERTIES MACOSX_BUNDLE TRUE)

embedded_compiler_add_hot_reload(ViewDemo ViewDemoPlugin HOST_EACP SOURCES Views.cpp)
target_link_libraries(ViewDemoPlugin INTERFACE eacp-gpu)

eacp_set_gui_subsystem(ViewDemo)
set_default_target_setting(ViewDemo)
