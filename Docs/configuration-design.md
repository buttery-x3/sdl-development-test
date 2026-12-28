# Configuration and property registration

**Recorded on 2026-12-28**

**Status — shared widget and layout options implemented, reflection deferred.** Read this before discussing registration or refactoring widget constructors. The examples illustrate the intended design. The headers and generated API reference describe what compiles today.

We want to be able to read a construction site and understand which object owns each setting, what choices were made and which defaults still apply. Clarity and predictable autocomplete take priority over brevity, including when writing code with an AI assistant.

## Decisions to carry forward

- Keep ordinary C++20 inheritance for objects. Use composition to share configuration data. The two hierarchies can differ.
- Prefer designated initializers with explicit nesting that reflects ownership. Reuse the same options structure wherever properties have the same meaning. The base `Widget` constructor accepts shared settings and separate defaults to avoid positional booleans.
- Use strong types to express mutually exclusive choices. A fixed dimension needs a value. Dynamic and stretched dimensions should be expressible without a redundant fixed value. Keep requested sizing distinct from the numeric dimensions produced by layout.
- Prefer named construction functions scoped to the type they construct. Keep equivalent shorthands to a minimum. Small helpers are useful when they explain a relationship or policy. We have no need for a framework-wide fluent builder or variadic argument language to achieve this.
- Make property registration optional. Ordinary construction, property access and debugging must work independently of it. Target the current Windows and web toolchains. Explore a small in-house C++20 design before taking on dependencies, external code generation or newer language features.

Use named limits within the axis they constrain. The shared `.widget.layout` group owns sizing, positioning, padding and participation in parent measurement.

```cpp
.widget = {
    .layout = {
        .size = {
            .width = UI::Dimension::fixed(264),
            .height = UI::Dimension::dynamic({
                .min = 100,
                .max = 500
            })
        }
    }
}
```

Omit defaults when they convey no additional decision. Document those defaults beside the declarations so clangd and Doxygen can explain them.

## Lessons from the toolbar

- **Preserve widget-specific defaults.** A button normally accepts click and Tab focus. If a caller supplies only `.widget = {.name = "Inspector"}`, C++ initializes a new nested aggregate. A focus default applied only to the outer button's `widget` member can be lost. Supply defaults in the constructor and resolve optional overrides with `value_or()` so explicit `false` is respected.
- **Distinguish inheritance from an explicit zero.** Omitted padding and `UI::Padding::inherit()` use the effective widget style. `UI::Padding::none()` clears all four edges. A widget retains the original request, so `uniform(0)` remains distinguishable from `none()` even though both resolve to zero insets.
- **Keep measurement and allocation clear.** A stretched child contributes its minimum during measurement. A dynamic parent therefore cannot infer the child's full content size from stretch alone. Strong types can prevent contradictory settings on one axis, but parent-child interactions still need documentation and possibly diagnostics. See [layout rules](../framework/UI/Layout.hpp).

## What strong types settle for registration

The type describes a reusable concept. A property associates that concept with a particular owner and member. For example, width and height could both use one dimension converter while retaining distinct names and documentation. Use property-specific metadata for differences that depend on context. There is no requirement to wrap every primitive.

Shared nested options give a future inspector or importer a hierarchy to traverse. Registering a layout description once could serve every widget using it. C++20 still needs an explicit way to discover those members.

Keep three questions separate when discussing a registry.

1. **Types** — How do consumers interpret, validate, edit or convert a value of a given type?
2. **Properties** — Which members of a particular owner are exposed, under what names, and with what access and metadata?
3. **Construction** — If an importer eventually encounters a name such as `Button`, how does it find a factory and supply the required resources?

Construction settings and runtime properties can overlap without being identical. For example, direct destruction permission is a construction decision. Runtime changes to `Button::setEnabled()` must preserve focus and interaction cleanup. Registration must respect those operations. A read-only inspector can also expose derived state that should never be imported or edited.

## Reflection decisions — 2026-12-28

**Proceed with configuration independently.** Reflection can be a foundational library in the framework. Individual types and members opt in. A future registration should describe the ordinary C++ structures we write now, without changing their construction syntax or requiring property wrappers.

- Prefer a static description inside the owning type, close to its declarations. A name such as `reflect()` is illustrative. Describe local members once, reuse the reflected base's descriptions for inherited members and traverse nested configuration through its own types.
- Use direct access for ordinary data, getters and setters where behaviour matters, and read-only access for observations. For example, a button editor must call `setEnabled()` so disabling a button also releases focus. An inspector may read `isHovered()` without exposing a write operation.
- Keep existing SDL types. A consumer can treat `SDL_Color` as a single value. External descriptions remain an option when traversal of third-party members is useful.
- Keep programming guidance in source comments for clangd and Doxygen. Add runtime metadata when a consumer needs it. Avoid maintaining a second copy of the API documentation.

Runtime discovery through a selected `Object*` is desirable later. It is separate from looking up a type by name for construction. Neither capability is required to configure a widget. Existing owners, handles and creation functions retain their lifetime and ownership responsibilities.

## Where to resume

Unified dimensions are in place. `SizeRequest` holds a `Dimension` per axis. Fixed takes an exact extent. Dynamic and stretch accept optional limits. Measurement and allocation produce numeric `Size` values. `Position::manual()` ignores padding. `Position::aligned()` uses `offset.direction` to choose both the reference rectangle and the direction of positive edge offsets, even at zero displacement. `Padding` retains the requested mode and resolves against concrete style `Insets`. `WidgetOptions` carries caller overrides. `WidgetDefaults` supplies policies independently of partial initializers.

Defer the reflection implementation. When revisiting it, first demonstrate one nested option, one writable runtime property and one read-only value. Evaluate the code needed to add one property. The descriptor format, enumeration mechanism, dynamic type lookup, lifetime of borrowed views and any named registry remain open. No common reflection base, code generator, serialization format, importer or automatic editor has been chosen.

Keep this record focused on design decisions. Update it when a decision changes and keep implementation details in source comments.
