# Framework and scene editor design

**A world owns objects. A canvas owns widgets. A scene describes a world. A layout describes widgets. The application decides what happens.**

We are building a reusable C++ framework for Windows and the web. Toaster Sandbox is the first application built with it, a 2D scene editor. The editor gives us a practical way to develop the framework and discover which capabilities other applications will need.

The framework should work equally well for a game, a visual tool or a UI-only application such as a dashboard or document editor. An application can use a world, a canvas, both, or neither.

## The editor boundary

**A compatible application must be able to load and use a scene without the editor.** It needs the runtime implementations of the object types in the scene and access to their assets. It should never need the editor's windows, selection state or canvas.

Use a rotating sprite as a design test. If an author gives a sprite a rotation speed, the saved scene should describe that setting and the runtime should know how to apply it. The editor supplies the control for changing the speed. Closing the Edit window or loading the scene in another application must leave the behaviour intact.

That distinction also works in reverse. Selecting a sprite, drawing a selection outline and remembering where the Inspector sits are editor concerns. Saving the world should leave them out.

## What owns what

| Concept | Responsibility | Status |
|---|---|---|
| Application | Chooses what to create, retain, update, render and release. Owns application state and transitions. | Implemented |
| World | Owns live objects, assigns runtime identities and manages their lifetimes. A 2D world also registers its visuals for rendering. | Implemented |
| Canvas | Owns the root of a widget tree and coordinates layout, drawing, input and focus. Each widget owns its children. | Implemented |
| Scene | Describes a world's authored objects and their initial configuration. | Capture, JSON conversion, resource discovery and instantiation implemented for 2D. Editor file access planned. |
| Layout | Describes a widget hierarchy and its configuration for use in a canvas or a subtree. | Future direction |

### Scenes are data

A [Scene2D](../framework/World/Scene2D.hpp) has no update loop, rendering callbacks, input handling or active state. It owns ordered definitions. Instantiation adds objects to a world without clearing it. The world remains usable after the scene is discarded, and a single description can populate independent editor and preview worlds. Resource discovery is separate so the application controls preloading and retention.

Capturing a world records the current authored values of all live objects, including hidden and nonvisual objects. Retirement takes effect immediately for capture. The world preserves creation order across slot reuse so overlapping visuals with equal Z-indices keep their relative order when recreated.

Switching from gameplay to a menu, pausing a simulation or keeping a document open behind a settings page are application decisions. The application can retain a world, replace it or just change which widgets are visible. Scene persistence requires no scene manager or second application lifecycle.

In the editor, opening another scene should replace the edited content while preserving the workspace. A future saved UI layout could describe the workspace independently. In the current source, [UI layout](../framework/UI/Layout.hpp) already handles sizing and positioning. Saving a widget hierarchy is a separate capability.

### Scene files and external tools

**Use versioned JSON (`.scene.json`) for scenes in both the editor and runtime applications.** Developers can construct scenes in C++, arrange them visually or generate them with external tools. A compatible application should be able to load a new scene at runtime without recompiling. The choice of scene format leaves future widget markup open.

[SceneSerialization](../framework/World/SceneSerialization.hpp) converts ordered object definitions through their reflected creation options. Version 1 preserves registered type and property names, authored values and resource identities. Missing settings use the concrete C++ defaults independently of editor presets. Conversion stays separate from desktop and browser file access.

Generating JSON Schema from reflection could give external tools and agents a specification that stays current with the application. A future API or MCP integration could expose selected operations such as inspecting, editing and rendering a scene.

### Rendering a world

The framework's [RenderScene2D](../framework/Graphics/RenderScene2D.hpp) is a live cache of visual registrations and drawing order. It has no responsibility for saved scenes. [Renderer2D](../framework/Graphics/Renderer2D.hpp) can draw that data straight to the SDL renderer.

The editor chooses to draw through a [Viewport2D](../framework/UI/Viewport2D.hpp) widget. This gives the world view the same layout, clipping and pointer routing as the surrounding tools. It lets a window cover a sprite and receive the click without the editor having to arbitrate between two input systems. The viewport borrows the world. Destroying the viewport leaves the world intact.

## Decisions that shape development

### Platform and execution

- Stay on **C++20** and target **SDL 3.4.0 or newer** with SDL3_ttf. Keep Windows and WebAssembly on the same application source. CMake handles native packaging and Emscripten embedding. The browser's HTML canvas hosts SDL output and is distinct from a framework `UI::Canvas`.
- Keep the current single translation unit build. [main.cpp](../main.cpp) owns the SDL callbacks, shared services, frame order and exception boundaries. [Application](../framework/Application.hpp) supplies the project-specific lifecycle. C++ exceptions are enabled on both targets and caught at the SDL boundary.
- Keep execution easy to trace. The [scheduler](../framework/Scheduling/Scheduler.hpp) runs requested work at explicit frame phases, including deferred cleanup. Applications decide when their own systems advance. Hiding a widget or skipping a render does not suspend scheduled work.
- Keep dependencies deliberate. Source comments and the generated Doxygen reference describe the API. The [README](../README.md) covers building, running and generating the reference.

