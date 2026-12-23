#pragma once

#include "Widget.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <memory>

namespace UI
{
    class Label : public Widget
    {
    public:
        struct Options
        {
            SDL_FRect bounds;
            TTF_TextEngine* engine;
            TTF_Font* font;
            const char* text;
        };

        explicit Label(Options options)
            : Widget(options.bounds),
              text(TTF_CreateText(options.engine, options.font, options.text, 0), TTF_DestroyText) {}

        bool valid() const { return text != nullptr; }

        bool setText(const char* value)
        {
            return text && TTF_SetTextString(text.get(), value, 0);
        }

    private:
        // SDL_ttf draws through the renderer attached to the text engine.
        void draw(SDL_Renderer*, const SDL_FRect& area) const override
        {
            if (text && !TTF_DrawRendererText(text.get(), area.x, area.y))
                SDL_Log("Text drawing failed: %s", SDL_GetError());
        }

        std::unique_ptr<TTF_Text, decltype(&TTF_DestroyText)> text;
    };
}
