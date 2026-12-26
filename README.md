# 🟧 Toaster Sandbox

Toaster Sandbox is a small SDL3 application for developing a reusable C++ framework for future Flamehorn projects. The same source builds for Windows and the browser.

The desktop window starts at 1280 × 720. The web build fills the browser viewport. The launchers follow their top corners until you move them. Drag the Plum launcher to the left and resize again to see it keep its new position relative to the canvas's top left.

Shrink the host until a launcher touches an edge, then expand it. Layout temporarily keeps top-level widgets inside the canvas and restores their requested positions as space returns. Dragging a displaced window sets a new position from where you see it. Oversized widgets start at the left or top on the affected axis. Children can extend beyond their parents, with drawing and hit testing clipped at the canvas edge.

Click **Spawn Window** in both launchers to compare the Dark and Plum themes on one canvas. Each launcher opens numbered windows below its starting position. Click a window to bring it forward, drag its title bar to move it, and click the **X** to dismiss a numbered window.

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
│   ├── Styles.hpp           # Sandbox colours, fonts and window metrics
│   ├── Theme.hpp            # Dark and Plum style selections
│   ├── SandboxWindow.hpp    # Persistent controls and spawn request
│   └── WorldDemo.hpp        # One-shot console check of object lifetimes
├── framework/
│   ├── AppConfig.hpp        # Startup settings
│   ├── Application.hpp      # Overridable application hooks
│   ├── EngineTime.hpp       # Shared frame timing
│   ├── Timer.hpp            # Independent stopwatches
│   ├── Transform2D.hpp      # Position, scale and rotation shared by sprites and world objects
│   ├── Events/              # Signals and connection lifetimes
│   ├── Graphics/            # Scene ordering, rendering, text engine, fonts and textures
│   ├── Resources/           # Asset ownership and ordered loading
│   ├── Scheduling/          # Frame phases and task registrations
│   ├── UI/                  # Canvas, widgets, layout and pointer events
│   └── World/               # Object ownership, handles, transforms and world sprites
├── assets/fonts/            # Inter, IBM Plex Mono and their licences
├── assets/particles/        # Shared spark PNG from Solar2DParticleDesigner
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

The first web build may need internet access to fetch the Emscripten ports for SDL3 and SDL3_ttf. The web target requires SDL 3.4.0 or newer for `SDL_WINDOW_FILL_DOCUMENT`.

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

The [world demo](app/WorldDemo.hpp) logs once during startup and the first `EndFrame`. It creates a plain object and a spatial object in a temporary [World2D](framework/World/World2D.hpp). Watch Sun's slot change generation when Moon reuses it. [Object handles](framework/World/World.hpp) stop resolving as soon as destruction is requested and remain safe to query after the world closes. The two visible sparks still draw independently of this demo.

[App resources](app/Resources.hpp) defines the core collection. The host calls `loadResources()` before `init()` and `unloadResources()` after `shutdown()`. A request such as `AppFonts::regular(15)` borrows a shared font until unload. Add bundled files and licences to `app_assets` in CMakeLists.txt.

Both builds require SDL 3.4 or newer for PNG loading. The orange and blue [world sprites](framework/World/Sprite.hpp) share one [texture](framework/Graphics/Texture.hpp) borrowed through `AppTextures::spark()`. Each pairs a [transform](framework/Transform2D.hpp) (position, scale and rotation) with an appearance (texture, anchor and tint). [Standalone sprites](framework/Graphics/Sprite.hpp) still support immediate drawing without a world.

In [App.hpp](app/App.hpp), the sparks overlap and swap Z-indices every three seconds. Higher values draw in front, with later registrations in front on ties. Watch the console for one initial order rebuild and one per swap. The [render scene](framework/Graphics/RenderScene2D.hpp) refreshes its cache on creation, retirement or changed priority. Rotation, tint and visibility are read live. The [renderer](framework/Graphics/Renderer2D.hpp) draws the world before the UI.

Left-click the overlap before and after a swap to see the frontmost spark's name and Z-index in the console. Empty space logs a miss. UI widgets receive the press first. World hit testing uses the rotated image rectangle, including transparent pixels. Hidden sprites, zero-opacity tints and sprites with `hitTestable = false` let clicks pass through.

The [sandbox themes](app/Theme.hpp) combine [reusable styles](app/Styles.hpp) using the framework's [style types](framework/UI/Styles.hpp). Create each canvas with a [theme](framework/UI/Theme.hpp) after loading fonts. Check `canvas.valid()` before building the UI. A missing label font prevents rendering. Button captions and window titles without fonts inherit the complete label style. The close glyph follows the title unless its button supplies a text style.

```cpp
UI::Canvas canvas(AppTheme::dark());
auto& column = canvas.create<UI::Container>({.size = {180, 100}, .theme = AppTheme::plum()});
column.createChild<UI::Button>({.size = {160, 36}, .text = "Save"});
```

Each widget inherits its parent's theme unless `.theme` selects a complete replacement for that subtree. An invalid override logs a warning and keeps the inherited theme. Widgets share immutable snapshots. Destroy the canvas before unloading the borrowed fonts. Windows created by a launcher are canvas siblings, so the Plum launcher selects Plum again when spawning a window.

A local `.style` replaces just one widget's style. In the sandbox every second window uses the same inset panel, with its label still inheriting Dark or Plum. Copy the effective style to change a few fields, or supply a fresh style to start from framework defaults. Use `.padding = UI::padding(0)` to explicitly clear insets, `.textStyle` for a complete font and colour, `.font` for just the font, or `.engine` for another text engine.

```cpp
auto danger = column.theme().button;
danger.normal = {170, 40, 48, 255};
danger.hovered = {200, 55, 65, 255};
danger.pressed = {130, 30, 36, 255};
column.createChild<UI::Button>({.size = {160, 36}, .text = "Delete", .style = danger});
```

The sandbox uses [Inter 4.1](https://github.com/rsms/inter/releases/tag/v4.1) Regular and SemiBold and keeps IBM Plex Mono available for diagnostics. CMake supplies the same relative paths on both platforms.

- Native builds link the installed SDL3 and SDL3_ttf libraries and copy the assets into the build directory.
- Web builds use the corresponding Emscripten ports and embed the assets.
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
