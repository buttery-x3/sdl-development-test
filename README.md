# 🟧 Toaster Sandbox

Toaster Sandbox is a small SDL3 application for developing a reusable C++ framework for future Flamehorn projects. The same source builds for Windows and the browser.

Click **Spawn Window** to open a numbered window beside the sandbox controls. Click anywhere in a window to bring it forward, drag its title bar to move it, and click the **X** to dismiss a numbered window. Each window lives inside the same SDL render target.

## Objectives

- Maintain a simple, readable C++ codebase.
- Support native Windows and WebAssembly builds.
- Keep platform-specific configuration separate from application logic.
- Minimise external dependencies.
- Retain direct control over rendering, application architecture and UI.
- Provide a reusable foundation for future projects.

## Technology

| Technology | Purpose |
|---|---|
| C++20 | Application language |
| SDL3 | Windowing, rendering, input and platform abstraction |
| SDL3_ttf | Text objects and font rendering |
| CMake | Build configuration |
| Ninja | Build execution |
| MSYS2 UCRT64 | Native Windows toolchain |
| Emscripten | WebAssembly toolchain |
| VS Code | Development environment |
| clangd | Code intelligence |
| GDB | Native debugging |

## Project Structure

```text
sdl-development-test/
├── main.cpp                 # SDL callbacks and frame lifecycle
├── app/
│   ├── App.hpp              # Configuration, resources, input and window creation
│   ├── Resources.hpp        # Core collection and named font references
│   ├── Typography.hpp       # Sandbox text styles for labels, titles and buttons
│   └── SandboxWindow.hpp    # Persistent controls and spawn request
├── framework/
│   ├── AppConfig.hpp        # Startup settings
│   ├── Application.hpp      # Overridable application hooks
│   ├── EngineTime.hpp       # Shared frame timing
│   ├── Timer.hpp            # Independent stopwatches
│   ├── Events/              # Signals and connection lifetimes
│   ├── Graphics/            # Renderer, text engine and font cache
│   ├── Resources/           # Asset ownership and ordered loading
│   ├── Scheduling/          # Frame phases and task registrations
│   └── UI/                  # Canvas, widgets, layout and pointer events
├── assets/fonts/            # Inter, IBM Plex Mono and their licences
├── CMakeLists.txt           # Shared build configuration
├── Doxyfile                 # API documentation settings
├── shell.html               # Browser host
└── .vscode/                 # Editor and debugger configuration
```

The native build, web build and generated API reference live in `build/`, `build-web/` and `Docs/api/` respectively. Git ignores these local outputs.

## Environment Setup

### Native Windows

Install MSYS2 from https://www.msys2.org/.

Open the MSYS2 UCRT64 terminal and install the required packages:

```bash
pacman -S --needed \
    mingw-w64-ucrt-x86_64-gcc \
    mingw-w64-ucrt-x86_64-sdl3 \
    mingw-w64-ucrt-x86_64-sdl3-ttf \
    mingw-w64-ucrt-x86_64-cmake \
    mingw-w64-ucrt-x86_64-ninja \
    mingw-w64-ucrt-x86_64-clang-tools-extra \
    mingw-w64-ucrt-x86_64-gdb
```

Add the following directory to the Windows user PATH:

```text
C:\msys64\ucrt64\bin
```

Restart VS Code and any open terminals after modifying PATH.

Verify the installation:

```powershell
g++ --version
cmake --version
ninja --version
clangd --version
gdb --version
```

### WebAssembly

Install Git and Python if they are not already available.

Clone and install the Emscripten SDK:

```powershell
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk

.\emsdk.bat install latest
.\emsdk.bat activate latest
```

The SDK is installed primarily within the cloned repository directory.

Activate the Emscripten environment in each terminal session used for web development:

```powershell
& D:\dev\emsdk\emsdk_env.ps1
```

Adjust this path to match your installation.

Verify the installation:

```powershell
em++ --version
```

The first web build may need internet access to fetch the Emscripten ports for SDL3 and SDL3_ttf.

## Building and Running

### Native Windows

