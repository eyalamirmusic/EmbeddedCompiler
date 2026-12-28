include(CPM)

# Fetching eacp from git. To point it at a local checkout instead, configure
# with -DCPM_eacp_SOURCE="$HOME/Code/eacp".
CPMAddPackage(
        NAME eacp
        GITHUB_REPOSITORY eyalamirmusic/eacp
        GIT_TAG develop
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "EACP_BUILD_WEBVIEW OFF")
