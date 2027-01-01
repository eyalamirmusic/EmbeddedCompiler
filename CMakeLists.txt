cmake_minimum_required(VERSION 3.31)

# LLVM and eacp must be built for the same version, so set this before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "The oldest macOS to run on.")

project(EmbeddedCompiler VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# LLVM is always a release build, and MSVC links only code of one C runtime, so a debug
# build of the app uses the release runtime too. It is the DLL so that the app and the
# plugins it loads can share a heap.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)

if (APPLE)
    enable_language(OBJCXX)
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME NO)
endif ()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/CMake")

# For the web the compiler and the window are two modules. The compiler's is added first,
# as it does without eacp and its compile options.
if (EMSCRIPTEN)
    set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
    include(AppData)
    find_package(LLVMProject REQUIRED)
    include(Licenses)
    include(WebSysroot)

    enable_testing()
    add_subdirectory(Lib/EmbeddedCompiler/CommandLine)
    add_subdirectory(Lib/EmbeddedCompiler/Toolchain)
    add_subdirectory(Apps/WebCompiler)
    add_subdirectory(Tests/WebCompiler)

    find_package(eacp REQUIRED)
    find_package(ECode REQUIRED)
    eacp_default_setup()

    add_subdirectory(Lib/EmbeddedCompiler/Build)
    add_subdirectory(Lib/EmbeddedCompiler/Window)

    option(EMBEDDED_COMPILER_WEB_VIEW_HOST
            "Build the pages that show views compiled in the browser" ON)

    if (EMBEDDED_COMPILER_WEB_VIEW_HOST)
        add_subdirectory(Apps/WebViewHost)
        add_subdirectory(Apps/WebViewDemo)
        add_subdirectory(Apps/WebDirectoryDemo)
        add_subdirectory(Tests/WebViewHost)
        add_subdirectory(Tests/WebViewDemo)
        add_subdirectory(Tests/WebDirectoryDemo)
    endif ()

    # Publishes the pages above with its own.
    add_subdirectory(Apps/WebWindow)
    add_subdirectory(Tests/WebWindow)
    return()
endif ()

include(AppData)
include(HotReload)
find_package(LLVMProject REQUIRED)
include(Licenses)
include(LLVMRuntimes)

if (LINUX)
    include(Sysroot)
endif ()

find_package(eacp REQUIRED)
find_package(ECode REQUIRED)
eacp_default_setup()
include(PluginEacp)

add_subdirectory(Lib)
add_subdirectory(Apps)

enable_testing()
add_subdirectory(Tests)
