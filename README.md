# 🟧 Toaster Sandbox

Toaster Sandbox is a scene editor built with our reusable SDL3 framework. The framework owns runtime objects and their capabilities. The editor supplies selection, tools and presentation. The same source builds for Windows and the browser.

The desktop window starts at 1280 × 720. The web build fills the browser viewport. The Inspector follows the top-right corner until you drag its title bar.

Use **Inspector** (info), **Create** (document) and **Edit** (pen) on the left toolbar to toggle the windows independently. Create and Edit start hidden. The X hides a window and the arrow folds it to the title bar. Reopening preserves its position and folded state.

Open Create to configure a sprite. Its anchor starts at world origin (0, 0), currently the top-left of the viewport. Enter positive X and Y coordinates to place it farther into view. **Create** adds and selects a new object while keeping the draft for repeated placement. **Reset** restores the selected type's defaults. Hiding or folding the window preserves the draft.

Select a spark and open Edit to change its name, position, scale, rotation, Z-index or anchor. Enter or moving focus commits a field. Escape restores the current object value. X and Y commit independently. Both sparks retain their edited angles.

Use **Save** (disk) to write a scene on Windows or request a browser download. **Open** (folder) loads one JSON scene, such as [Sparks.scene.json](examples/Sparks.scene.json). Save any work you want to keep first. A successful Open replaces all objects without a confirmation prompt and clears selection. Your editor windows stay in place. Cancellation, invalid JSON and missing textures leave the previous scene usable. Check the console for errors.

Shrink the host until the Inspector touches an edge, then expand it. Layout temporarily keeps top-level widgets inside the canvas and restores their requested positions as space returns. Dragging a displaced window sets a new position from where you see it. Oversized widgets start at the left or top on the affected axis. Children can extend beyond their parents, with drawing and hit testing clipped at the canvas edge.

Click a spark to inspect it. Drag it to watch its world position change. Click empty space to clear the selection.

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
| [yyjson 0.12.0](third_party/yyjson/LICENSE) | In-memory JSON parsing and writing, built from the included C source |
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
├── app/                     # Editor namespace
│   ├── App.hpp
│   ├── Resources.hpp
│   ├── Demos/
│   │   ├── GraphicsDemo.hpp
│   │   ├── ReflectionDemo.hpp
│   │   ├── SparkDemo.hpp
│   │   └── WorldDemo.hpp
│   ├── Reflection/
│   │   └── PropertyFormatting.hpp
│   ├── UI/
│   │   ├── EditorViewport.hpp
│   │   ├── EditorWorkspace.hpp
│   │   ├── Toolbar.hpp
│   │   ├── Properties/
│   │   │   ├── PropertyEditors.hpp
│   │   │   ├── PropertyPanel.hpp
│   │   │   └── PropertyRow.hpp
│   │   ├── Styling/
│   │   │   ├── Styles.hpp
│   │   │   └── Theme.hpp
│   │   └── Windows/
│   │       ├── ObjectCreationWindow.hpp
│   │       ├── ObjectEditorWindow.hpp
│   │       └── ObjectInspectorWindow.hpp
│   └── World/
│       ├── ObjectCatalogue.hpp
│       └── ObjectSelection.hpp
├── framework/
│   ├── AppConfig.hpp        # Startup settings
│   ├── Application.hpp      # Overridable application hooks
│   ├── EngineTime.hpp       # Shared frame timing
│   ├── Timer.hpp            # Independent stopwatches
│   ├── Transform2D.hpp      # Position, scale and rotation shared by sprites and world objects
│   ├── Events/              # Signals and connection lifetimes
│   ├── Graphics/            # Scene ordering, rendering, text engine, fonts and textures
│   ├── Input/               # SDL translation, polling and application input events
│   ├── Json/                # Shared JSON documents, builders and diagnostics
│   ├── Reflection/          # Type descriptions, property paths and checked access
│   ├── Resources/           # Typed resource IDs, caching and preload groups
│   ├── Async/               # Deliver external results on the main thread
│   ├── Scheduling/          # Frame phases and task registrations
│   ├── Serialization/       # Reflected configuration to and from JSON
│   ├── UI/                  # Canvas, widgets, layout and pointer events
│   └── World/               # Scenes, object definitions, catalogues, live worlds and handles
├── assets/fonts/            # Inter, IBM Plex Mono and their licences
├── assets/particles/        # Shared spark PNG from Solar2DParticleDesigner
├── third_party/yyjson/      # Vendored C implementation and MIT licence
├── tests/Json.cpp           # Standalone wrapper checks
├── tests/Serialization.cpp  # Transform and sprite configuration round trips
├── tests/SceneSerialization.cpp # Scene validation and live world round trips
├── examples/Sparks.scene.json   # Generated version 1 scene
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

