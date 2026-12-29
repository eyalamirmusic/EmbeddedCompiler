set(CMAKE_FOLDER EmbeddedCompiler)

add_subdirectory(EmbeddedCompiler/Build)
add_subdirectory(EmbeddedCompiler/CommandLine)
add_subdirectory(EmbeddedCompiler/HotReload)
add_subdirectory(EmbeddedCompiler/Toolchain)
add_subdirectory(EmbeddedCompiler/Window)

if (LINUX)
    add_subdirectory(EmbeddedCompiler/CLibrary)
endif ()