### Objects, widgets and ownership

**Inheritance describes what an object is. Components describe additional behaviour it has. Configuration describes what the author intended. Runtime state describes what's happening right now.**

Components are a design direction. For example, a sprite could have an authored starting angle and an optional rotation component with an authored speed. Elapsed playback time and the angle currently on screen belong to runtime state.

- Use ordinary C++ inheritance for established capabilities. A plain object has identity, a 2D object has a transform, and a visual adds visibility, hit testing and drawing priority. Widgets have a separate hierarchy suited to parent-relative layout and interaction.
- Owners control destruction. World handles allow later lookup without keeping objects alive. Widget trees use exclusive ownership. Deferred destruction and scoped signal subscriptions let callbacks finish safely while retiring objects and widgets stop participating in interaction.
- A canvas requires an explicit theme. Descendants inherit it unless a subtree chooses another. Individual styles and text overrides apply locally. The application chooses its fonts and visual identity.

### Configuration and reflection

- Prefer readable designated initialisers and nested option groups that show who owns each setting. Share configuration by meaning. A sprite's object, transform, visual and appearance settings can sit side by side even when their runtime implementation spans several base classes.
- Use strong types for mutually exclusive choices. A fixed dimension stays fixed. Dynamic and stretch express different sizing policies. Keep requested configuration separate from calculated results so temporary constraints can be reversed. Preserve the distinction between an omitted setting and an explicit zero or `false`.
- Keep construction and debugging in ordinary C++20. [Reflection](../framework/Reflection/Reflection.hpp) uses explicit descriptions. World object types must describe their reflected inheritance for runtime discovery. Individual properties are exposed deliberately. Setters preserve behaviour such as invalidating cached drawing order when Z-index changes.
- Share property definitions where draft and live values have the same meaning. Keep hard validity limits distinct from suggested editing ranges. An inspectable value is not automatically editable or suitable for saving.
- [Individual object capture](../framework/World/ObjectCapture.hpp) starts from the reflected creation options. Shared definitions identify the live values to copy. Runtime identity and other live-only properties stay out. A shared group is copied as a whole, so keep transient state outside it or provide explicit reconstruction for the object.
- Runtime discovery answers what an existing object is. The [object catalogue](../framework/World/ObjectCatalogue.hpp) answers which types an application offers for creation and with which defaults. The editor uses both to generate controls.

### Resources

Assets under `assets/` ship with the application. A typed [resource reference](../framework/Resources/ResourceRef.hpp) stores an assets-relative identity in a draft. World creation activates reflected resource fields before publishing an object. Live assignments acquire a replacement before releasing the previous resource.

The [resource manager](../framework/Resources/ResourceManager.hpp) shares loaded data across worlds. A [collection](../framework/Resources/ResourceCollection.hpp) can discover dependencies and retain them independently of live objects. This supports explicit preloading without requiring a separate asset catalogue. The last release schedules deferred cleanup. Saving a scene should preserve resource identities, never SDL pointers or cache state.

## Where the editor stands

[App](../app/App.hpp) owns the world, catalogue, selection and [editor workspace](../app/UI/EditorWorkspace.hpp). The workspace builds the viewport, toolbar and tool windows. The [spark demo](../app/Demos/SparkDemo.hpp) supplies two editable sprites at startup. Their angles stay where the user sets them.

The editor supports picking, dragging, selection outlines, read-only inspection, creation from drafts and editing reflected properties. Create and Edit share generated controls. The Create window's draft is a working copy of an [object definition](../framework/World/ObjectDefinition.hpp). Each definition owns the configuration for one concrete type and can instantiate independent objects in compatible worlds, even after the catalogue is gone.

The editor opens and saves [scene documents](../examples/Sparks.scene.json) on Windows and web. Open keeps the same world and workspace. It retires previous objects only after the new scene instantiates successfully, then clears selection. The viewport and tools keep their existing references.

## Next goals and open decisions

1. **Scene persistence.** Add New to the editor. Persistent object identities and type naming across file versions still need decisions. Runtime world handles are unsuitable as saved identifiers.
2. **Animation.** Decide how to distinguish authored settings from transient playback values. Saving a preview halfway through a rotation should not silently change the intended starting angle.
3. **Richer tools and UI.** Extend the framework with controls such as sliders, dropdowns, scrolling, multiline editing and rich text. Reuse configuration and reflection for future UI markup where practical. A layer window and particle authoring remain longer-term editor goals.

These are priorities, not a fixed implementation sequence. Revisit a decision when a concrete use case exposes a limitation. Keep the boundary between authored content, runtime behaviour and editor tools clear as the project grows.
