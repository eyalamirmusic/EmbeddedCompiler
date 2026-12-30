nano_add_executable(WindowTests
        SOURCES
            BuildStateTests.cpp
            LogLimiterTests.cpp
            MainViewTests.cpp
            ShortcutsTests.cpp
        TARGETS
            embedded-compiler-window
            endless-source)

target_compile_definitions(WindowTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

if (APPLE)
    target_sources(WindowTests PRIVATE MenuKeys-macOS.mm)
    target_link_libraries(WindowTests PRIVATE "-framework AppKit")
endif ()

add_dependencies(WindowTests ${app_targets})
