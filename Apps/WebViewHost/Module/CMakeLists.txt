# The page's module, and what a View for it is compiled with. ../CMakeLists.txt configures
# and builds this, and explains why it is a project of its own.
cmake_minimum_required(VERSION 3.31)
project(WebViewHost LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(repository "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
cmake_path(NORMAL_PATH repository)
list(APPEND CMAKE_MODULE_PATH "${repository}/CMake")

# For every object of the page, those of eacp and its dependencies included. Without the
# second option they would get the older exception instructions. The compiler in the browser
# makes the standard ones, and an engine takes only modules that keep to one of the two.
add_compile_options(-fPIC -sWASM_LEGACY_EXCEPTIONS=0)
find_package(eacp REQUIRED)

# What a View can use. Their headers are packaged, so a module that is added here has to be
# linked too. Other modules of eacp that these link with have to be listed as well.
set(view_modules eacp-core eacp-graphics eacp-gpu)

eacp_add_app(WebViewHost Main.cpp UnwindShim.cpp)
target_link_libraries(WebViewHost PRIVATE ${view_modules})

# A main module of level 1 takes all of its libraries and exports everything in them.
target_link_options(WebViewHost PRIVATE
        -sMAIN_MODULE=1
        -sAUTOLOAD_DYLIBS=0
        -sWASM_LEGACY_EXCEPTIONS=0
        "SHELL:--post-js \"${CMAKE_CURRENT_SOURCE_DIR}/LoadView.js\"")
set_property(TARGET WebViewHost APPEND PROPERTY
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/LoadView.js")

# How WebCompiler builds a View. This is the only place that has these arguments;
# WriteViewFiles.cjs adds the folders and definitions of the modules.
#
# - Without -matomics, which the page has: thread_local would then need thread-local
#   storage that only a page with threads sets up.
# - What the page does not have stays an import, which LoadView.js reports.
set(compile_arguments
        c++
        --target=wasm32-unknown-emscripten
        -fPIC
        -fvisibility=hidden
        -fwasm-exceptions
        -mllvm
        -wasm-use-legacy-eh=false
        -msimd128
        -iwithsysroot/include/compat
        -std=c++${CMAKE_CXX_STANDARD}
        -O2
        -DNDEBUG
        -c)
set(link_arguments
        ld
        -shared
        -Bdynamic
        --experimental-pic
        --unresolved-symbols=import-dynamic
        --export=__wasm_call_ctors
        --export=eacpReloadableTable
        --no-export-dynamic
        --no-stack-first
        --strip-debug)

# Has what the modules tell those who link with them, and nothing of the page's own.
add_library(view-interface INTERFACE)
target_link_libraries(view-interface INTERFACE ${view_modules})

set(module_folders "")

foreach (module IN LISTS view_modules)
    get_target_property(folder ${module} SOURCE_DIR)
    list(APPEND module_folders "${folder}")
endforeach ()

set(packages "")

foreach (package IN LISTS CPM_PACKAGES)
    list(APPEND packages
            "${package}=${CPM_PACKAGE_${package}_SOURCE_DIR}"
            "${package}-generated=${CPM_PACKAGE_${package}_BINARY_DIR}")
endforeach ()

# Sets output to the items of a list, which can be a generator expression, as a JSON array.
function(get_json_array list output)
    set(${output} "[$<$<BOOL:${list}>:\"$<JOIN:${list},\"$<COMMA>\">\">]" PARENT_SCOPE)
endfunction()

set(property "$<TARGET_PROPERTY:view-interface,INTERFACE")
get_json_array("$<REMOVE_DUPLICATES:${property}_INCLUDE_DIRECTORIES>>" includes)
get_json_array("$<REMOVE_DUPLICATES:${property}_COMPILE_DEFINITIONS>>" definitions)
get_json_array("${module_folders}" module_folders)
get_json_array("${packages}" packages)
get_json_array("${compile_arguments}" compile_arguments)
get_json_array("${link_arguments}" link_arguments)

set(settings "${CMAKE_CURRENT_BINARY_DIR}/WebView-settings.json")

file(GENERATE OUTPUT "${settings}" CONTENT "{
    \"emscripten\": \"${EMSCRIPTEN_ROOT_PATH}\",
    \"sysroot\": \"${EMSCRIPTEN_SYSROOT}\",
    \"packages\": ${packages},
    \"modules\": ${module_folders},
    \"includes\": ${includes},
    \"definitions\": ${definitions},
    \"compile\": ${compile_arguments},
    \"link\": ${link_arguments}
}
")

set(list "${CMAKE_CURRENT_BINARY_DIR}/WebView-sysroot.txt")
set(package "${CMAKE_CURRENT_BINARY_DIR}/WebView.sysroot")
set(arguments "${CMAKE_CURRENT_BINARY_DIR}/WebViewArguments.json")
set(pack "${repository}/Apps/WebCompiler/PackSysroot.cjs")

# The module stands for the headers that it was compiled with.
add_custom_command(
        OUTPUT "${package}" "${arguments}"
        BYPRODUCTS "${list}"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${CMAKE_CURRENT_SOURCE_DIR}/WriteViewFiles.cjs"
            "${settings}" "${list}" "${arguments}"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${pack}" "${list}" "${package}"
        DEPENDS WriteViewFiles.cjs "${pack}" "${settings}" WebViewHost
        COMMENT "Packing the headers for views"
        VERBATIM)

add_custom_target(WebViewFiles DEPENDS WebViewHost "${package}" "${arguments}")
