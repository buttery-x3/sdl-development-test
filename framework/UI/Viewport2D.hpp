/**
 * @file
 * @brief Display a borrowed 2D world inside a widget.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../World/World2D.hpp"
#include "../Graphics/Renderer2D.hpp"
#include <cmath>

// The viewport borrows its world and maps canvas positions into the coordinates used for drawing.
namespace UI
{
    /**
     * @brief Render one world unit per layout unit, with world (0, 0) at the viewport's top left.
     * @ingroup ui
     * The world and renderer must outlive this widget. No scene is cleared or presented here.
     * World drawing and the overlay are clipped together. Child widgets still follow normal canvas rules.
     * Use createWindow() for movable windows constrained to this viewport. Their order is
     * local to this viewport, while explicit strata still apply across the entire canvas.
     * Call Canvas::layout() before querying coordinates after layout changes. Screen positions are
     * renderer coordinates as supplied to Canvas, including its origin, not desktop coordinates.
     * @code
     * auto& view = canvas.create<UI::Viewport2D>({
     *     .layout = {
     *         .size = {.width = UI::Dimension::fixed(320), .height = UI::Dimension::fixed(180)},
     *         .position = UI::Position::manual({.x = 100, .y = 60})
     *     },
     *     .world = world, .renderer = renderer
     * });
     * canvas.layout();
     * auto centre = view.worldToScreen({160, 90});
     * auto& tools = view.createWindow<UI::Window>({.title = {.value = "Tools"}});
     * tools.setStrata(UI::Strata::Medium);
     * @endcode
     */
    class Viewport2D : public Widget
    {
    public:
        using Widget::createWindow;

        /// Standard widget layout and the two required borrowed scene services.
        struct Options
        {
            /// Shared settings. Padding affects children only. The world fills the widget.
            WidgetOptions widget = {};
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            Framework::World2D& world; ///< Borrowed scene owner.
            Graphics::Renderer2D& renderer; ///< Borrowed world renderer.
        };

        /**
         * @brief Attach a view without taking ownership of the scene or its renderer.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Placement, layout and required scene references.
         */
        Viewport2D(const WidgetContext& context, const Options& options)
            : Viewport2D(context, options, {}) {}

    protected:
        /**
         * @brief Supply application-specific defaults while retaining caller overrides.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Layout and borrowed scene services.
         * @param defaults Policies for the derived view.
         */
        Viewport2D(const WidgetContext& context, const Options& options, WidgetDefaults defaults)
            : Widget(context, options.widget, options.layout, defaults),
              world(options.world), renderer(options.renderer) {}

    public:
        /**
         * @brief Use the same whole-unit edges for rendering and input, rounded inward like Canvas.
         * @return Unclipped rectangle in renderer coordinates. Clipping never shifts world (0, 0).
         */
        SDL_Rect screenBounds() const
        {
            const auto area = canvasBounds();
            const auto origin = canvasOrigin();
            const float x = origin.x + area.x;
            const float y = origin.y + area.y;
            const int left = static_cast<int>(std::ceil(x));
            const int top = static_cast<int>(std::ceil(y));
            return {left, top, std::max(0, static_cast<int>(std::floor(x + area.w)) - left),
                               std::max(0, static_cast<int>(std::floor(y + area.h)) - top)};
        }

        /**
         * @brief Convert renderer coordinates without clamping captured motion.
         * @param point Position including the canvas origin.
         * @return World position, possibly outside the view.
         */
        SDL_FPoint screenToWorld(SDL_FPoint point) const
        {
            const auto bounds = screenBounds();
            return {point.x - bounds.x, point.y - bounds.y};
        }

        /**
         * @brief Project a world point into the canvas renderer.
         * @param point World position.
         * @return Renderer position including canvas and ancestor offsets.
         */
        SDL_FPoint worldToScreen(SDL_FPoint point) const
        {
            const auto bounds = screenBounds();
            return {point.x + bounds.x, point.y + bounds.y};
        }

        /**
         * @brief Convert a widget-local pointer, including any fractional layout adjustment.
         * @param point PointerEvent::localPosition() when this widget receives the event.
         * @return Unclamped world position.
         */
        SDL_FPoint localToWorld(SDL_FPoint point) const
        {
            const auto area = canvasBounds();
            const auto origin = canvasOrigin();
            return screenToWorld({origin.x + area.x + point.x, origin.y + area.y + point.y});
        }

        /**
         * @brief Pick a visual within this widget. Canvas routing handles occluding widgets and canvas clipping.
         * @param local Widget-local position, normally event.localPosition().
         * @return Frontmost eligible visual, or an empty handle outside the view or on a miss.
         */
        Framework::ObjectHandle<Framework::Visual2D> hitTestWorld(SDL_FPoint local) const
        {
            const auto point = localToWorld(local);
            const auto bounds = screenBounds();
            if (!isVisible() || isPendingDestruction() || point.x < 0 || point.y < 0 || point.x >= bounds.w || point.y >= bounds.h)
                return {};
            return renderer.hitTest(world.renderScene(), point);
        }

    protected:
        Framework::World2D& world; ///< Borrowed world, shared by any number of views.
        Graphics::Renderer2D& renderer; ///< Scene renderer available for overlay drawing.

        /**
         * @brief Draw optional application overlays after the world, inside the same clipped viewport.
         * @param target Borrowed SDL renderer using world coordinates. Leave its render target unchanged.
         */
        virtual void renderOverlay(SDL_Renderer* target) const { (void)target; }

        /**
         * @brief Exclude fractional edge strips discarded by SDL viewport rounding.
         * @param point Canvas-local position.
         * @return True inside the rendered rectangle, excluding right and bottom edges.
         */
        bool containsPoint(SDL_FPoint point) const override
        {
            const auto origin = canvasOrigin();
            const auto bounds = screenBounds();
            const float x = origin.x + point.x;
            const float y = origin.y + point.y;
            return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.w && y < bounds.y + bounds.h;
        }

    private:
        /**
         * @brief Temporarily shift the SDL drawing origin and translate the inherited clip.
         * @param target Canvas renderer owning the scene textures.
         * @param area Widget rectangle. screenBounds() snaps this layout identically for pointer input.
         */
        void draw(SDL_Renderer* target, const SDL_FRect& area) const final
        {
            if (area.w <= 0 || area.h <= 0)
                return;

            const bool explicitView = SDL_RenderViewportSet(target);
            const bool clipped = SDL_RenderClipEnabled(target);
            SDL_Rect previous{}, previousClip{};
            if (!SDL_GetRenderViewport(target, &previous) ||
                (clipped && !SDL_GetRenderClipRect(target, &previousClip)))
            {
                SDL_Log("Reading viewport state failed: %s", SDL_GetError());
                return;
            }

            // SDL viewport positions are target-relative, but clip rectangles are viewport-relative.
            const SDL_Rect bounds = screenBounds();
            const SDL_Rect parent{0, 0, previous.w, previous.h};
            SDL_Rect visible{};
            if (!SDL_GetRectIntersection(&bounds, &parent, &visible))
                return;
            if (clipped)
            {
                const auto withinParent = visible;
                if (!SDL_GetRectIntersection(&withinParent, &previousClip, &visible))
                    return;
            }
            const SDL_Rect view{previous.x + bounds.x, previous.y + bounds.y, bounds.w, bounds.h};
            visible.x -= bounds.x;
            visible.y -= bounds.y;
            if (!SDL_SetRenderViewport(target, &view))
            {
                SDL_Log("Setting viewport failed: %s", SDL_GetError());
                return;
            }
            if (SDL_SetRenderClipRect(target, &visible) && renderer.render(world.renderScene(), target))
                renderOverlay(target);
            else
                SDL_Log("Drawing viewport failed: %s", SDL_GetError());

            const bool viewRestored = SDL_SetRenderViewport(target, explicitView ? &previous : nullptr);
            const bool clipRestored = SDL_SetRenderClipRect(target, clipped ? &previousClip : nullptr);
            if (!viewRestored || !clipRestored)
                SDL_Log("Restoring viewport state failed: %s", SDL_GetError());
        }
    };
}
