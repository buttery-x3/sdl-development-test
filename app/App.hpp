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
#include "../framework/Scheduling/Scheduler.hpp"
#include "../framework/UI/Button.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Container.hpp"
#include "../framework/UI/Window.hpp"
#include "TestWindow.hpp"
#include <memory>
#include <string>
#include <vector>

/** @defgroup sandbox Toaster Sandbox
 *  @brief Example application using the framework.
 */

/**
 * @brief Exercises nested UI layout, frame diagnostics and mouse dragging.
 * @ingroup sandbox
 */
class App : public Framework::Application
{
public:
    /**
     * @brief Choose the sandbox display settings before graphics startup.
     * @return Window title, initial size, VSync preference and clear colour.
     */
    Framework::AppConfig configure() const override
    {
        return {
            .title = title,
            .width = 800,
            .height = 600,
            .vsync = true,
            .clearColor = {20, 25, 35, 255}
        };
    }

    /**
     * @brief Load the sandbox font and build the sample window hierarchy.
     * @return True on success. On failure the host calls shutdown() to release partial state.
     */
    bool init() override
    {
        std::string fontPath = "assets/fonts/IBMPlexMono-Regular.ttf";

        // Resolve assets relative to the executable, even when launched from another folder.
        if (const char* basePath = SDL_GetBasePath())
            fontPath.insert(0, basePath);

        font = TTF_OpenFont(fontPath.c_str(), 20);
        if (!font)
        {
            SDL_Log("Failed to open %s: %s", fontPath.c_str(), SDL_GetError());
            return false;
        }

        canvas = std::make_unique<UI::Canvas>();
        canvas->origin = {0, 0};
        auto& sampleWindow = canvas->create<UI::Window>({
            .name = "ToasterSandbox",
            .bounds = {24, 24, 260, 236},
            .allowDirectDestruction = false,
            .title = title,
            .engine = Graphics::textEngine(),
            .font = font
        });
        if (!sampleWindow.valid())
        {
            SDL_Log("Window title creation failed: %s", SDL_GetError());
            return false;
        }

        sandboxWindow = &sampleWindow;
        auto& content = sampleWindow.content();
        // The content panel already accounts for the title bar. Padding belongs to the column.
        auto& column = content.createChild<UI::Container>({
            .name = "Column",
            .bounds = {0, 0, content.bounds.w, content.bounds.h},
            .allowDirectDestruction = false,
            .direction = UI::Direction::Vertical,
            .padding = 16,
            .spacing = 8
        });

        auto& sampleLabel = column.createChild<UI::Label>({
            .name = "Digits",
            .bounds = {0, 0, 228, 26},
            .engine = Graphics::textEngine(),
            .font = font,
            .text = "0123456789 : ."
        });
        if (!sampleLabel.valid())
        {
            SDL_Log("Label creation failed: %s", SDL_GetError());
            return false;
        }

        auto& button = column.createChild<UI::Button>({
            .name = "SpawnButton",
            .bounds = {0, 0, 228, 28},
            .allowDirectDestruction = false,
            .text = "Spawn Window",
            .engine = Graphics::textEngine(),
            .font = font,
            .style = {
                .normal = {33, 98, 170, 255},
                .hovered = {38, 119, 201, 255},
                .pressed = {19, 65, 120, 255}
            }
        });
        if (!button.valid())
        {
            SDL_Log("Button caption creation failed: %s", SDL_GetError());
            return false;
        }
        testButton = &button;
        pointerConnections.push_back(button.clicked.connect(this, &App::spawnWindow));

        traceAncestor(sampleWindow);
        traceAncestor(content);
        traceAncestor(column);
        pointerConnections.push_back(button.pointer().down.connect([](UI::PointerEvent& event) {
            SDL_Log("Target  SpawnButton listener A");
            if (event.button == SDL_BUTTON_RIGHT)
            {
                SDL_Log("        stopPropagation");
                event.stopPropagation();
            }
            else if (event.button == SDL_BUTTON_MIDDLE)
            {
                SDL_Log("        stopImmediatePropagation");
                event.stopImmediatePropagation();
            }
        }));
        pointerConnections.push_back(button.pointer().down.connect([](UI::PointerEvent&) {
            SDL_Log("Target  SpawnButton listener B");
        }));
        SDL_Log("SpawnButton: left = spawn, D = toggle enabled, right = stop propagation, middle = stop immediately");

        auto& row = column.createChild<UI::Container>({
            .name = "Row",
            .bounds = {0, 0, 228, 56},
            .direction = UI::Direction::Horizontal,
            .spacing = 12
        });

        // Three 68-unit panels and two 12-unit gaps fill the 228-unit row.
        for (int i = 0; i < 3; ++i)
        {
            row.createChild<UI::Panel>({
                .name = "Turquoise" + std::to_string(i + 1),
                .bounds = {0, 0, 68, 56},
                .background = {84, 209, 195, 255}
            });
        }

        // This strip keeps its layout slot but draws above both Medium windows.
        auto& strip = column.createChild<UI::Panel>({
            .name = "GoldStrip",
            .bounds = {0, 0, 228, 28},
            .background = {255, 196, 78, 255}
        });
        strip.setStrata(UI::Strata::High);

        auto& layersWindow = canvas->create<UI::Window>({
            .name = "LayerTest",
            .bounds = {236, 92, 340, 150},
            .title = "Layer test",
            .engine = Graphics::textEngine(),
            .font = font
        });

        // Even though the shadow belongs to the second window, it draws behind both.
        auto& shadow = layersWindow.createChild<UI::Panel>({
            .name = "Shadow",
            .bounds = {8, 8, layersWindow.bounds.w, layersWindow.bounds.h},
            .background = {0, 0, 0, 150}
        });
        shadow.setStrata(UI::Strata::Low);
        shadow.setHitTestMode(UI::HitTestMode::Disabled);

        auto& instructions = layersWindow.content().createChild<UI::Label>({
            .name = "Instructions",
            .bounds = {96, 16, 228, 76},
            .engine = Graphics::textEngine(),
            .font = font,
            .text = "1  Raise sandbox\n2  Raise layer test"
        });
        if (!layersWindow.valid() || !instructions.valid())
        {
            SDL_Log("Layer test text creation failed: %s", SDL_GetError());
            return false;
        }

        timingTask = Scheduling::registerTask(
            {.name = "Frame statistics", .phase = Scheduling::Phase::PostUpdate},
            this, &App::logTiming);

        // Both requests target the same first frame. Only one should run.
        timingTask.request();
        if (!timingTask.request())
            SDL_Log("Scheduler: duplicate timing request coalesced");

        {
            auto temporary = Scheduling::registerTask(
                {.name = "Temporary probe", .phase = Scheduling::Phase::PostUpdate},
                this, &App::unexpectedCallback);
            temporary.request();
        }
        SDL_Log("Scheduler: temporary registration released before PostUpdate");
        demoSignals();
        return true;
    }

