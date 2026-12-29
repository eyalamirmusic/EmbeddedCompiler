add_library(embedded-compiler-window STATIC
        BuildState.cpp
        CodePane.cpp
        EditorMenuBar.cpp
        LogLimiter.cpp
        MainView.cpp
        MainWindow.cpp
        Shortcuts.cpp
        Toolbar.cpp)

target_include_directories(embedded-compiler-window PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-window
        PUBLIC
            embedded-compiler-build
            eacp-ui
            ECode::Editor
        PRIVATE
            ECode::Syntax)

set_default_target_setting(embedded-compiler-window)