The web build requires a browser with native WebAssembly exception handling.
CMake enables `-fwasm-exceptions` at both compile and link time so the SDL callbacks
can catch C++ exceptions and run cleanup on Windows and the web.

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

### Completion queue checks

The standalone Windows check adds four test producers. The web check exercises the same delivery, scheduling and shutdown rules with single-threaded WebAssembly.

```powershell
cmake --build build-codex --target async-check
.\build-codex\async-check.exe
cmake --build build-web --target async-check
node build-web/async-check.js
```

### Reflected action and signal checks

Run [Actions.cpp](tests/Actions.cpp) from the repository root so the native test can open Inter. The WebAssembly target embeds the font. Both exercise canvas clicks, field submission, destruction of either endpoint and application commands that remain connected after setup.

```powershell
cmake --build build-codex --target action-check
.\build-codex\action-check.exe
cmake --build build-web --target action-check
node build-web/action-check.js
```

### JSON checks

The [reader](framework/Json/Document.hpp) and [builder](framework/Json/Builder.hpp) work without SDL initialisation. CMake builds yyjson separately and reuses it across C++ rebuilds. The optional checks run independently of editor startup.

```powershell
cmake --build build-codex --target json-check serialization-check
.\build-codex\json-check.exe
.\build-codex\serialization-check.exe
cmake --build build-web --target json-check serialization-check
node build-web/json-check.js
node build-web/serialization-check.js
```

Use your configured native build directory in place of `build-codex` if different. The web command runs the same WebAssembly checks with Node.js.

The separate scene checks initialise SDL to instantiate the sparks. Run the web test in a browser and look for the passing checks on the page. A missing texture error for `not-installed.png` is expected during the rollback test.

```powershell
cmake --build build-codex --target scene-check
.\build-codex\scene-check.exe
cmake --build build-web --target scene-check
emrun --no_browser --port 8080 build-web/scene-check.html
```

Open http://localhost:8080/scene-check.html. On Windows, running `scene-check.exe --example` prints the [sample document](examples/Sparks.scene.json) without initialising SDL.

## Design decisions

[Framework and scene editor design](Docs/design.md) explains what the application, framework and editor each own, how scenes and layouts fit together, and which capabilities are still planned.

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
| `SDL_AppEvent` | Handle quit, dispatch translated input and forward remaining SDL events |
| `SDL_AppIterate` | Sample time, collect completions, run scheduler phases, update, render and present |
| `SDL_AppQuit` | Close the completion queue and release application resources before shutting down graphics |

Copy a [sender](framework/Async/CompletionQueue.hpp) from `Async::completions.sender()` into each external callback. Only `sender.post(...)` is designed for use from other threads. It queues an owned callback for delivery before `BeginFrame`. Work posted during delivery waits until the next frame. Keep scheduler requests, signals and UI changes inside the delivered callback and check that the recipient still exists.

[Input](framework/Input/Input.hpp) updates polling before `Editor::App::handleInput()` receives each translated event. Press and release flags survive through `EndFrame`. The app forwards input to the canvas and can check `event.handled()` before running shortcuts. Events outside this translation still reach `Editor::App::handleEvent()`.

