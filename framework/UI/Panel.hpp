/**
 * @file
 * @brief A rectangular background with freely positioned children.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"

namespace UI
{
    /**
     * @brief A rectangular background with freely positioned children.
     * @ingroup ui
     */
    class Panel : public Widget
    {
    public:
        /// Initial geometry and fill for a panel.
        struct Options
        {
            /// Optional diagnostic name copied into the widget.
            std::string_view name = {};
            /// Requested dimensions in canvas units. Dynamic axes ignore the corresponding value.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// Inset inside-aligned children. Manual and outside positions ignore these margins.
            Padding padding = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// RGBA fill. Alpha affects the panel background alone.
            SDL_Color background = {40, 50, 65, 255};
        };

        /**
         * @brief Create a panel using the supplied fill and geometry.
         * @param options Initial panel settings.
         */
        explicit Panel(Options options)
            : Widget(options.size, options.name, HitTestMode::Enabled,
                     options.allowDirectDestruction, options.position, options.sizing, options.padding, options.affectsParentSize),
              background(options.background) {}

        /// Current fill colour, with opacity from 0 (transparent) to 255 (opaque).
        SDL_Color background;

    private:
        /**
         * @brief Fill the panel with alpha blending and restore the previous blend mode.
         * @param renderer Borrowed renderer whose draw colour becomes the panel fill.
         * @param area Resolved panel rectangle in renderer coordinates.
         */
        void draw(SDL_Renderer* renderer, const SDL_FRect& area) const override
        {
            // Restore the caller's blend mode after drawing translucent backgrounds.
            SDL_BlendMode previousMode = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &previousMode);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, background.r, background.g, background.b, background.a);
            SDL_RenderFillRect(renderer, &area);
            SDL_SetRenderDrawBlendMode(renderer, previousMode);
        }
    };
}
