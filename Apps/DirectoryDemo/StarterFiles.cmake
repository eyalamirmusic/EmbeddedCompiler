# The files that a new folder of Directory Demo starts with, for every version of it. A
# new file in Sample is added here. Makes no targets, so that a configure for the web can
# include it without the macOS app, and embed the same files with res_embed_add.
set(directory_demo_starter_folder "${CMAKE_CURRENT_LIST_DIR}/Sample")

set(directory_demo_starter_files
        "${directory_demo_starter_folder}/Flower.cpp"
        "${directory_demo_starter_folder}/Palette.cpp"
        "${directory_demo_starter_folder}/Shared/Palette.h")
