nano_add_executable(HotReloadTests
        SOURCES
            DemoContentTests.cpp
            EditableDemoTests.cpp
            PluginTargetTests.cpp
            ReloadablePluginTests.cpp
            SourceFolderTests.cpp
        TARGETS
            embedded-compiler-hot-reload
            plugin-demo-content)

# For PluginFolder.h.
set(plugin_folder_definitions
        EMBEDDED_COMPILER_APP="$<TARGET_FILE:EmbeddedCompiler>"
        PLUGIN_INCLUDE_DIRECTORY="${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_compile_definitions(HotReloadTests PRIVATE ${plugin_folder_definitions})

# Each kind of argument, with the characters that need quoting.
embedded_compiler_add_hot_reload(HotReloadTests TestPlugin
        SOURCES
            "Test Plugin/Plugin.cpp"
            "Test Plugin/Include Folder/Name.h")

target_include_directories(TestPlugin INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/Test Plugin/Include Folder")
target_compile_definitions(TestPlugin INTERFACE
        "TEXT=\"a \\\"quoted\\\" text\"")
target_compile_options(TestPlugin INTERFACE -Werror=return-type)
target_link_options(TestPlugin INTERFACE
        "$<TARGET_FILE:TestPluginLibrary>")

# What the plugin links with. It has only C names, for the C++ library differs.
add_library(TestPluginLibrary STATIC "Test Plugin/Library.c")
add_dependencies(HotReloadTests ${app_targets} TestPluginLibrary)

if (TARGET embedded-compiler-plugin-eacp)
    nano_add_executable(EacpPluginTests
            SOURCES EacpPluginTests.cpp
            TARGETS embedded-compiler-hot-reload)

    target_compile_definitions(EacpPluginTests PRIVATE
            ${plugin_folder_definitions}
            PLUGIN_ARGUMENTS_FILE="${CMAKE_CURRENT_BINARY_DIR}/EacpTestPlugin-$<CONFIG>.rsp"
            APP_EACP_ARCHIVE="$<TARGET_FILE:eacp-core>")

    # The test writes the source.
    embedded_compiler_add_hot_reload(EacpPluginTests EacpTestPlugin EACP
            SOURCES "${CMAKE_CURRENT_BINARY_DIR}/EacpTestPlugin.cpp")

    add_dependencies(EacpPluginTests ${app_targets})
endif ()

if (APPLE)
    nano_add_executable(ViewPluginTests
            SOURCES ViewPluginTests.cpp
            TARGETS embedded-compiler-view-reload eacp-gpu)

    target_compile_definitions(ViewPluginTests PRIVATE ${plugin_folder_definitions})

    # The test writes the source.
    embedded_compiler_add_hot_reload(ViewPluginTests ViewTestPlugin HOST_EACP
            SOURCES "${CMAKE_CURRENT_BINARY_DIR}/ViewTestPlugin.cpp")

    target_include_directories(ViewTestPlugin INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/Test View")
    target_link_libraries(ViewTestPlugin INTERFACE eacp-gpu)

    add_dependencies(ViewPluginTests ${app_targets})

    nano_add_executable(SourceFolderPluginTests
            SOURCES SourceFolderPluginTests.cpp
            TARGETS embedded-compiler-hot-reload)

    target_compile_definitions(SourceFolderPluginTests PRIVATE
            ${plugin_folder_definitions})

    # The test names the sources.
    embedded_compiler_add_hot_reload(SourceFolderPluginTests SourceFolderTestPlugin
            HOST_EACP)

    add_dependencies(SourceFolderPluginTests ${app_targets})

    # Apart from ViewPluginTests, for each executable has one plugin.
    nano_add_executable(ViewDemoTests
            SOURCES ViewDemoTests.cpp
            TARGETS view-demo-content eacp-gpu)

    target_compile_definitions(ViewDemoTests PRIVATE ${plugin_folder_definitions})

    # The test writes the source.
    embedded_compiler_add_hot_reload(ViewDemoTests ViewDemoTestPlugin HOST_EACP
            SOURCES "${CMAKE_CURRENT_BINARY_DIR}/ViewDemoTestPlugin.cpp")

    target_include_directories(ViewDemoTestPlugin INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/Test View")
    target_link_libraries(ViewDemoTestPlugin INTERFACE eacp-gpu)

    add_dependencies(ViewDemoTests ${app_targets})

    nano_add_executable(DirectoryDemoTests
            SOURCES
                DirectoryDemoTests.cpp
                StarterFolderTests.cpp
            TARGETS directory-demo-content eacp-gpu)

    target_compile_definitions(DirectoryDemoTests PRIVATE
            ${plugin_folder_definitions}
            DIRECTORY_DEMO_SAMPLE="${EmbeddedCompiler_SOURCE_DIR}/Apps/DirectoryDemo/Sample")

    # The test opens folders.
    embedded_compiler_add_hot_reload(DirectoryDemoTests DirectoryDemoTestPlugin
            HOST_EACP)

    target_include_directories(DirectoryDemoTestPlugin INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/Test View")
    target_link_libraries(DirectoryDemoTestPlugin INTERFACE eacp-gpu)

    add_dependencies(DirectoryDemoTests ${app_targets})
endif ()
