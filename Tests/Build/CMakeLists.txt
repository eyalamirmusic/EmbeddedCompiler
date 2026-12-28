nano_add_executable(BuildTests
        SOURCES
            BuilderTests.cpp
            LineBufferTests.cpp
        TARGETS embedded-compiler-build)

target_compile_definitions(BuildTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

add_dependencies(BuildTests EmbeddedCompiler EmbeddedCompiler-runtimes)
