/** @file Exercise ancestry during construction without starting the editor. */
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Panel.hpp"
#include "../framework/UI/Viewport2D.hpp"
#include "../framework/UI/Window.hpp"
#include <cstdio>
#include <stdexcept>

namespace
{
    /// Only explicitly opted-in hosts expose the factory to application code.
    template<typename T>
    concept HostsWindows = requires(T& host) { host.template createWindow<UI::Window>({}); };
    static_assert(HostsWindows<UI::Viewport2D> && !HostsWindows<UI::Panel> && !HostsWindows<UI::Window>);

    /// @param condition Invariant to verify even in a release build.
    /// @param message Diagnostic on failure.
    void check(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    /// Observe attachment without exposing children in the public widget API.
    struct Parent : UI::Panel
    {
        using Panel::Panel;
        /// @return Number of successfully adopted children.
        std::size_t count() const { return childWidgets().size(); }
    };

    /// Required owner for a valid branch.
    struct Outer : Parent
    {
        using Parent::Parent;
    };

    /// Construct a child before this panel itself has joined the canvas.
    struct Branch : UI::Panel
    {
        /// @param context Parent and effective theme.
        /// @param options Panel settings.
        Branch(const UI::WidgetContext& context, const Options& options)
            : Panel(context, options), leaf(createChild<UI::Panel>({
                  .widget = {.name = "Leaf", .focusPolicy = UI::FocusPolicy::Programmatic}
              }))
        {
            check(&leaf.ancestor<UI::Panel>() == this, "Nearest parent during construction");
            check(&leaf.ancestor<Branch>() == this, "Derived ancestor during construction");
            check(!leaf.focus(), "Detached subtree gained focus");
            check(&leaf.ancestor<Outer>() == context.parent, "Missing outer ancestor");
        }

        UI::Panel& leaf; ///< Owned descendant used for post-attachment checks.
    };

    /// @param font Shared font for window titles. No graphics device is required.
    void verifyHosting(TTF_Font* font)
    {
        using namespace UI;
        std::unique_ptr<TTF_TextEngine, decltype(&TTF_DestroySurfaceTextEngine)> engine(
            TTF_CreateSurfaceTextEngine(), TTF_DestroySurfaceTextEngine);
        check(engine != nullptr, SDL_GetError());
        Framework::World2D world;
        Graphics::Renderer2D renderer;
        Theme theme{.label = {.font = font}};
        Canvas canvas(theme);
        canvas.setSize(700, 450);
        canvas.origin = {17, 23};
        auto makeHost = [&](float x) -> Viewport2D& {
            auto& view = canvas.create<Viewport2D>({
                .layout = {
                    .size = {.width = Dimension::fixed(320), .height = Dimension::fixed(220)},
                    .position = Position::manual({.x = x, .y = 50})
                },
                .world = world, .renderer = renderer
            });
            view.setStrata(Strata::Background);
            return view;
        };
        auto& left = makeHost(100);
        auto& right = makeHost(220);
        auto makeWindow = [&](Viewport2D& host, float x) -> Window& {
            auto& tool = host.createWindow<Window>({
                .widget = {.focusPolicy = FocusPolicy::Interaction},
                .layout = {
                    .size = {.width = Dimension::fixed(150), .height = Dimension::fixed(100)},
                    .position = Position::manual({.x = x, .y = 10})
                },
                .title = {.value = "Test", .engine = engine.get()},
                .behaviour = {.allowsMoving = true}
            });
            tool.setStrata(Strata::Medium);
            return tool;
        };
        auto& first = makeWindow(left, 10);
        auto& decoration = left.createChild<Panel>({});
        auto& second = makeWindow(left, 70);
        auto& other = makeWindow(right, 0);
        auto screen = [](float x, float y) { return SDL_FPoint{x + 117, y + 73}; };
        auto top = [&](float x) {
            auto* hit = canvas.hitTest(screen(x, 20));
            return hit ? hit->findAncestor<Window>() : nullptr;
        };
        auto pointer = [&](Input::PointerAction action, float x, float y) {
            Input::Event sample(Input::Pointer{action, screen(x, y), SDL_BUTTON_LEFT});
            canvas.handleInput(sample);
        };
        using enum Input::PointerAction;
        check(top(100) == &second && top(140) == &other, "Initial overlapping windows");
        pointer(Down, 30, 20);
        pointer(Up, 30, 20);
        check(top(100) == &first && top(140) == &other, "Raising a title raised the host");
        check(!canvas.bringToFront(decoration) && !canvas.bringToFront(first), "Invalid raise");
        Canvas foreign(theme);
        check(!foreign.sendToBack(first), "Cross-canvas reorder");
        canvas.clearFocus();
        Input::Event tab(Input::Key{Input::KeyAction::Down, SDL_SCANCODE_TAB, SDLK_TAB, SDL_KMOD_NONE, false});
        canvas.handleInput(tab);
        check(canvas.focusedWidget() == &first, "Raising changed Tab order");
        first.setStrata(Strata::High);
        check(canvas.sendToBack(first) && top(140) == &first, "Global strata lost to local order");
        first.setStrata(Strata::Medium);
        check(top(100) == &second && canvas.bringToFront(first), "Local send-to-back");
        pointer(Down, 30, 20);
        pointer(Move, 400, 300);
        canvas.layout();
        check(first.localBounds().x == 170 && first.localBounds().y == 120, "Drag exceeded host");
        pointer(Move, 250, 180);
        canvas.layout();
        check(first.localBounds().x == 170 && first.localBounds().y == 120, "Lost original grab point");
        pointer(Up, 110, 80);
        canvas.layout();
        check(first.localBounds().x == 90 && first.localBounds().y == 70, "Incorrect host-relative release");
        left.size = {.width = Dimension::fixed(180), .height = Dimension::fixed(80)};
        canvas.layout();
        check(first.localBounds().x == 30 && first.localBounds().y == 0, "Temporary host constraint");
        left.size = {.width = Dimension::fixed(320), .height = Dimension::fixed(220)};
        canvas.layout();
        check(first.localBounds().x == 90 && first.localBounds().y == 70, "Resize lost requested position");
        auto& inner = first.content().createChild<Viewport2D>({.world = world, .renderer = renderer});
        try
        {
            inner.createWindow<Window>({.title = {.value = "Nested", .engine = engine.get()}});
            throw std::runtime_error("Viewport inside a window accepted a nested window");
        }
        catch (const std::logic_error& error)
        {
            check(std::string_view(error.what()).find("nested window") != std::string_view::npos,
                  "Unexpected nested window diagnostic");
        }
        std::puts("Hosted window order, strata, focus, dragging and constraints passed");
    }

    /// @param font Real font borrowed until both canvas and descendants are destroyed.
    void verify(TTF_Font* font)
    {
        UI::Theme theme{.label = {.font = font}};
        UI::Canvas canvas(theme);
        canvas.setSize(320, 240);
        auto& outer = canvas.create<Outer>({.widget = {.name = "Outer"}});
        check(!outer.findAncestor<UI::Panel>(), "Lookup matched self");
        check(&outer.theme() == &canvas.theme(), "Root theme snapshot changed");
        auto& branch = outer.createChild<Branch>({.widget = {.name = "Branch", .theme = theme}});
        check(&branch.theme() != &outer.theme() && &branch.theme() == &branch.leaf.theme(),
              "Theme override did not propagate");
        check(&branch.leaf.ancestor<Outer>() == &outer && branch.leaf.debugPath() == "Outer > Branch > Leaf",
              "Attached ancestor chain changed");
        check(branch.leaf.focus() && canvas.focusedWidget() == &branch.leaf, "Attached focus failed");

        auto& wrong = canvas.create<Parent>({.widget = {.name = "Wrong"}});
        check(!wrong.findAncestor<Outer>(), "Sibling leaked into ancestry");
        try
        {
            wrong.createChild<Branch>({.widget = {.name = "Rejected"}});
            throw std::runtime_error("Missing required ancestor accepted");
        }
        catch (const std::logic_error& error)
        {
            check(std::string_view(error.what()).find("Wrong > Rejected > Leaf") != std::string_view::npos,
                  "Missing path in diagnostic");
        }
        check(wrong.count() == 0 && outer.count() == 1 && canvas.focusedWidget() == &branch.leaf,
              "Failed construction changed the tree or focus");
        check(wrong.createChild<UI::Panel>({}).findAncestor<UI::Panel>() == &wrong,
              "Parent unusable after failure");
    }
}

/// @return Zero if widget construction, ancestor lookup and window hosting checks pass.
int main()
{
    if (!TTF_Init())
        return 1;
    int status = 0;
    try
    {
        std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font(
            TTF_OpenFont("assets/fonts/Inter-Regular.ttf", 15), TTF_CloseFont);
        check(font != nullptr, SDL_GetError());
        verify(font.get());
        verifyHosting(font.get());
        std::puts("Widget context and ancestor checks passed");
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Widget check failed: %s\n", error.what());
        status = 1;
    }
    TTF_Quit();
    return status;
}
