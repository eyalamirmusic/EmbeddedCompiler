set(sources
        AppTests.cpp
        CompileCacheTests.cpp
        CompileTests.cpp
        LicenseTests.cpp)

if (WIN32)
    list(APPEND sources WindowsLinkTests.cpp)
else ()
    list(APPEND sources LinkTests.cpp)
endif ()

if (LINUX)
    list(APPEND sources
            RuntimesTests.cpp
            SysrootTests.cpp)
elseif (APPLE)
    list(APPEND sources
            AppleRuntimesTests.cpp
            AppleSdkTests.cpp
            BundleTests.cpp)
endif ()

nano_add_executable(AppTests
        SOURCES ${sources}
        TARGETS eacp-core)

target_compile_definitions(AppTests PRIVATE
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>"
        $<$<PLATFORM_ID:Linux>:READELF="${CMAKE_READELF}">)

add_dependencies(AppTests ${app_targets})