Use `widget.pointer()` for routed button, motion and wheel events. Use `widget.interaction()` for direct hover and capture cancellation notifications, including changes caused by layout or destruction. Consuming input marks it handled for the app. Stopping propagation affects only the current widget route.

Select a spark to inspect its live properties. The [Inspector](app/UI/Windows/ObjectInspectorWindow.hpp) is read-only, including the name. Dragging updates the position. Nested structures become groups. [Display rules](app/Reflection/PropertyFormatting.hpp) keep coordinates together, show IDs as slot / generation and display colours as #RRGGBBAA beside a swatch.

[App](app/App.hpp) checks the selection each frame. The [editor workspace](app/UI/EditorWorkspace.hpp) owns the canvas, builds the viewport and tools, and refreshes the toolbar and property windows. The inspector passes a fresh const view to the [property panel](app/UI/Properties/PropertyPanel.hpp). Its [bindings](framework/Reflection/PropertyBinding.hpp) retain paths of property descriptors, so switching between objects of the same reflected type reuses the [property rows](app/UI/Properties/PropertyRow.hpp) without retaining the previous object. A type change or clearing the selection replaces the column, with the old tree released at `EndFrame`.

The [Edit window](app/UI/Windows/ObjectEditorWindow.hpp) uses the same panel with an editable target. Each [editor](app/UI/Properties/PropertyEditors.hpp) holds the original object handle, subscribes to its own input and writes through the registered descriptor. An ordinary viewport click transfers focus before picking. Programmatically changing selection retires the old column immediately and discards unfinished input, even when the next object has the same type. Unsupported or read-only properties remain visible as readouts.

The [Create window](app/UI/Windows/ObjectCreationWindow.hpp) builds its type buttons from the [application catalogue](app/World/ObjectCatalogue.hpp). Its draft is an independent [object definition](framework/World/ObjectDefinition.hpp) copied from the chosen entry with `createDefinition()`. The same editors hold weak references and borrow the draft during each synchronous read or write. Reset or a type change replaces the draft and retires its controls. Created instances retain their own property values and share the loaded texture.

You can also build a definition directly from C++ options without an editor or catalogue. Copying preserves the current settings. Each call to `instantiate()` creates a new live object.

```cpp
using Definition = Framework::ObjectDefinition<Framework::World2D>;
auto spark = Definition::create<Framework::Sprite>({
    .object = {.name = "Spark"},
    .appearance = {.texture = {"particles/spark_2.png"}}
});
auto foreground = spark;
foreground.properties().read("visual").set(Framework::Visual2D::zIndexProperty, 20);
spark.instantiate(world);
foreground.instantiate(world);
```

The framework splits access into two independent parts. [Reflection::PropertyBinding](framework/Reflection/PropertyBinding.hpp) follows a path of descriptors for a particular root type. [Framework::ObjectPropertyTarget](framework/World/ObjectPropertyTarget.hpp) supplies a fresh root from an object handle or weak draft reference for one operation. Neither requires editor widgets.

The reverse operation captures one live object, including edits made since creation. It works through a base reference without an editor catalogue.

```cpp
const Framework::Object& selected = spark.instantiate(world);
const auto snapshot = Definition::capture(selected);
Framework::World2D preview;
auto& restored = snapshot.instantiate(preview);
```

The [capture mapping](framework/World/ObjectCapture.hpp) traverses reflected option groups and copies each shared property from the live object. A shared group such as the sprite appearance copies its entire value. Fields omitted from reflection outside those groups keep their C++ defaults. Types with different reconstruction rules can supply `static Options captureOptions(const T&)` for their complete configuration.

At startup the [reflection demo](app/Demos/ReflectionDemo.hpp) captures both sparks through base references, restores temporary edits on the original and checks the captured settings in a separate preview world. Open the browser console for the web build.

[Reflection](framework/Reflection/Reflection.hpp) works with either a live object or ordinary configuration data such as `Framework::Sprite::Options`. Read properties one level at a time. Writes require exact C++ types and use registered setters where present.

