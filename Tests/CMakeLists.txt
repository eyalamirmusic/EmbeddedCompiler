set(CMAKE_FOLDER Tests)

find_package(NanoTest REQUIRED)

add_subdirectory(CLibrary)
add_subdirectory(CommandLine)
add_subdirectory(App)
add_subdirectory(Build)
add_subdirectory(Window)
add_subdirectory(Container)
