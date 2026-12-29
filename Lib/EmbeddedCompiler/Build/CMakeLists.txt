add_library(embedded-compiler-build STATIC
        Builder.cpp
        LineBuffer.cpp
        PrivateFolder.cpp)

target_include_directories(embedded-compiler-build PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-build PUBLIC eacp-core)

set_default_target_setting(embedded-compiler-build)