Use `type.action("setEnabled", &Button::setEnabled)` in a type's `reflect()` function to expose a method. For a live `UI::Button& button`, `Reflection::view(button).invoke("setEnabled", false)` runs its normal focus and styling logic. A view made through `UI::Widget&` sees only Widget's registered actions. Lookup is case-sensitive. A missing action, read-only target or argument mismatch returns false, and exceptions from the method propagate. Actions are listed separately from properties and never serialized.

Register a signal with `type.signal("clicked", &Button::clicked)`. Use reflected connections when names come from data. Ordinary C++ can still use `button.clicked.subscribe(...)` directly.

```cpp
const bool bound = Reflection::subscribe(
    Reflection::view(button), "clicked", Reflection::view(window), "hide");
```

Both endpoints must be writable and the recipient must derive publicly from `Events::Subscriber`. The action accepts either no arguments or every argument in order with matching unqualified types. A button emits the button itself. Text and number inputs emit the field itself. No value extraction occurs. Invalid bindings return false. Use `Reflection::connect()` instead for individual control and keep the returned `Events::Connection` alive. Either endpoint's destruction ends delivery even if that handle survives. Canvas cleanup disconnects retiring recipients before the deferred sweep.

Use an [ActionMap](framework/Reflection/ActionMap.hpp) to supply named commands from application code. The [workspace](app/UI/EditorWorkspace.hpp) binds Open to a method and Save to a lambda borrowing the world.

```cpp
Reflection::ActionMap actions;
actions.add("openScene", *this, &EditorWorkspace::openScene);
actions.add("saveScene", *this, [this, &world] { saveScene(world); });

if (!Reflection::subscribe(Reflection::view(*toolbar), "saveRequested", actions, "saveScene"))
    throw std::logic_error("Cannot bind toolbar Save");
```

The map can go out of scope after binding. Listeners share the callable and disconnect when the recipient cleans up. Any extra references captured by the lambda must remain valid for every call. While the map exists, `actions.invoke("openScene")` calls the same command directly. Start browser dialogs during a user gesture.

World creation options group the owned name under `.object`. Spatial drafts add `.transform`, and sprite drafts also expose `.visual` and `.appearance`. Edit the group containing a property. Drafts store texture IDs. World creation activates the live copy before publishing the object.

```cpp
Framework::Sprite::Options draft;
auto options = Reflection::view(draft);
options.read("object").set(Framework::Object::nameProperty, std::string{"Spark"});
options.read("visual").set(Framework::Visual2D::zIndexProperty, 10);
draft.appearance.texture = Editor::Textures::spark;
auto& spark = world.create<Framework::Sprite>(draft);
Reflection::view(spark).set(Framework::Visual2D::zIndexProperty, 20);
```

Every world object type must supply its own `static void reflect(Reflection::Builder<T>&)`. Give it a public name and call `type.base<Parent>()` before any local properties, as in [Sprite](framework/World/Sprite.hpp). The world checks the named chain through `Object` before construction and binds the concrete description alongside the ID. Inspect instances after `create()` returns. Individual properties and ordinary configuration types remain opt-in.

```cpp
if (auto* selected = selection.get())
{
    auto object = Reflection::view(*selected);
    auto transform = object.read("transform");
    auto position = transform.read("position");
    position.set("x", 120.0f);
    object.set("zIndex", 30);
}
```

Keep a world handle across frames and borrow again after resolving it. A direct field view refers to the original storage. A getter returns a read-only snapshot whose lifetime is shared by its nested views. Keep the view alive while using a pointer from `get<T>()`.

Use `Scene2D::capture()` to reproduce the current world in memory. Each live object contributes its authored settings in creation order. Hidden and nonvisual objects participate. Objects awaiting deferred destruction are already excluded.

```cpp
const auto snapshot = Framework::Scene2D::capture(world);
Framework::World2D preview;
snapshot.instantiate(preview);
```

The [world lifetime demo](app/Demos/WorldDemo.hpp) checks capture before deferred destruction and after slot reuse. It and the [graphics samples](app/Demos/GraphicsDemo.hpp) are available separately and disabled during normal use.

