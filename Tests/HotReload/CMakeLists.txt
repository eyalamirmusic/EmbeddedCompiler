nano_add_executable(HotReloadTests
        SOURCES
            DemoContentTests.cpp
            EditableDemoTests.cpp
            PluginTargetTests.cpp
            ReloadablePluginTests.cpp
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

nano_add_executable(PrecompiledHeaderTests
        SOURCES PrecompiledHeaderTests.cpp
        TARGETS embedded-compiler-hot-reload)
target_compile_definitions(PrecompiledHeaderTests PRIVATE ${plugin_folder_definitions})

# The test writes the source and both headers.
embedded_compiler_add_hot_reload(PrecompiledHeaderTests HeaderTestPlugin
        PRECOMPILE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/Plugin Header.h"
        SOURCES
            "${CMAKE_CURRENT_BINARY_DIR}/HeaderTestPlugin.cpp"
            "${CMAKE_CURRENT_BINARY_DIR}/Plugin Include/Value.h")
target_include_directories(HeaderTestPlugin INTERFACE
        "${CMAKE_CURRENT_BINARY_DIR}/Plugin Include")
target_compile_definitions(HeaderTestPlugin INTERFACE "PREFIX=\"value \"")
add_dependencies(PrecompiledHeaderTests ${app_targets})
