/**
 * @file
 * @brief Sandbox exercise for closing a window from its own button callback.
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
        SDL_Log("%s: created", name.c_str());
    }

    /// Report actual destruction, including windows still open at shutdown.
    ~TestWindow() override { SDL_Log("%s: destructor executed", name.c_str()); }

    /// @return True when the title, caption and listener are ready.
    bool ready() const { return closeConnection.connected(); }

private:
    void close(UI::Button&)
    {
        if (destroy())
            SDL_Log("%s: destruction requested", name.c_str());
    }

    void onPointerEventBubble(UI::PointerEvent& event) override
    {
        if (event.type == UI::PointerEventType::Up && isPendingDestruction())
            SDL_Log("%s: pointer up bubbled after the close callback", name.c_str());
    }

    Events::Connection closeConnection;
};
