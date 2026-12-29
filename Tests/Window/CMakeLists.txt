set(sources
        BuildStateTests.cpp
        LogLimiterTests.cpp
        ShortcutsTests.cpp)

# Uses POSIX file functions.
if (NOT WIN32)
    list(APPEND sources MainViewTests.cpp)
endif ()

nano_add_executable(WindowTests
        SOURCES ${sources}
        TARGETS embedded-compiler-window)

target_compile_definitions(WindowTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>")

if (APPLE)
    target_sources(WindowTests PRIVATE MenuKeys-macOS.mm)
    target_link_libraries(WindowTests PRIVATE "-framework AppKit")
endif ()

add_dependencies(WindowTests ${app_targets})
