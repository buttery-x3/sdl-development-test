/**
 * @file
 * @brief Independent 2D widget trees with their own drawing origins.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"

namespace UI
{
    /**
     * @brief Owns a widget tree and places it on the current render target.
     * @ingroup ui
     *
     * Each canvas has an invisible root at local (0, 0). Moving the canvas
     * changes where the tree draws while preserving widget coordinates.
     *
     * @code
     * UI::Canvas canvas;
     * canvas.origin = {20, 20};
     * auto& panel = canvas.create<UI::Panel>({.bounds = {10, 5, 100, 50}});
     * canvas.render(renderer); // Panel draws at (30, 25).
     * @endcode
     */
    class Canvas
    {
    public:
        /// Renderer position corresponding to canvas coordinates (0, 0).
        SDL_FPoint origin = {};

        /**
         * @brief Add a top-level widget to this canvas in drawing order.
         * @tparam T Widget subclass with an Options type.
         * @param options Initial settings with bounds relative to the canvas origin.
         * @return A borrowed reference valid for the lifetime of the canvas.
         */
        template<typename T>
        T& create(typename T::Options options)
        {
            return root.createChild<T>(options);
        }

        /**
         * @brief Lay out and draw the entire tree at the current origin.
         * @param renderer Borrowed SDL renderer shared with any label text engines.
         */
        void render(SDL_Renderer* renderer)
        {
            root.render(renderer, origin);
        }

    private:
        // Reuse Widget's child ownership and traversal without drawing a background.
        class Root : public Widget
        {
        public:
            Root() : Widget({0, 0, 0, 0}) {}

        private:
            void draw(SDL_Renderer*, const SDL_FRect&) const override {}
        };

        Root root;
    };
}
