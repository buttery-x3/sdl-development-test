#pragma once

#include "Widget.hpp"

namespace UI
{
    class Panel : public Widget
    {
    public:
        struct Options
        {
            SDL_FRect bounds;
            SDL_Color background = {40, 50, 65, 255};
        };

        explicit Panel(Options options)
            : Widget(options.bounds), background(options.background) {}

        SDL_Color background;

    private:
        void draw(SDL_Renderer* renderer, const SDL_FRect& area) const override
        {
            SDL_BlendMode previousMode = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &previousMode);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, background.r, background.g, background.b, background.a);
            SDL_RenderFillRect(renderer, &area);
            SDL_SetRenderDrawBlendMode(renderer, previousMode);
        }
    };
}
