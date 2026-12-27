/**
 * @file
 * @brief A rectangular background with freely positioned children.
 * @ingroup ui
 */
#pragma once

#include "Theme.hpp"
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
            /// Requested dimensions in canvas units for fixed axes only.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Choose fixed, dynamic or stretch sizing and limits independently per axis.
            Sizing sizing = {};
            /// Replace the inherited theme for this widget and its descendants.
            std::optional<Theme> theme = {};
            /// Replace the theme's panel style for this widget only.
            std::optional<PanelStyle> style = {};
            /// Override the style's insets for inside-aligned children.
            std::optional<Padding> padding = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Ways to acquire keyboard focus. Explicit focus is allowed for every policy except None.
            FocusPolicy focusPolicy = FocusPolicy::None;
            /// RGBA fill. Alpha affects the panel background alone.
            std::optional<SDL_Color> background = {};
        };

        /**
         * @brief Create a panel using the supplied fill and geometry.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial panel settings.
         */
        Panel(ThemeHandle selected, const Options& options)
            : Widget(selected, options.size, options.name, HitTestMode::Enabled,
                     options.allowDirectDestruction, options.position, options.sizing,
                     options.padding.value_or(options.style.value_or(selected->panel).padding), options.affectsParentSize, options.focusPolicy),
              background(options.background.value_or(options.style.value_or(selected->panel).background)) {}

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
