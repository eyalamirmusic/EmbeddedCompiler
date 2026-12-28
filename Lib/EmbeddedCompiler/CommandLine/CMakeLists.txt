add_library(embedded-compiler-command-line STATIC CommandLine.cpp)

target_include_directories(embedded-compiler-command-line PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_compile_definitions(embedded-compiler-command-line PRIVATE
        EMBEDDED_COMPILER_VERSION="${EmbeddedCompiler_VERSION}")

set_default_target_setting(embedded-compiler-command-line)
