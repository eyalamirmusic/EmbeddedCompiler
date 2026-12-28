eacp_add_app(EmbeddedCompiler Main.cpp
        BUNDLE_ID com.eyalamir.embeddedcompiler
        DISPLAY_NAME "EmbeddedCompiler"
        DESCRIPTION "A C++ compiler and linker in one executable.")

target_link_libraries(EmbeddedCompiler PRIVATE
        embedded-compiler-command-line
        embedded-compiler-toolchain
        embedded-compiler-window)

set_target_properties(EmbeddedCompiler PROPERTIES MACOSX_BUNDLE TRUE)

embedded_compiler_stage_clang_headers(EmbeddedCompiler)
embedded_compiler_stage_sysroot(EmbeddedCompiler)
embedded_compiler_stage_runtimes(EmbeddedCompiler)
embedded_compiler_stage_licenses(EmbeddedCompiler)

eacp_set_gui_subsystem(EmbeddedCompiler)
set_default_target_setting(EmbeddedCompiler)