### Reflected JSON configurations

[Serialization::Json](framework/Serialization/Json.hpp) uses the registered property names on a configuration and its nested groups. The same rules cover SDL points and colours through [their existing descriptions](framework/Graphics/SDLProperties.hpp).

```cpp
#include "framework/Serialization/Json.hpp"
#include "framework/World/Sprite.hpp"

auto options = Serialization::Json::read<Framework::Sprite::Options>(
    R"({"object":{"name":"Spark"},"transform":{"rotation":-45}})");
auto text = Serialization::Json::write(options, {.pretty = true});
```

Reading starts with C++ defaults. Omitted members keep their values. Duplicate or unknown keys, incompatible values and violations of hard limits throw with a diagnostic location. Writing includes defaults. Resource references store only assets-relative paths and remain inactive when read. This converts one configuration in memory. Capturing a world and storing a complete scene are separate operations.

### Scene documents

[SceneSerialization](framework/World/SceneSerialization.hpp) converts a complete scene to and from UTF-8 strings. The [spark example](examples/Sparks.scene.json) was generated from the demo at 1280 × 720. Its positions are world coordinates. The editor still constructs its startup scene in C++.

```cpp
#include "framework/World/SceneSerialization.hpp"
#include "framework/World/Sprite.hpp"

auto catalogue = Framework::ObjectCatalogue<Framework::World2D>::create<Framework::Sprite>();
auto text = Framework::SceneSerialization::write(
    Framework::Scene2D::capture(world), {.pretty = true});
auto scene = Framework::SceneSerialization::read(text, catalogue);
Framework::World2D preview;
scene.instantiate(preview);
```

Version 1 requires `"format": "Scene2D"`, integer `"version": 1` and an ordered `objects` array. Every entry requires a case-sensitive `type` registered in the supplied catalogue and an `options` object. Register every type the application expects to load. Empty options select C++ defaults. The editor's creation presets apply only to `createDefinition()`.

Read errors include a diagnostic path or syntax location. Reading validates asset IDs without opening files. Use `scene.instantiate(world)` to append or `scene.replaceContents(world)` to load into the same world and retire the previous objects after successful creation. Both operations resolve assets during creation.

### Resources and packaging

Put files and licences under `assets/` and rebuild. CMake discovers the tree automatically, copies it beside the native executable and embeds it in the Web build. Everything in that folder ships. Use exact case and forward slashes relative to that folder. Both builds require SDL 3.4 or newer for PNG loading.

[App resources](app/Resources.hpp) defines the editor's core preloads. The host calls `loadResources()` before `init()` and `unloadResources()` after `shutdown()`. A request such as `Editor::Fonts::regular(15)` borrows a shared font until unload. The two [world sprites](framework/World/Sprite.hpp) and the editor preload share one [texture](framework/Graphics/Texture.hpp) through `Editor::Textures::spark`.

A [resource reference](framework/Resources/ResourceRef.hpp) stores a typed ID. Copy construction copies only the ID. Assignment to a live field resolves the replacement synchronously and keeps the previous value if loading throws `Framework::ResourceError`. An empty ID clears the image. Register nested resource fields as writable reflected members for automatic activation. Getter snapshots are skipped.

```cpp
Framework::Sprite::Options draft{.appearance = {.texture = {"particles/spark_2.png"}}};
Framework::ResourceCollection preload;
preload.collect(Reflection::view(draft));
if (preload.load())
{
    auto& sprite = world.create<Framework::Sprite>(draft);
    preload.unload(); // The sprite retains the texture independently.
    sprite.appearance.texture = {};
}
```

Preloading is optional. The [manager](framework/Resources/ResourceManager.hpp) shares each type and ID across worlds. The last release requests an EndFrame sweep. For [standalone sprites](framework/Graphics/Sprite.hpp), call `sprite.appearance.texture.activate()` once before drawing. Keep the reference active while borrowing its data.

### Rendering and selection

