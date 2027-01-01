set(CMAKE_FOLDER Apps)

add_subdirectory(EmbeddedCompiler)
add_subdirectory(ReloadDemo)
add_subdirectory(PluginDemo)

if (APPLE)
    add_subdirectory(ViewDemo)
endif ()
