add_library(embedded-compiler-toolchain STATIC
        CachedCompile.cpp
        Cc1.cpp
        Clang.cpp
        CompileCache.cpp
        CompileJob.cpp
        Lld.cpp
        PrecompiledIncludes.cpp
        PrecompiledState.cpp
        Toolchain.cpp)

target_include_directories(embedded-compiler-toolchain PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-toolchain PRIVATE
        embedded-clang-tools
        embedded-llvm)

if (LINUX)
    target_sources(embedded-compiler-toolchain PRIVATE Platform-Linux.cpp)
    target_link_libraries(embedded-compiler-toolchain PRIVATE
            embedded-compiler-c-library)
elseif (APPLE)
    target_sources(embedded-compiler-toolchain PRIVATE
            AppleSdk.cpp
            Dsymutil.cpp
            Platform-macOS.cpp)
    target_link_libraries(embedded-compiler-toolchain PRIVATE embedded-dsymutil)
elseif (WIN32)
    target_sources(embedded-compiler-toolchain PRIVATE Platform-Windows.cpp)
elseif (EMSCRIPTEN)
    target_sources(embedded-compiler-toolchain PRIVATE Platform-Web.cpp)
else ()
    message(FATAL_ERROR "EmbeddedCompiler does not support ${CMAKE_SYSTEM_NAME}.")
endif ()

# LLVM is built without RTTI, and deriving from its classes needs the same.
target_compile_options(embedded-compiler-toolchain PRIVATE
        $<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/GR-,-fno-rtti>)

# Comes from eacp, which the web build does without.
if (NOT EMSCRIPTEN)
    set_default_target_setting(embedded-compiler-toolchain)
endif ()
