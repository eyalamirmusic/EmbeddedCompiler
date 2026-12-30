set(CMAKE_FOLDER Tests)

find_package(NanoTest REQUIRED)

# What has to be built before the tests that run the app.
set(app_targets EmbeddedCompiler)

if (NOT WIN32)
    list(APPEND app_targets EmbeddedCompiler-runtimes)
endif ()

if (LINUX)
    add_subdirectory(CLibrary)
    add_subdirectory(Container)
elseif (APPLE)
    list(APPEND app_targets EmbeddedCompiler-signature)
endif ()

add_subdirectory(CommandLine)
add_subdirectory(App)
add_subdirectory(EndlessSource)
add_subdirectory(Build)
add_subdirectory(Window)
add_subdirectory(HotReload)
