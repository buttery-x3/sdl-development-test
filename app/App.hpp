/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "../framework/EngineTime.hpp"
#include "../framework/Events/Signal.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/Graphics/DebugPrimitives.hpp"
#include "../framework/Graphics/Renderer2D.hpp"
#include "../framework/Graphics/Shapes.hpp"
#include "../framework/World/Sprite.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Window.hpp"
#include "Resources.hpp"
#include "SandboxWindow.hpp"
#include "Theme.hpp"
#include "WorldDemo.hpp"
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>

/** @defgroup sandbox Toaster Sandbox
 *  @brief Example application using the framework.
 */

/**
 * @brief Owns the sandbox resources and creates windows in response to UI requests.
 * @ingroup sandbox
 */
class App : public Framework::Application
{
public:
    /**
     * @brief Choose the sandbox display settings before graphics startup.
     * @return Initial desktop size, host resizing options and rendering preferences.
     */
    Framework::AppConfig configure() const override
    {
        return {
            .title = title,
            .width = 1280,
            .height = 720,
            .resizable = true,
            .maximized = false,
            .fillDocument = true,
            .vsync = true,
            .clearColor = {20, 25, 35, 255}
        };
    }

    /// @return Whether the sandbox fonts and spark texture are ready.
    bool loadResources() override { return AppResources::core.load(); }

    /**
     * @brief Compare an inherited canvas theme with a window subtree override.
     * @return True on success. On failure the host calls shutdown() to release partial state.
     */
    bool init() override
    {
        world.emplace();
        auto* spark = AppTextures::spark();
        auto& orange = world->create<Framework::Sprite>({
            .name = "Orange Spark",
            .transform = {.scale = {4, 4}},
            .zIndex = 10,
            .appearance = {.texture = spark, .colour = {255, 149, 48, 255}}
        });
        auto& blue = world->create<Framework::Sprite>({
            .name = "Blue Spark",
            .transform = {.scale = {3, 3}},
            .zIndex = 20,
            .appearance = {.texture = spark, .colour = {64, 207, 255, 215}}
        });
        orangeSpark = orange.handle<Framework::Sprite>();
        blueSpark = blue.handle<Framework::Sprite>();
        lastRebuild = 0;

        const auto dark = AppTheme::dark();
        plum = AppTheme::plum();
        canvas = std::make_unique<UI::Canvas>(dark);
        if (!canvas->valid() || !dark.window.titleTextStyle.font ||
            !plum.valid() || !plum.button.textStyle.font || !plum.window.titleTextStyle.font)
        {
            SDL_Log("Failed to load sandbox fonts: %s", SDL_GetError());
            return false;
        }

        auto& sandbox = canvas->create<SandboxWindow>({
            .name = "ToasterSandbox",
            .size = {260, 110},
            .position = UI::align(UI::Point::TopLeft, UI::inside(UI::Point::TopLeft), {24, 24}),
            .allowDirectDestruction = false,
            .title = title,
            .allowsMoving = true
        });

        auto& alternate = canvas->create<SandboxWindow>({
            .name = "PlumSandbox",
            .size = {260, 138},
            .position = UI::align(UI::Point::TopRight, UI::inside(UI::Point::TopRight), {24, 24}),
            .theme = plum,
            .allowDirectDestruction = false,
            .title = "Plum Sandbox",
            .allowsMoving = true
        });
        if (!sandbox.ready() || !alternate.ready())
            return false;

        spawnConnection = sandbox.spawnWindowRequested.connect(this, &App::spawnDefault);
        plumConnection = alternate.spawnWindowRequested.connect(this, &App::spawnPlum);
        worldDemo.start();
        return true;
    }

