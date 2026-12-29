set(sources LineBufferTests.cpp)

# Uses POSIX file functions.
if (NOT WIN32)
    list(APPEND sources BuilderTests.cpp)
endif ()

nano_add_executable(BuildTests
        SOURCES ${sources}
        TARGETS embedded-compiler-build)

target_compile_definitions(BuildTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

add_dependencies(BuildTests ${app_targets})