From the project root, configure the native build:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe
```

Build the application:

```powershell
cmake --build build
```

Run the executable:

```powershell
.\build\sandbox.exe
```

### WebAssembly

Ensure the Emscripten environment is active.

Configure the web build:

```powershell
emcmake cmake -S . -B build-web -G Ninja
```

Build the application:

```powershell
cmake --build build-web
```

The generated output consists of:

- `sandbox.html` — browser host page.
- `sandbox.js` — generated JavaScript runtime and integration.
- `sandbox.wasm` — compiled application.

Start the development server:

```powershell
emrun --no_browser --port 8080 build-web/sandbox.html
```

Open http://localhost:8080/sandbox.html in a browser.

The web application should be served over HTTP rather than opened directly from the filesystem.

## API documentation

Install [Doxygen](https://www.doxygen.nl/download.html) and put `doxygen` on your PATH. The reference was tested with Doxygen 1.17.0. From the repository root, run these commands in PowerShell to generate the site and open it in your default browser.

```powershell
doxygen Doxyfile
Invoke-Item .\Docs\api\index.html
```

If you have already configured the native CMake build, `cmake --build build --target docs` runs the same generator. Documentation is an optional target.

Start with **Browse by topic** on the home page, or search for a symbol such as `createChild`. The site works locally without a web server.

After editing comments in `framework/`, `app/` or `main.cpp`, regenerate and refresh the page. Doxygen reports documentation warnings with file and line numbers and returns a failing exit code if any occur. Commit the source comments and `Doxyfile`. Git ignores the generated `Docs/api/` directory.

## VS Code

Recommended extensions:

- clangd
- CMake Tools
- C/C++ by Microsoft (for debugging)

The project includes VS Code configuration for native development and GDB debugging.

Use clangd for code intelligence and disable Microsoft's competing IntelliSense engine.

Press `F5` to build and debug the native application using the configured launch target.

## Application Architecture

CMake compiles `main.cpp` as a single translation unit. It includes the framework and application headers and drives the application through SDL3 callbacks.

| Callback | Responsibility |
|---|---|
| `SDL_AppInit` | Configure the host, initialise graphics, load resources, start App and reset frame timing |
| `SDL_AppEvent` | Handle quit requests and forward other events to App |
| `SDL_AppIterate` | Sample time, run scheduler phases, update, render and present |
| `SDL_AppQuit` | Release application resources before shutting down graphics |

To follow a click through the code, start in [SandboxWindow](app/SandboxWindow.hpp). Its button emits `clicked`, which the window forwards as `spawnWindowRequested`. [App](app/App.hpp) listens for that request and creates a [UI::Window](framework/UI/Window.hpp) with `allowsClosing = true` on the canvas.

Each test window owns its close listener. Calling `destroy()` retires the window from new input and rendering. The current event finishes, then the canvas releases the window and its children at `EndFrame`.

[App resources](app/Resources.hpp) defines the core collection. The host calls `loadResources()` before `init()` and `unloadResources()` after `shutdown()`. A request such as `AppFonts::regular(15)` borrows a shared font until unload. Add new font files and licences to `font_assets` in CMakeLists.txt.

[Sandbox typography](app/Typography.hpp) supplies [UI defaults](framework/UI/Typography.hpp) after fonts load. Labels, window titles and button captions use `body`, `windowTitle` and `button` respectively. A role without a font inherits the complete body style. Widget options capture the current style and shared text engine when constructed. Pass `.textStyle` for a complete font and RGBA colour, `.font` to override just the font, or `.engine` for another text engine. Destroy the widgets and call `UI::resetTypography()` before unloading their fonts.

The sandbox uses [Inter 4.1](https://github.com/rsms/inter/releases/tag/v4.1) Regular and SemiBold and keeps IBM Plex Mono available for diagnostics. CMake supplies the same relative paths on both platforms.

- Native builds link the installed SDL3 and SDL3_ttf libraries and copy the font assets into the build directory.
- Web builds use the corresponding Emscripten ports and embed the font assets.
- Each target maintains an independent build directory.

## Browser Integration

The browser serves as a host for the compiled application rather than as its UI framework.

Application rendering occurs within an HTML canvas. The minimal `shell.html` provides the canvas and loads the generated Emscripten runtime.

JavaScript and DOM integration remain available through Emscripten when platform-specific functionality is required.

Generated JavaScript and WebAssembly files should not be edited manually.

## Development Principles

- Prefer straightforward, understandable code.
- Introduce abstractions when they solve demonstrated problems.
- Keep dependencies intentional and minimal.
- Separate platform services from application logic.
- Test native and web targets regularly.
- Preserve control over rendering, memory, scheduling and interaction.
- Allow shared framework components to emerge through practical application development.

## Scope

The sandbox keeps the example small so each addition to the framework can be exercised in a working application.

Windows and WebAssembly are the initial supported targets. Linux and mobile platforms may be explored in future projects.

The toolchain versions are not currently pinned. Exact dependency versions should be recorded if reproducible builds become a requirement.

## The Orange Square, Retired

The orange square was the first inhabitant of the Flamehorn ecosystem. It ran on Windows. It ran on the web. We dragged it around for a while.

It has since retired to the top of this README.

**Long live the orange square.** 🟧
