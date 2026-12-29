add_library(embedded-compiler-hot-reload STATIC ReloadablePlugin.cpp)

target_include_directories(embedded-compiler-hot-reload PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-hot-reload
        PUBLIC eacp-core
        PRIVATE embedded-compiler-build)

set_default_target_setting(embedded-compiler-hot-reload)