    /**
     * @brief Route pointer input, toggle the button with D and switch window order with 1 and 2.
     * @param event Borrowed SDL event forwarded by the host.
     */
    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
        {
            if (event.key.key == SDLK_1)
                canvas->bringToFront(*sandboxWindow);
            else if (event.key.key == SDLK_2)
                canvas->sendToBack(*sandboxWindow);
            else if (event.key.key == SDLK_D)
            {
                testButton->setEnabled(!testButton->isEnabled());
                SDL_Log("SpawnButton: %s", testButton->isEnabled() ? "enabled" : "disabled");
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        {
            const SDL_FPoint mouse = {event.button.x, event.button.y};
            if (auto* target = canvas->pointerDown(mouse, event.button.button, event.button.clicks))
                SDL_Log("Hit: %s", target->debugPath().c_str());
            else
                SDL_Log("Hit: None");

            if (event.button.button == SDL_BUTTON_LEFT && SDL_PointInRectFloat(&mouse, &rectangle))
            {
                dragging = true;
                // Preserve the point where the pointer grabbed the square.
                grabOffset = {mouse.x - rectangle.x, mouse.y - rectangle.y};
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION)
        {
            canvas->pointerMove({event.motion.x, event.motion.y});
            if (dragging)
            {
                rectangle.x = event.motion.x - grabOffset.x;
                rectangle.y = event.motion.y - grabOffset.y;
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
        {
            canvas->pointerUp({event.button.x, event.button.y}, event.button.button, event.button.clicks);
            if (event.button.button == SDL_BUTTON_LEFT)
                dragging = false;
        }
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
            canvas->pointerLeave();
        else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_HIDDEN)
        {
            canvas->cancelPointer();
            dragging = false;
        }
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_ENTER ||
                 (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED && SDL_GetMouseFocus() == Graphics::window()))
        {
            SDL_FPoint mouse;
            SDL_GetMouseState(&mouse.x, &mouse.y);
            canvas->pointerMove(mouse);
        }
    }

    /// Request a fresh timing report once per completed FPS sample.
    void update() override
    {
		//test to see canvas moving with time
		//canvas->origin.x += 50.0f * EngineTime::deltaTime();
        
		if (EngineTime::fpsUpdated())
            timingTask.request();
    }

    /// Draw the canvas first, then draw the square directly in renderer coordinates.
    void render() override
    {
        SDL_Renderer* renderer = Graphics::renderer();
        canvas->render(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 150, 50, 255);
        SDL_RenderFillRect(renderer, &rectangle);
    }

    /// Destroy the canvas and its widget tree before releasing the font borrowed by labels.
    void shutdown() override
    {
        timingTask.reset();
        pointerConnections.clear();
        testButton = nullptr;
        sandboxWindow = nullptr;
        canvas.reset();
        if (font)
            TTF_CloseFont(font);
        font = nullptr;
    }

private:
    /**
     * @brief Create a numbered window in the sandbox cascade on button activation.
     * The canvas owns the new window. Failed setup schedules removal at EndFrame.
     */
    void spawnWindow(UI::Button&)
    {
        // Repeat the cascade so each new close button stays inside the sandbox.
        const float offset = 28.0f * (windowCount % 5);
        const auto titleText = "Test Window " + std::to_string(++windowCount);
        auto& window = canvas->create<TestWindow>({
            .name = titleText,
            .bounds = {268 + offset, 360 + offset, 240, 110},
            .title = titleText.c_str(),
            .engine = Graphics::textEngine(),
            .font = font
        });
        if (!window.ready())
            window.destroy();
    }

    /**
     * @brief Log descendant presses during both capture and bubbling.
     * @param widget Ancestor whose listeners are retained in pointerConnections.
     */
    void traceAncestor(UI::Widget& widget)
    {
        auto trace = [](UI::PointerEvent& event) {
            if (event.type != UI::PointerEventType::Down)
                return;
            const auto phase = event.phase() == UI::EventPhase::Capture ? "Capture" : "Bubble ";
            SDL_Log("%s %s (target %s)", phase, event.currentTarget()->name.c_str(),
                    event.target->name.c_str());
        };
        pointerConnections.push_back(widget.pointer().capture.connect(trace));
        pointerConnections.push_back(widget.pointer().bubble.connect(trace));
    }

    /// Demonstrate registration order, scope exit and cancellation during startup.
    void demoSignals()
    {
        Events::Signal<int> healthChanged;
        auto display = healthChanged.connect(this, &App::showHealth);
        {
            auto preview = healthChanged.connect([](int health) {
                SDL_Log("Signal: preview shows %d", health);
            });
            healthChanged.emit(75);
        }

        SDL_Log("Signal: preview left scope");
        healthChanged.emit(50);

        Events::Connection pending;
        auto cancel = healthChanged.connect([&pending](int) {
            SDL_Log("Signal: cancelling the next listener before its turn");
            pending.disconnect();
        });
        pending = healthChanged.connect([](int) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cancelled listener ran unexpectedly");
        });
        healthChanged.emit(25);
    }

    /**
     * @brief Log a value from the startup signal demonstration.
     * @param health Sample health value sent to the connected listeners.
     */
    void showHealth(int health)
    {
        SDL_Log("Signal: health changed to %d", health);
    }

    /// Print the most recent frame interval, FPS sample and runtime during PostUpdate.
    void logTiming()
    {
        SDL_Log("PostUpdate | Delta: %.2f ms | FPS: %.2f | Runtime: %.2f s",
                EngineTime::deltaTime() * 1000.0, EngineTime::fps(), EngineTime::runtime());
    }

    /// Report a scheduler regression if a cancelled startup task executes.
    void unexpectedCallback()
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cancelled task ran unexpectedly");
    }

    Scheduling::TaskRegistration timingTask; ///< Retains the PostUpdate logger until shutdown.
    static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
    TTF_Font* font = nullptr; ///< App-owned font closed after the canvas releases all labels.
    std::unique_ptr<UI::Canvas> canvas; ///< Owns the persistent UI and disposable test windows.
    unsigned windowCount = 0; ///< Running spawn number, including windows already closed.
    std::vector<Events::Connection> pointerConnections; ///< Persistent sandbox listeners cleared before canvas teardown.
    UI::Window* sandboxWindow = nullptr; ///< Borrowed persistent window for the stacking shortcuts.
    UI::Button* testButton = nullptr; ///< Borrowed spawn button toggled by the D shortcut.
    SDL_FRect rectangle = {350, 250, 100, 100}; ///< Orange square in renderer coordinates outside the widget tree.
    bool dragging = false; ///< True during a left-button drag of the orange square.
    SDL_FPoint grabOffset = {}; ///< Pointer displacement from the square's top-left corner at press time.
};