    /**
     * @brief Route mouse input to the canvas first and log unclaimed left presses in the world.
     * @param event Borrowed SDL event forwarded by the host.
     */
    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        {
            const SDL_FPoint point{event.button.x, event.button.y};
            auto* widget = canvas->pointerDown(point, event.button.button, event.button.clicks);
            if (!widget && event.button.button == SDL_BUTTON_LEFT)
            {
                auto hit = renderer.hitTest(world->renderScene(), point);
                if (const auto* visual = hit.get())
                    SDL_Log("World hit at (%.1f, %.1f): %s (Z %d)", point.x, point.y, visual->name.c_str(), visual->zIndex());
                else
                    SDL_Log("World miss at (%.1f, %.1f)", point.x, point.y);
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION)
            canvas->pointerMove({event.motion.x, event.motion.y});
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            canvas->pointerUp({event.button.x, event.button.y}, event.button.button, event.button.clicks);
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
            canvas->pointerLeave();
        else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_HIDDEN)
            canvas->cancelPointer();
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_ENTER ||
                 (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED && SDL_GetMouseFocus() == Graphics::window()))
        {
            SDL_FPoint mouse;
            SDL_GetMouseState(&mouse.x, &mouse.y);
            canvas->pointerMove(mouse);
        }
    }

    /// Rotate continuously and switch the front spark every three seconds, independent of frame rate.
    void update() override
    {
        const double seconds = EngineTime::runtime();
        const bool orangeInFront = std::fmod(seconds, 6.0) >= 3.0;
        const auto extent = canvas->size();
        const float x = extent.width * 0.5f;
        const float y = extent.height * 0.5f;
        if (auto* orange = orangeSpark.get())
        {
            orange->transform.position = {x - 12, y};
            orange->transform.rotation = std::fmod(seconds * 30.0, 360.0);
            orange->setZIndex(orangeInFront ? 20 : 10);
        }
        if (auto* blue = blueSpark.get())
        {
            blue->transform.position = {x + 12, y};
            blue->transform.rotation = std::fmod(seconds * -55.0, 360.0);
            blue->setZIndex(orangeInFront ? 10 : 20);
        }
    }

    /// Draw the world below the UI and log completed order rebuilds, including on-demand refreshes.
    void render() override
    {
        auto& scene = world->renderScene();
        if (!renderer.render(scene))
            SDL_Log("Scene drawing failed: %s", SDL_GetError());
        if (lastRebuild != scene.rebuildCount())
        {
            lastRebuild = scene.rebuildCount();
            const auto* orange = orangeSpark.get();
            const auto* blue = blueSpark.get();
            if (orange && blue)
                SDL_Log("Scene order rebuilt #%u: orange Z %d, blue Z %d",
                        static_cast<unsigned>(lastRebuild), orange->zIndex(), blue->zIndex());
        }

        if (!drawPrimitiveDemo() || !drawLineComparison() || !drawJoinComparison())
            SDL_Log("Primitive drawing failed: %s", SDL_GetError());
        canvas->render(Graphics::renderer());
    }

    /// Disconnect the app and release widget and sprite references before unloading assets.
    void shutdown() override
    {
        worldDemo.stop();
        spawnConnection.disconnect();
        plumConnection.disconnect();
        canvas.reset();
        orangeSpark = {};
        blueSpark = {};
        world.reset();
    }

    /// Release the saved Plum theme before unloading the core collection.
    void unloadResources() override
    {
        plum = {};
        AppResources::core.unload();
    }