The [spark demo](app/Demos/SparkDemo.hpp) describes two editable sprites in a [Scene2D](framework/World/Scene2D.hpp) using the initial viewport dimensions. Instantiation appends objects in definition order and returns non-owning handles in that order. On a creation error, the scene retires the objects already returned by that call and rethrows the original exception. Previously existing objects remain in the world.

```cpp
Framework::Scene2D scene;
scene.add<Framework::Sprite>({.appearance = {.texture = {"particles/spark_2.png"}}});
Framework::ResourceCollection preload;
scene.collectResources(preload);
if (preload.load())
{
    auto created = scene.instantiate(world);
    preload.unload();
}
```

Preloading is optional. Discarding the scene or the returned handles leaves the live objects intact. The [render scene](framework/Graphics/RenderScene2D.hpp) refreshes its cache on creation, retirement or changed priority. Higher Z-indices draw in front, with later registrations in front on ties.

The [editor viewport](app/UI/EditorViewport.hpp) stretches across the canvas in the background stratum. Left-click a spark to select it or click empty space to clear the [selection](app/World/ObjectSelection.hpp). Windows above the viewport receive clicks first and preserve the selection. The [base viewport](framework/UI/Viewport2D.hpp) draws the world, then the editor outlines the rotated image rectangle, including transparent pixels, inside the same clip. Hidden sprites, zero-opacity tints and sprites with `hitTestable = false` let clicks pass through.

The [sandbox theme](app/UI/Styling/Theme.hpp) combines [reusable styles](app/UI/Styling/Styles.hpp) using the framework's [style types](framework/UI/Styles.hpp). Create each canvas with a [theme](framework/UI/Theme.hpp) after loading fonts. The label and each explicitly supplied text style require a loaded font. Omitted theme text styles use the label appearance. Close and collapse glyphs follow the resolved window title unless their own button styles specify a text style.

```cpp
UI::Canvas canvas(Editor::Theme::dark());
auto& column = canvas.create<UI::Container>({
    .layout = {
        .size = {.width = UI::Dimension::fixed(180), .height = UI::Dimension::fixed(100)}
    }
});
column.createChild<UI::Button>({
    .layout = {
        .size = {.width = UI::Dimension::fixed(160), .height = UI::Dimension::fixed(36)}
    },
    .text = {.value = "Save"}
});
```

Use sibling groups for widget settings. `.widget` holds the owned name, theme and interaction policies. `.layout` controls geometry and padding. Windows also accept `.behaviour` for the built-in close and collapse buttons, close action and dragging.

Each widget inherits its parent's theme unless `.widget.theme` selects a complete replacement for that subtree. An invalid canvas theme or explicit override throws `std::invalid_argument`. Widgets share immutable snapshots. Destroy the canvas before unloading the borrowed fonts.

`Canvas::create()` and `Widget::createChild()` attach a widget only after its constructor succeeds. If a required text display cannot be created, the widget throws `std::runtime_error` with the SDL error. Use the returned reference immediately. Later operations such as `Label::setText()` can still fail and return `false`.

A local `.style` replaces just one widget's style. Copy the effective style to change a few fields, or supply a fresh style to start from framework defaults. Use `.layout = {.padding = UI::Padding::none()}` to explicitly clear insets.

Use [TextOptions](framework/UI/TextOptions.hpp) under `.text` for labels, buttons and inputs, or `.title` for windows. Set `.value` to the initial UTF-8 content. The widget style supplies the default appearance, falling back to its theme role. A nested `.style` such as `Editor::Styles::section()` replaces the font and colour together. Then `.font` and `.colour` override those properties independently. Omit `.engine` to use the shared text engine.

```cpp
auto danger = column.theme().button;
danger.normal = {170, 40, 48, 255};
danger.hovered = {200, 55, 65, 255};
danger.pressed = {130, 30, 36, 255};
column.createChild<UI::Button>({
    .layout = {
        .size = {.width = UI::Dimension::fixed(160), .height = UI::Dimension::fixed(36)}
    },
    .text = {.value = "Delete", .colour = SDL_Color{255, 240, 240, 255}},
    .style = danger
});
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
