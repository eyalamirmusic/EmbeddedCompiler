# CLAUDE.md

Guidance for Claude Code when working in this repository.

EmbeddedCompiler is a C++ compiler and linker in one executable: LLVM's clang and lld,
linked into an [eacp](https://github.com/eyalamirmusic/eacp) app. With arguments it is
a command-line tool, with none it opens a window. It runs on ARM64 on Linux with glibc
and on macOS with Apple's SDK, and on x64 on Windows with Visual Studio Build Tools and
a Windows SDK.

## Build and test

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

- The first build compiles clang and lld (about 40 minutes, 6 GB). Later ones are
  short.
- On Windows, run these in an x64 Visual Studio command prompt. The app is a windowed
  program there: typed in cmd or PowerShell it may show no output.
- `cmake --build build --target ContainerCheck` tests the app in a container without
  development packages. It is for Linux only, needs podman and is not part of `ctest`.
  Run it after changes to what is shipped, or to how the C library is found.
- Tests run the real executable. Those of the window need no display, and on Linux ask
  for Vulkan's software renderer.
- `.github/workflows/build.yml` builds and tests on Linux, macOS and Windows, and for the
  web. A push to main also publishes the tested `WebSite` folder of the web build
  (`Apps/WebWindow/AssembleSite.cjs`) to GitHub Pages.

## Hard rules

- Never commit or push without the user's permission in the current conversation.
- Never delete a build directory without asking: LLVM takes about 40 minutes to
  rebuild.
- Never run two builds in one build directory at the same time.
- Do not change LLVM's options in `CMake/FindLLVMProject.cmake` in passing: it rebuilds
  all of LLVM.
- Include LLVM, clang and lld headers only in `Lib/EmbeddedCompiler/Toolchain`, and keep
  them out of `Toolchain.h`. That library is compiled without RTTI, like LLVM.
- `find_package(LLVMProject)` runs before `eacp_default_setup()`, so that eacp's compile
  options do not reach LLVM.
- What the app builds may read nothing outside the app folder except the machine's
  runtime C library. `Tests/App/SysrootTests.cpp` checks this. On macOS it also reads
  the user's Apple SDK, which cannot be shipped, and on Windows the Build Tools and
  Windows SDK.
- The app starts itself for compile jobs, and never another compiler or linker.
- After adding or updating a dependency that is shipped or linked, update its texts in
  `ThirdParty` and the table there. Copy texts from the source that is used, never from
  memory.

## Layout

```
Apps/EmbeddedCompiler/       the executable; stages what ships with it
Apps/WebWindow/              the window as a WebAssembly module of its own, built into the
                             folder of WebCompiler, from where its page loads the compiler;
                             with the four other Web* apps this is all that a configure
                             with Emscripten builds
Apps/WebViewHost/            a page for a frame that shows an eacp View compiled in the
                             browser. Module/ is a CMake project of its own, with other
                             options and its own eacp; it also packs the headers and writes
                             the arguments for compiling a View. Page/LiveView.js compiles
                             a source and shows its View in place of the last one
Apps/WebViewDemo/            ViewDemo in a browser, in WebSite's folder views: an eacp window
                             with the editor, and LiveView.js's element over it
Apps/WebDirectoryDemo/       DirectoryDemo in a browser, in WebSite's folder folder: a project
                             of several files, with DirectoryDemo's starter and list and
                             WebViewDemo's LivePane. ProjectStore is where files are kept:
                             the browser's storage, or a folder of the computer
                             (FolderStore, FolderAccess.js)
Apps/WebCompiler/            the compiler as a WebAssembly module, without eacp (README.md)
  Page/                      a page that compiles and runs a program in the browser
  WasmJob/                   runs a WebAssembly module in a worker; knows nothing of the
                             compiler. Page/ and LiveView.js use it: the window has eacp's
Apps/ReloadDemo/             source editor and status panel that PluginDemo, ViewDemo and
                             DirectoryDemo share
Apps/DirectoryDemo/          a list of a folder's files, an editor for one and the View that
                             all of them make, on macOS only. Sample/ is embedded, and
                             written as the user's first folder (StarterFiles.cmake)
Lib/EmbeddedCompiler/
  CommandLine/               subcommands, --version and --help
  Toolchain/                 clang and lld behind an interface free of LLVM types;
                             Platform.h is what each system defines in a file of its own.
                             CompileCache is the folder of --compile-cache; CompileJob has
                             the keys and records what a compile reads; CachedCompile keeps
                             object files there, and PrecompiledIncludes what sources
                             start with, with PrecompiledState for what clang leaves out
  CLibrary/                  finds the C library the process runs with; Linux only
  Build/                     runs the app itself as a child and collects its output; on the
                             web Builder-Web.cpp runs WebCompiler in eacp's WasmJob, with
                             the *Worker.js beside it, and ProgramRunner what was built.
                             CacheDirectory names the user's folder for --compile-cache,
                             which the window and plugins use. Tests set one of their own
  Plugin/, HotReload/        a plugin's own header, and the host that compiles and reloads
                             it (CMake/HotReload.cmake; Apps/PluginDemo is the demo).
                             CMake/PluginEacp.cmake: the copy of eacp a plugin links with,
                             which the finished app builds. ReloadableView: a plugin that
                             makes an eacp View with the host's own eacp (HOST_EACP), on
                             macOS only; Apps/ViewDemo is the demo. SourceFolder finds the
                             C++ files of a folder, for a plugin made from all of them
  Window/                    editor, toolbar and log
Tests/<Module>/              tests of a module
Tests/App/                   tests that run the executable
Tests/Container/             the container check
Tests/EndlessSource/         a source whose compilation never ends, for tests that stop one
CMake/AppData.cmake          names the folder of what ships with the app, and signs the
                             macOS bundle; what is staged there must come before that
CMake/FindLLVMProject.cmake  LLVM's version and options
CMake/Sysroot.cmake          the pinned glibc and Linux header packages
CMake/WebSysroot.cmake       the pinned WASI libraries for the web, packed into one file;
                             their exception ABI has to match clang's
CMake/LLVMRuntimes.cmake     builds libc++ and compiler-rt with the finished app; on
                             macOS only compiler-rt's builtins
CMake/Licenses.cmake         stages the licence texts
ThirdParty/                  licence texts, not code
```

## Conventions

- Match the style of the surrounding code; `.clang-format` and `.clang-tidy` are in the
  root.
- Tests use [NanoTest](https://github.com/eyalamirmusic/NanoTest).
- New sources are added to their folder's `CMakeLists.txt`.

## Where to read more

- `README.md`: options, what ships, limits, prerequisites and local dependency
  checkouts. Read it before changing the command line's defaults.
- `ThirdParty/README.md`: versions, licences and sources of all components.
- [eacp's docs](https://github.com/eyalamirmusic/eacp/tree/develop/Docs): `Linux.md` for
  packages and display servers, `Consuming.md` for the CMake functions.
