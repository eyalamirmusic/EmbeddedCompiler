nano_add_executable(AppTests
        SOURCES
            AppTests.cpp
            CompileTests.cpp
            LicenseTests.cpp
            LinkTests.cpp
            RuntimesTests.cpp
            SysrootTests.cpp
        TARGETS eacp-core)

target_compile_definitions(AppTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>"
        READELF="${CMAKE_READELF}")

add_dependencies(AppTests EmbeddedCompiler EmbeddedCompiler-runtimes)
