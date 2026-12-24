/**
 * @file
 * @brief A numbered sandbox window with its own close control.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/UI/Button.hpp"
#include "../framework/UI/Window.hpp"

/**
 * @brief A disposable window that owns its close button and listener.
 * @ingroup sandbox
 */
class TestWindow : public UI::Window
{
public:
    /**
     * @brief Create a close button using the window's text resources.
     * @param options Numbered title, debug name, position and borrowed resources.
     */
    explicit TestWindow(Options options) : Window(options)
    {
        auto& button = content().createChild<UI::Button>({
            .name = "CloseButton",
            .bounds = {16, 16, content().bounds.w - 32, 36},
            .text = "Close Window",
            .engine = options.engine,
            .font = options.font
        });
        if (!valid() || !button.valid())
        {
            SDL_Log("Failed to create %s: %s", name.c_str(), SDL_GetError());
            return;
        }
        closeConnection = button.clicked.connect(this, &TestWindow::close);
    }

    /// @return True when the title, caption and listener are ready.
    bool ready() const { return closeConnection.connected(); }

private:
    /// Request removal from the close button's listener while allowing the release to bubble.
    void close(UI::Button&)
    {
        destroy();
    }

    /// Disconnects the close listener before the base widget releases its button.
    Events::Connection closeConnection;
};
