#pragma once

#include "Label.hpp"
#include "Panel.hpp"

namespace UI
{
    class Window : public Panel
    {
    public:
        struct Options
        {
            SDL_FRect bounds;
            const char* title;
            TTF_TextEngine* engine;
            TTF_Font* font;
        };

        explicit Window(Options options)
            : Panel({.bounds = options.bounds}),
              titleBar(createChild<Panel>({
                  .bounds = {0, 0, bounds.w, titleHeight},
                  .background = {39, 66, 106, 255}
              })),
              titleLabel(titleBar.createChild<Label>({
                  .bounds = {16, 8, bounds.w - 32, titleHeight - 16},
                  .engine = options.engine,
                  .font = options.font,
                  .text = options.title
              })),
              contentPanel(createChild<Panel>({
                  .bounds = {0, titleHeight, bounds.w, bounds.h - titleHeight},
                  .background = {0, 0, 0, 0}
              })) {}

        Panel& content() { return contentPanel; }
        bool valid() const { return titleLabel.valid(); }

    private:
        static constexpr float titleHeight = 42;
        Panel& titleBar;
        Label& titleLabel;
        Panel& contentPanel;
    };
}
