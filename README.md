# EmbeddedCompiler

A C++ compiler and linker in one executable, built on
[eacp](https://github.com/eyalamirmusic/eacp) and LLVM's clang and lld. It has two
modes: with arguments it is a command-line tool, and with none it opens a window with
a code editor. A Linux machine that runs it needs no compiler and no development
packages. A Mac needs Apple's SDK, which cannot be shipped: install the Command Line
Tools (`xcode-select --install`) or Xcode. A Windows PC needs Visual Studio Build Tools
with the workload "Desktop development with C++", and a Windows SDK.

> **Early stage.** Linux with glibc and macOS on ARM64, and Windows on x64. See
> [Limits](#limits).

## Usage

```bash
EmbeddedCompiler c++ -std=c++20 -O2 -shared file.cpp -o libfile.so
EmbeddedCompiler cc main.c other.c -o program
EmbeddedCompiler c++ -c -fPIC file.cpp -o file.o
EmbeddedCompiler ld -shared file.o -o libfile.so
```

`c++` and `cc` take the arguments of `clang++` and `clang`, and `ld` those of
`ld.lld`, or of `ld64.lld` on macOS and `lld-link` on Windows. Everything runs inside
EmbeddedCompiler: no other compiler, assembler or linker is started. Linking always uses
the built-in lld, and only for the system it runs on, so asking for another linker with
`-fuse-ld=` or `--ld-path=` is an error.

The `ld` line above is for Linux. On macOS `ld` needs `-arch` and `-platform_version`,
which `c++` and `cc` pass by themselves.

A one-command `-shared` build compiles with `-fPIC` unless you pass a PIC or PIE
option yourself. Objects compiled separately with `-c` need `-fPIC` for a shared
library.

On macOS, compiling and linking with `-g` in one command also writes
`<output>.dSYM`, which holds the debug information. Keep it beside the output for the
debugger to find.

### The window

Edit the C++ source, press Build (or Ctrl+B or Ctrl+Enter, with Command in place of
Ctrl on macOS) and read the compiler's output below it. The result is a shared
library, or a program when Executable is ticked. The last line of the log shows its
path; the file is deleted by the next build that succeeds and when the window closes,
so copy it to keep it. On Windows, a file that is still loaded or running then stays in
the temporary folder. Building again is faster, for [results are
kept](#faster-repeated-compiles).

### Plugins that reload while the app runs

An app in this CMake project can have a plugin that EmbeddedCompiler compiles, not
CMake: when the app starts, and again each time you save the plugin's source. While
the source does not compile, the last plugin that did stays in use.
`Apps/PluginDemo` shows the text of its `Plugin.cpp` this way: start it, edit the text
in its window and press Ctrl+S (Command+S on macOS). You can also save the file from
another editor.

```cpp
// Plugin.cpp
#include <EmbeddedCompiler/Plugin/Plugin.h>

std::string getMessage() { return "Hello"; }

EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)
```

```cpp
// The app, with an event loop running
#include <EmbeddedCompiler/HotReload/PluginTarget.h>

auto plugin = EmbeddedCompiler::ReloadablePlugin {EmbeddedCompiler::getPluginSettings()};

plugin.onStateChanged = [&]
{
    if (const auto result = plugin.callText("getMessage"); result.succeeded)
        show(result.text);

    showError(plugin.getError());
};
```

```cmake
embedded_compiler_add_hot_reload(MyApp MyPlugin SOURCES Plugin.cpp)
target_include_directories(MyPlugin INTERFACE Include)
```

A plugin can also use eacp's Core library, `eacp::Strings` for example. Say so with
`EACP`:

```cmake
embedded_compiler_add_hot_reload(MyApp MyPlugin EACP SOURCES Plugin.cpp)
```

```cpp
// Plugin.cpp
#include <EmbeddedCompiler/Plugin/Plugin.h>
#include <eacp/Core/Utils/Format.h>

std::string getMessage() { return eacp::Strings::format("{} parts", 3); }

EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)
```

The plugin has its own copy of eacp, apart from the app's: what one of them sets in
eacp, the other does not see. Such a plugin exports only the functions named with
`EMBEDDED_COMPILER_PLUGIN_TEXT`. The plugin's linker cannot use the app's own eacp in
every case, so the first build with `EACP` also builds eacp's Core with
EmbeddedCompiler, which takes about half a minute. On Windows the plugin links with the
app's, and nothing is built twice.

The first compile of a plugin takes longest. [What it leaves](#faster-repeated-compiles)
in a folder of your user makes those after an edit faster, also in the app's next run.
`PluginSettings::cacheDirectory` names another folder, and an empty path turns this off:

```cpp
auto settings = EmbeddedCompiler::getPluginSettings();
settings.cacheDirectory = {};
```

`CMake/HotReload.cmake` lists what else `MyPlugin` takes. An exported function has no
parameters and returns a `std::string`; only its characters cross to the app, and an
exception arrives as a failed result. The plugin runs inside the app, so one that
crashes or never returns takes the app with it. The app reads the plugin's source and
EmbeddedCompiler from the folders it was built with, so this is for development and
not for an app you ship.

`Apps/ViewDemo` does the same for an eacp `View`, and runs on macOS only;
[a page](https://eyalamirmusic.github.io/EmbeddedCompiler/views/) has it
[in a browser](#views-on-the-web). Its window has the source, `Views.cpp`, beside the view that the source makes. Saving compiles it and
puts a new view in place of the old one. An error is shown below the last view that
worked.

- The new view starts afresh: nothing of the old one's state is kept.
- A view that crashes takes the app with it.
- The source can use only the libraries that the app itself links, here eacp's Core,
  Graphics and GPU among them.

`EmbeddedCompiler/HotReload/ReloadableView.h` shows how to do this in an app of your own,
with `HOST_EACP` in place of `EACP`.

`Apps/DirectoryDemo`, also for macOS only, makes one view from all C++ files of a folder.
It opens the folder that you name:

```bash
build/Apps/DirectoryDemo/DirectoryDemo.app/Contents/MacOS/DirectoryDemo ~/my-view
```

Without a name it opens a folder of your own to start from,
`~/Library/Application Support/EmbeddedCompiler/Directory Demo/My View`. The first launch
writes a small view there, and later ones open it as you left it. Delete the folder to
start over. New Folder (Command+N) writes the same files into a new folder, at the place
and with the name that you choose. It refuses a folder that already has files.

Open Folder (Command+O) opens another. Click a file to edit it. Saving a file compiles the
folder again, and so does adding, removing or renaming a C++ file, here or in another
program. A file with unsaved changes stays open: save it or undo the changes before you
go to another file or folder. Closing the window does not ask, and loses them.

- The view's code runs inside the app, with your rights. Open only folders you trust.
- One file of the folder, and no more, has `EACP_RELOADABLE`.
- The folder itself is where headers are found, and the only libraries are those that the
  app links, as above. CMake files are not read, and CMake's build folders are left out.
- A save compiles the files that it affects, and the
  [cache](#faster-repeated-compiles) has the others. Files with warnings are compiled
  each time.
- While a file is added or removed, the view is gone until the folder has compiled.

### What ships beside the executable

These folders have to stay beside the executable. Together they work from any
location:

- `include` and `lib`: clang's own headers; libc++, libc++abi and libunwind as static
  libraries; and compiler-rt's helper routines and start files, in place of GCC's.
  `c++` uses them by default, so what it builds needs no C++ library to run.
- `sysroot`: glibc 2.28's headers and link-time files (`crt1.o`, `Scrt1.o`, `crti.o`,
  `crtn.o`, `libc_nonshared.a`), and Linux 6.1's headers.
- `licenses`: the licence texts of all of it and of what the executable contains.

On macOS they are in `Contents/Resources` of `EmbeddedCompiler.app`, which is signed as
a whole: copy all of it, and change nothing inside. There is no `include` or `sysroot`,
and `lib` has only clang's own headers and compiler-rt's helper routines, which
`__builtin_available` needs. The rest, Apple's C++ library included, comes from the
SDK. That is the first found of `SDKROOT`, the developer tools chosen with
`DEVELOPER_DIR` or `xcode-select`, the Command Line Tools, and Xcode.

On Windows there are only clang's own headers in `lib`, and `licenses`. The C and C++
libraries come from the Build Tools and the Windows SDK.

In the build folder on Linux and Windows, CMake's own files are there too, and need not
be copied.

The C library itself is the machine's own, which every program already uses: on Linux,
EmbeddedCompiler links with the `libc.so.6` it is itself running with.

### Options that differ from clang

These are for Linux. On macOS `--system-toolchain` has no effect, and your own
`-isysroot` or `--sysroot=` replaces the SDK that EmbeddedCompiler found. On Windows
`--system-toolchain` has no effect either.

- `--system-toolchain`, which clang does not have, turns the shipped defaults off, so
  that clang looks for the machine's GCC, C++ library and C library headers, which
  must then be installed. clang's own headers are still the shipped ones, and lld
  still links.
- `-stdlib=libstdc++`, `--rtlib=libgcc` and `--unwindlib=libgcc` need
  `--system-toolchain` or a `--sysroot=` that has GCC's libraries.
- Your own `--sysroot=` replaces the shipped one and its C library, but not libc++ and
  compiler-rt.
- The defaults override `--sysroot=`, `-stdlib=`, `--rtlib=` and `--unwindlib=` when
  they come from a `--config=` file.
- `-static` is an error, because there is no static C library.

`-nostdlib++`, `-nostdinc++` and `-nostdlib` work as in clang.

#### Faster repeated compiles

`c++ --compile-cache=<folder>` keeps two things in the folder, and later compiles use
them from any process. It works on every system, and clang does not have it. Without the
option nothing is kept.

- The object file of each C and C++ source. While the source, its headers and the
  options stay the same, it is copied instead of compiling. Linking is always done.
- For C++, the precompiled `#include`s that the source starts with. They help when only
  the rest of it has changed.

The window and [plugins that reload](#plugins-that-reload-while-the-app-runs) use it by
themselves, all with one folder:

- macOS: `~/Library/Caches/EmbeddedCompiler/CompileCache`
- Linux: `EmbeddedCompiler/CompileCache` in `$XDG_CACHE_HOME`, or else in `~/.cache`
- Windows: `%LOCALAPPDATA%\EmbeddedCompiler\CompileCache`

In the browser the window keeps the object file and the precompiled `#include`s of the
latest build in memory, until the page is closed.

What to know about it:

- Of the `#include`s only the first run counts, with nothing but comments and empty
  lines before and between them.
- If the headers leave a `#pragma` like `data_seg`, `vtordisp` or `section` in effect,
  their `#include`s are not precompiled.
- Commands that do not write an object file compile as without the option. So do those
  with `-include`, `-MD`, modules, a precompiled header of your own, `-ftime-trace` or
  coverage.
- No object file is kept of a source that gave a warning, so that it is repeated each
  time, or that uses `__DATE__`, `__TIME__`, `__TIMESTAMP__` or an assembler's
  `.incbin`. The same goes for `-save-temps`, `-gsplit-dwarf`, `-mllvm` and profiles.
- With `-g`, or with `#include "..."` in the source, both are for one working folder
  only. Otherwise a source of the same name and text in another folder uses them too.
- If precompiling crashes, the command is run again without the cache.
- The messages are those of a compile without the option. When one is about a header
  or has colors, as in a terminal, the source is compiled again without the cache to
  get it right, which takes longer.
- The first compile takes longer too, and each set of `#include`s and options takes
  tens of megabytes. What was not used for a week, or is above 2 GB in all, is deleted.
- A changed header is noticed by its size and time. A new header that now comes before
  another one of the same name is not: delete the folder then.
- The folder is made for your user only. One that others can write to, or that cannot
  be written, is not used, without an error.

## Limits

- Linux with glibc and macOS on ARM64, and Windows on x64. Intel Macs are untested.
- The window cannot open or save files.

On Linux:

- What it builds runs on the glibc version of the machine it was built on, or a newer
  one.
- EmbeddedCompiler itself needs a glibc about as new as that of the machine it was
  compiled on, and the desktop's graphics and font libraries (Wayland, X11, FreeType,
  HarfBuzz, Fontconfig) even as a command-line tool.
- The shipped libc++ has the inline namespace `std::__embedded_compiler` instead of
  `std::__1`, which keeps it apart from another libc++ in the same process. Objects
  compiled against another libc++ therefore do not link with it. A library built here
  and a program that uses another C++ library can share a plain C interface, but not
  C++ types or exceptions.

On macOS:

- EmbeddedCompiler is built for macOS 11.0 or newer, but tested only on macOS 27.
- What it builds needs the macOS version of the machine it was built on, or the SDK's
  if that is older. `-mmacosx-version-min=` sets another.
- One command builds for one architecture.
- The app is signed ad hoc and not notarized.
- Linking with `-fsave-optimization-record` fails.

On Windows:

- `c++`, `cc`, `ld`, plugins that reload and building in EmbeddedCompiler's own window are
  tested, the window without showing it on a display.
- A DLL exports only functions marked `__declspec(dllexport)`, as in the window's sample.
- EmbeddedCompiler is a windowed program, so a command typed in cmd or PowerShell may
  show no output.
- What it builds needs Microsoft's Visual C++ runtime DLLs.

## Building

Needs CMake 3.31, Ninja and Git, on an ARM64 machine or, for Windows, an x64 one.

macOS (built and tested on 27) also needs Xcode, which has Git. The rest can come from
Homebrew:

```bash
brew install cmake ninja
```

Linux also needs pkg-config, a C++20 compiler and the libraries of
[eacp's Linux backend][eacp-linux].

Fedora (built and tested on 45, with GCC 16):

```bash
sudo dnf install gcc-c++ cmake ninja-build git pkgconf-pkg-config \
    wayland-devel wayland-protocols-devel libxkbcommon-devel libxkbcommon-x11-devel \
    libdecor-devel libxcb-devel xcb-util-cursor-devel xcb-util-wm-devel \
    freetype-devel harfbuzz-devel fontconfig-devel libcurl-devel \
    mesa-vulkan-drivers dejavu-sans-fonts dejavu-sans-mono-fonts
```

Debian and Ubuntu (the packages eacp names; their CMake can be older than 3.31):

```bash
sudo apt install g++ cmake ninja-build git pkg-config \
    libwayland-dev wayland-protocols libwayland-bin libxkbcommon-dev libdecor-0-dev \
    libxcb1-dev libxcb-xkb-dev libxkbcommon-x11-dev libxcb-randr0-dev \
    libxcb-xfixes0-dev libxcb-cursor-dev libxcb-icccm4-dev libxcb-xinput-dev \
    libfreetype-dev libharfbuzz-dev libfontconfig-dev libcurl4-openssl-dev \
    mesa-vulkan-drivers fonts-dejavu-core
```

Windows (built and tested with Visual Studio 2026) also needs the Build Tools and SDK
named at the top. Run the commands below in the "x64 Native Tools Command Prompt".

Then, in the repository:

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The app is `build/Apps/EmbeddedCompiler/EmbeddedCompiler`, or on macOS
`EmbeddedCompiler.app` in the same folder, with the executable in its
`Contents/MacOS`. On Windows it is `EmbeddedCompiler.exe` there, and the plugin demo is
`build\Apps\PluginDemo\PluginDemo.exe`.

The first build compiles the parts of clang and lld that the app links, always
optimised. It took 35 to 41 minutes on a busy 10-core ARM64 machine, and a build folder
takes about 6 GB. Later builds are short, so keep the build folder.

Except on Windows, the finished executable then compiles the runtime libraries itself.
They are rebuilt when LLVM's version, the shipped C headers or their settings change, not
when the executable does.

### For the web

With [Emscripten](https://emscripten.org) in place of a C++ compiler, the command line and
the window are built as two WebAssembly modules. Build in the window compiles in the
browser and then runs the program. The command line compiles and links for WebAssembly.
What it makes are programs for [WASI](https://wasi.dev) (`wasm32-wasip1`, one thread), so
to run one a page has to provide the functions of `wasi_snapshot_preview1`.

```bash
emcmake cmake -G Ninja -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
ctest --test-dir build-web --output-on-failure
```

In `build-web/Apps/WebCompiler` this makes `WebCompiler.js`, `WebCompiler.wasm`,
`WebCompiler.sysroot`, which is one file with the C and C++ libraries and all headers, and
the folder `licenses`. An instance of the compiler runs one job:

```js
const compiler = await createWebCompiler({sysroot, print, printErr});
compiler.FS.writeFile('main.cpp', source);
const exitCode = compiler.callMain(['c++', 'main.cpp', '-o', 'main.wasm']);
const program = compiler.FS.readFile('main.wasm');
```

`sysroot` is an `ArrayBuffer` of `WebCompiler.sysroot`, and later instances can take the
same one. `Tests/WebCompiler/WebCompilerTests.cjs` also runs the programs.

- Exceptions work. They, and so the C++ library, use WebAssembly's standard instructions
  for them (`exnref`), which older engines do not have. `-fno-exceptions` does not avoid
  these instructions, because it changes only your own code.
- The libraries carry debug information, which `-s` leaves out: `std::cout` takes 0.3 MB
  instead of 3.
- Programs get 8 MB of stack; `-Wl,-z,stack-size=<bytes>` changes that.
- Threads are not supported.
- Templates nested more than about 160 deep (in a worker of Chrome) can exhaust the
  JavaScript engine's stack, which ends the job with a `RangeError`.

The same folder has the window, and a plain page that also compiles and runs a program. To
open them, start the server and visit http://localhost:8080/WebWindow.html or
http://localhost:8080:

```bash
cmake --build build-web --target WebCompilerCompressed    # optional, takes minutes
node Apps/WebCompiler/Serve.cjs build-web/Apps/WebCompiler
```

- With the compressed files the browser downloads 16 MB instead of 71. It keeps them, in
  Cache Storage, until a build changes them.
- Any other server has to send `.wasm` as `application/wasm`. The page needs no
  cross-origin isolation (COOP and COEP headers), as it has no shared memory.
- Each compilation and each program runs in a worker of its own, which Stop or Cancel ends.
- `ctest` tests both pages if `google-chrome` or `chromium` is installed.

The build also makes `build-web/WebSite`, the window without the plain page as a folder for
any web server, below any address. CI tests it, and after each push to `main` publishes it at
https://eyalamirmusic.github.io/EmbeddedCompiler/. The demos described below are in its folders
`views` and `folder`, and use the same copy of the compiler. The files are in a folder named after their
hash, so that a page never mixes two builds. A page that was open during an update
asks to be reloaded once it needs a file that is gone.

The window needs WebGPU. Its shortcuts take Ctrl and Command alike. Click into the editor
before you type.

- The first build downloads the compiler, which does not count towards the time limit.
- Programs get no input. Their files are in memory and gone when they end.
- A program that writes more than 1 MB, or more than 100,000 times, is stopped.
- There are no shared libraries, and so no choice between them and executables.
- The window runs jobs through eacp's `Processes::WasmJob`.

In the plain page programs get their input when they start, and have neither files nor
`sleep`. Its workers and the functions of WASI are in `Apps/WebCompiler/WasmJob`, which
knows nothing of the compiler; `WasmJob.js` describes how to use it.

#### Views on the web

`WebViewDemo.html`, published at https://eyalamirmusic.github.io/EmbeddedCompiler/views/, is
`Apps/ViewDemo` in a browser: an editor with `Views.cpp`, and beside it the `View` that the
source makes. Ctrl+S, Cmd+S or Build compiles the text and puts a new `View` in place of the
old one. An error is shown below the last `View` that worked.

- The browser needs WebGPU. The first visit downloads about 30 MB from a server that compresses
  all files with gzip, and the browser keeps the compiler. A build after the first takes
  about a second.
- The new `View` starts afresh: nothing of the old one's state is kept. Your text is not
  stored, and is gone when the page is reloaded.
- A `View` has eacp's Core, Graphics and GPU, but no text and no widgets. eacp does not call
  `View::paint()` on the web, so a `GPUView` is drawn and a `View` that only paints is not.
- A `View` that crashes stands still until the next build. One with an endless loop freezes
  the whole page.

`WebDirectoryDemo.html`, published at
https://eyalamirmusic.github.io/EmbeddedCompiler/folder/, is `Apps/DirectoryDemo` in a
browser: a list of a project's files, an editor for one of them, and the `View` that they
make together. The first visit starts with a copy of the small view that the macOS app
starts with, and New Project replaces everything with a fresh one, after a question.

- Ctrl+S, Cmd+S or Save stores all files and builds them. Adding and deleting a file does
  too. You can go to another file without saving: a `*` marks the files that are not stored.
- The browser keeps the one project in its `localStorage`, for this site only. Clearing the
  site's data deletes it. If the browser has no room or allows no storage, the page says so,
  and the files are gone when it is closed or loaded again.
- In two tabs each save stores all files of its own tab, so the last one wins.
- Open Folder shows and builds the C++ files of a folder on your computer, by the rules of
  the macOS app: hidden files and the folders that CMake builds in are left out. CMake
  projects are not configured. Browser Project goes back to the browser's own project, which
  stays as it is. The page does not remember the folder when it is loaded again.
- The browser reads the files on your computer, and nothing is uploaded.
- In Chrome and Edge the page edits the folder itself, once you permit it. Saving writes only
  the files you changed. What another program changes is built within about a second, and a
  file that changed on both sides is overwritten only when you save a second time. New Folder
  writes the starting files to an empty folder.
- Other browsers, such as Firefox and Safari, open a copy, once. Download Changes gives you
  the files you changed, several of them as a zip file.

The build makes what a page of your own needs to do this, in the same folder and in
`WebSite`. `-DEMBEDDED_COMPILER_WEB_VIEW_HOST=OFF` leaves this and the demos out.

- `LiveView.js` does all of it for a page: given a source and an element, it compiles in
  workers and shows the `View` in a frame, and keeps the last one while a source has errors.
  `show()` takes one source. `showFiles()` takes several files, as an object of the text for
  each path, and compiles only the sources that changed, or all after a change to a header.
  Its first build also compiles the `#include`s that the source starts with, for the
  builds after it: as long as those stay the same, only the rest is compiled.
- `WebViewHost.html` is a page for a frame, with eacp's Core, Graphics and GPU and an empty
  window. It shows the `View` of a WebAssembly side module; `HostPage.js` describes the
  messages.
- `WebView.sysroot` has the headers of these libraries, their dependencies and
  Emscripten's C and C++ libraries. Give it to the compiler with its own:
  `createWebCompiler({sysroot: [sysroot, viewSysroot]})`. Its files are then in
  `/EmbeddedCompiler/view`.
- `WebViewArguments.json` has the compiler's arguments as the arrays `compile` and `link`.
  Append the input, `-o` and the output. `Tests/WebViewHost/ViewCompiler.cjs` does this.
- `WebView.json` has the size and hash of the other files, as `WebCompiler.json` does.

The source lists its factory with `EACP_RELOADABLE()`, as `Apps/ViewDemo/Views.cpp` does.
A side module fits only the page of its own build.

### Downloads

The first configure downloads the LLVM source archive (179 MB), on Linux two Debian
packages with glibc's and Linux's headers (5 MB), eacp, ECode and their dependencies. For
the web it is LLVM, wasi-sdk's libraries (120 MB), eacp, ECode and their dependencies.
The last three options below are for Linux. To use
local copies, set these when configuring, as in `-DCPM_eacp_SOURCE=<path>`:

| Option | Value |
| --- | --- |
| `CPM_LLVMProject_SOURCE` | An unpacked `llvm-project` |
| `CPM_eacp_SOURCE`, `CPM_ECode_SOURCE` | A checkout |
| `CPM_WasiSysroot_SOURCE`, `CPM_WasiBuiltins_SOURCE` | wasi-sdk's `wasi-sysroot` and `libclang_rt`, unpacked |
| `EMBEDDED_COMPILER_GLIBC_PACKAGE` | A `libc6-dev` `.deb`; its hash is not checked |
| `EMBEDDED_COMPILER_LINUX_HEADERS_PACKAGE` | A `linux-libc-dev` `.deb`; its hash is not checked |
| `EMBEDDED_COMPILER_RUNTIMES_SYSROOT` | A sysroot to compile the runtime libraries against, in place of the shipped one |

### Container check

```bash
cmake --build build --target ContainerCheck
```

This checks that the app works in a Fedora container with no compiler and no
development packages. It needs podman and downloads the image, so `ctest` does not run
it. `Tests/Container/run.sh <app folder>` does the same for an app that is already
built.

## License

EmbeddedCompiler is under the MIT licence, see [LICENSE](LICENSE). What it ships and
links has licences of its own: [ThirdParty](ThirdParty/README.md) lists each
component with its version, licence and source.

[eacp-linux]: https://github.com/eyalamirmusic/eacp/blob/develop/Docs/Linux.md#dependencies
