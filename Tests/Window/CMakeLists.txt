nano_add_executable(WindowTests
        SOURCES
            BuildStateTests.cpp
            LogLimiterTests.cpp
            MainViewTests.cpp
            ShortcutsTests.cpp
        TARGETS embedded-compiler-window)

target_compile_definitions(WindowTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

add_dependencies(WindowTests EmbeddedCompiler EmbeddedCompiler-runtimes)
