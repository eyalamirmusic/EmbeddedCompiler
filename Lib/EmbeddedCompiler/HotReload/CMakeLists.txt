add_library(embedded-compiler-hot-reload STATIC
        ReloadablePlugin.cpp
        SourceFolder.cpp
        SourceFolderRules.cpp)

target_include_directories(embedded-compiler-hot-reload PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-hot-reload
        PUBLIC eacp-core
        PRIVATE embedded-compiler-build)

set_default_target_setting(embedded-compiler-hot-reload)

# Needs HOST_EACP of embedded_compiler_add_hot_reload(), which is only on macOS so far.
if (APPLE)
    add_library(embedded-compiler-view-reload STATIC ReloadableView.cpp)

    target_link_libraries(embedded-compiler-view-reload PUBLIC
            embedded-compiler-hot-reload
            eacp-graphics)

    set_default_target_setting(embedded-compiler-view-reload)
endif ()
