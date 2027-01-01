/**
 * @file
 * @brief A rectangular background with freely positioned children.
 * @ingroup ui
 */
#pragma once

#include "Theme.hpp"
#include "Widget.hpp"

// A panel draws a background. Child placement follows widget layout unless a container arranges it.
namespace UI
{
    /**
     * @brief A rectangular background with freely positioned children.
     * @ingroup ui
     */
    class Panel : public Widget
    {
    public:
        /// @param type Preserve Widget actions for panels and their registered descendants.
        static void reflect(Reflection::Builder<Panel>& type)
        {
            type.name("Panel");
            type.base<Widget>();
        }

        /// Initial geometry and fill for a panel.
        struct Options
        {
            /// Shared settings. Panel style supplies padding.
            WidgetOptions widget = {};
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            /// Replace the theme's panel style for this widget only.
            std::optional<PanelStyle> style = {};
            /// RGBA fill. Alpha affects the panel background alone.
            std::optional<SDL_Color> background = {};
        };

        /**
         * @brief Create a panel using the supplied fill and geometry.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial panel settings.
         */
        Panel(ThemeHandle selected, const Options& options)
            : Panel(selected, options.widget, options.layout, {.padding = options.style.value_or(selected->panel).padding},
                    options.background.value_or(options.style.value_or(selected->panel).background)) {}

        /// Current fill colour, with opacity from 0 (transparent) to 255 (opaque).
        SDL_Color background;

    protected:
        /**
         * @brief Forward a derived panel's own style and policies without applying panel defaults.
         * @param selected Effective subtree theme.
         * @param options Unmodified widget policies.
         * @param layout Layout requests forwarded from the concrete panel.
         * @param defaults Fallbacks from the concrete widget.
         * @param fill Initial background colour.
         */
        Panel(ThemeHandle selected, const WidgetOptions& options, const LayoutOptions& layout,
              WidgetDefaults defaults, SDL_Color fill)
            : Widget(std::move(selected), options, layout, defaults), background(fill) {}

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
