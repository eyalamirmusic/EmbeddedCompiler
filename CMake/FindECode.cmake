include(CPM)

# The code editor of the window. It fetches eacp under the same name, so
# find_package(eacp) has to come first for this project's options to apply.
CPMAddPackage(
        NAME ECode
        GITHUB_REPOSITORY eyalamirmusic/ECode
        GIT_TAG main
        EXCLUDE_FROM_ALL YES)
