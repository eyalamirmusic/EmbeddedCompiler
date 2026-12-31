# Run in the plugin's private build folder. After -- comes the usual build command.
cmake_minimum_required(VERSION 3.31)

set(command "")
math(EXPR last "${CMAKE_ARGC} - 1")
foreach (index RANGE ${last})
    if (after_separator)
        list(APPEND command "${CMAKE_ARGV${index}}")
    elseif (CMAKE_ARGV${index} STREQUAL "--")
        set(after_separator TRUE)
    endif ()
endforeach ()
list(GET command 0 compiler)

# -shared selects position-independent code on Linux, even though the header
# has no link step. Leave timestamps out so clang checks the contents of every
# input, including same-size edits within one second.
set(compile "${compiler}" c++
        --start-no-unused-arguments -shared --end-no-unused-arguments
        -fvisibility=hidden "@${flags}" -fpch-validate-input-files-content
        -Xclang -fmodules-validate-system-headers)

set(input -x c++-header "${header}" -MT Header.pch)
file(SHA256 "${flags}" current)
set(result 1)
if (EXISTS Header.pch AND EXISTS signature AND EXISTS Header.d)
    file(READ signature previous)
    if (previous STREQUAL current)
        # A new header earlier on the include path can hide one clang recorded.
        execute_process(COMMAND ${compile} ${input} -M -MF Current.d
                COMMAND_ERROR_IS_FATAL ANY)
        file(SHA256 Current.d found)
        file(SHA256 Header.d used)
        if (found STREQUAL used)
            # Check the contents too. A function unused here may be used by the plugin.
            file(TOUCH Empty.cpp)
            execute_process(COMMAND ${compile} -include-pch Header.pch
                    -fsyntax-only -Wno-error Empty.cpp
                    RESULT_VARIABLE result ERROR_QUIET)
        endif ()
    endif ()
endif ()

if (NOT result EQUAL 0)
    file(REMOVE signature)
    execute_process(COMMAND ${compile} -Xclang -fno-pch-timestamp
            ${input} -MD -MF Header.d -o Header.pch COMMAND_ERROR_IS_FATAL ANY)
    file(WRITE signature "${current}")
endif ()

execute_process(COMMAND ${command} -include-pch Header.pch
        -fpch-validate-input-files-content -Xclang -fmodules-validate-system-headers
        COMMAND_ERROR_IS_FATAL ANY)