private:
    /// @return Whether the sample shapes above the sparks drew successfully.
    bool drawPrimitiveDemo() const
    {
        const auto extent = canvas->size();
        const float x = std::floor(extent.width * 0.5f);
        const float y = std::floor(extent.height * 0.5f) - 130;
        constexpr SDL_Color orange{255, 149, 48, 255};
        constexpr SDL_Color blue{64, 207, 255, 255};
        const SDL_FRect square{x - 78, y - 18, 36, 36};
        const std::array<SDL_FPoint, 3> triangle{{
            {x, y - 18}, {x + 20, y + 17}, {x - 20, y + 17}
        }};

        return Graphics::draw(Graphics::Debug::Rectangle{.bounds = square, .colour = {255, 149, 48, 80}, .filled = true}) &&
               Graphics::draw(Graphics::Debug::Rectangle{.bounds = square, .colour = orange}) &&
               Graphics::draw(Graphics::Debug::Polyline{.points = triangle, .closed = true}) &&
               Graphics::draw(Graphics::Debug::Circle{.centre = {x + 60, y}, .radius = 18, .colour = blue}) &&
               Graphics::draw(Graphics::Debug::Point{.position = {x + 60, y}}) &&
               Graphics::draw(Graphics::Debug::Line{.start = {x - 78, y + 34}, .end = {x + 78, y + 34},
                                                    .colour = {255, 255, 255, 100}});
    }

    /// @return Whether the native, smooth and variable-width samples below the sparks drew successfully.
    bool drawLineComparison() const
    {
        const auto extent = canvas->size();
        const float x = std::floor(extent.width * 0.5f) + 0.5f;
        const float y = std::floor(extent.height * 0.5f) + 174.5f;
        const double seconds = EngineTime::runtime();
        const double angle = seconds * 0.5;
        const float dx = 64 * std::cos(angle);
        const float dy = 64 * std::sin(angle);
        const float width = 5.5 + 4.5 * std::sin(seconds * 1.5);

        // Use the same direction, length and colour to isolate the effect of edge smoothing.
        return Graphics::draw(Graphics::Debug::Line{
                   .start = {x - 160 - dx, y - dy}, .end = {x - 160 + dx, y + dy}}) &&
               Graphics::draw(Graphics::Line{
                   .start = {x - dx, y - dy}, .end = {x + dx, y + dy}}) &&
               Graphics::draw(Graphics::Line{
                   .start = {x + 160 - dx, y - dy}, .end = {x + 160 + dx, y + dy},
                   .stroke = {.thickness = width}});
    }

    /// @return Whether the three join and cap comparisons and closed outline drew successfully.
    bool drawJoinComparison() const
    {
        const auto extent = canvas->size();
        const float x = std::floor(extent.width * 0.5f);
        const float y = std::floor(extent.height * 0.5f);
        const float left = x - 232;
        const float right = x + 232;
        // Vertical guides mark the requested endpoints before the caps extend the stroke.
        for (float guide : {right - 72, right + 72})
        {
            if (!Graphics::draw(Graphics::Line{
                    .start = {guide, y - 96}, .end = {guide, y + 96},
                    .stroke = {.colour = {156, 180, 218, 150}}}))
                return false;
        }

        const auto row = [left, right](float cy, Graphics::Stroke stroke) {
            const SDL_FPoint points[] = {
                {left - 84, cy + 14}, {left - 42, cy - 14}, {left, cy + 14},
                {left + 42, cy - 14}, {left + 84, cy + 14}
            };
            return Graphics::draw(Graphics::Polyline{.points = points, .stroke = stroke}) &&
                   Graphics::draw(Graphics::Line{
                       .start = {right - 72, cy}, .end = {right + 72, cy}, .stroke = stroke});
        };
        const SDL_FPoint diamond[] = {{x, y - 68}, {x + 88, y}, {x, y + 68}, {x - 88, y}};
        return row(y - 72, {.colour = {64, 207, 255, 255}, .thickness = 20,
                            .cap = Graphics::LineCap::Butt, .join = Graphics::LineJoin::Miter}) &&
               row(y, {.colour = {255, 149, 48, 255}, .thickness = 20,
                       .cap = Graphics::LineCap::Square, .join = Graphics::LineJoin::Bevel}) &&
               row(y + 72, {.colour = {94, 230, 181, 255}, .thickness = 20,
                            .cap = Graphics::LineCap::Round, .join = Graphics::LineJoin::Round}) &&
               Graphics::draw(Graphics::Polyline{
                   .points = diamond, .stroke = {.colour = {156, 180, 218, 145}, .thickness = 2},
                   .closed = true});
    }

    /// Inherit the canvas theme for the left column.
    void spawnDefault() { spawnWindow(std::nullopt, "Dark", UI::Point::TopLeft, windowCount); }

    /// Spawned windows are canvas siblings, so select Plum again for this column.
    void spawnPlum() { spawnWindow(plum, "Plum", UI::Point::TopRight, plumCount); }

    /**
     * @brief Compare inherited panels with a local override on every second window.
     * @param selected Optional theme for this entire window. Omit to inherit from the canvas.
     * @param themeName Name shown inside the example panel.
     * @param corner Launcher corner from which successive windows cascade inward.
     * @param count Number of windows spawned by this launcher, incremented here.
     */
    void spawnWindow(const std::optional<UI::Theme>& selected, const char* themeName,
                     UI::Point corner, unsigned& count)
    {
        const float offset = 28.0f * (count % 5);
        const auto titleText = "Test Window " + std::to_string(++count);
        const bool useInset = count % 2 == 0;
        const auto caption = std::string(themeName) + (useInset ? " / inset panel" : " theme");
        auto& window = canvas->create<UI::Window>({
            .name = caption + " / " + titleText,
            .size = {260, 116},
            .position = UI::align(corner, UI::inside(corner), {24 + offset, 186 + offset}),
            .theme = selected,
            .title = titleText.c_str(),
            .allowsClosing = true,
            .allowsMoving = true
        });
        UI::Panel::Options sample{
            .name = "SamplePanel",
            .size = {224, 38},
            .position = UI::align(UI::Point::Middle)
        };
        if (useInset)
            sample.style = AppStyles::inset;

        auto& panel = window.content().createChild<UI::Panel>(sample);
        auto& label = panel.createChild<UI::Label>({
            .name = "ThemeName",
            .position = UI::align(UI::Point::Middle),
            .sizing = {.width = UI::SizeMode::Dynamic, .height = UI::SizeMode::Dynamic},
            .text = caption.c_str()
        });
        if (!window.valid() || !label.valid())
        {
            SDL_Log("Failed to create %s: %s", titleText.c_str(), SDL_GetError());
            window.destroy();
        }
    }

    static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
    WorldDemo worldDemo; ///< Independent console demonstration of world ownership.
    std::optional<Framework::World2D> world; ///< Constructed at init and released before textures unload.
    Graphics::Renderer2D renderer; ///< Draws the world before the UI.
    Framework::ObjectHandle<Framework::Sprite> orangeSpark; ///< Clockwise world sprite.
    Framework::ObjectHandle<Framework::Sprite> blueSpark; ///< Translucent counterclockwise world sprite.
    std::size_t lastRebuild = 0; ///< Last scene order revision reported to the console.
    std::unique_ptr<UI::Canvas> canvas; ///< Owns the persistent UI and disposable test windows.
    UI::Theme plum; ///< Second theme borrowing the same core font resources as Dark.
    unsigned windowCount = 0; ///< Left launcher's running spawn number.
    unsigned plumCount = 0; ///< Right launcher's independent spawn number.
    Events::Connection spawnConnection; ///< Left launcher subscription.
    Events::Connection plumConnection; ///< Right launcher subscription.
};
