/**
 * @file
 * @brief Persistent controls for the sandbox.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/UI/Button.hpp"
#include "../framework/UI/Container.hpp"
#include "../framework/UI/Window.hpp"
#include "Resources.hpp"

/**
 * @brief Owns the sandbox controls and asks App to create additional windows.
 * @ingroup sandbox
 */
class SandboxWindow : public UI::Window
{
public:
    /**
     * @brief Create a padded column and connect its spawn button.
     * @param options Window geometry, title and borrowed text resources.
     */
    explicit SandboxWindow(Options options) : Window(options)
    {
        auto& column = content().createChild<UI::Container>({
            .name = "Controls",
            .size = {size.width, 0},
            .sizing = {.height = UI::SizeMode::Dynamic},
            .padding = UI::padding(16),
            .allowDirectDestruction = false
        });
        auto& button = column.createChild<UI::Button>({
            .name = "SpawnButton",
            .size = {column.size.width - column.padding.extent().width, 36},
            .allowDirectDestruction = false,
            .text = "Spawn Window",
            .engine = options.engine,
            .font = AppFonts::regular(15),
            .style = {
                .normal = {33, 98, 170, 255},
                .hovered = {38, 119, 201, 255},
                .pressed = {19, 65, 120, 255}
            }
        });
        if (!valid() || !button.valid())
        {
            SDL_Log("Failed to create sandbox controls: %s", SDL_GetError());
            return;
        }
        buttonConnection = button.clicked.connect(this, &SandboxWindow::requestWindow);
    }

    /// Emitted once per activation. App chooses the new window's type and position.
    Events::Signal<> spawnWindowRequested;

    /// @return True once the title, button and listener are ready.
    bool ready() const { return buttonConnection.connected(); }

private:
    /// Forward the request without exposing the button to application code.
    void requestWindow(UI::Button&) { spawnWindowRequested.emit(); }

    /// Disconnects the button before the window releases its children.
    Events::Connection buttonConnection;
};
