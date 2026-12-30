nano_add_executable(BuildTests
        SOURCES
            BuilderTests.cpp
            LineBufferTests.cpp
        TARGETS
            embedded-compiler-build
            endless-source)

target_compile_definitions(BuildTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

add_dependencies(BuildTests ${app_targets})
