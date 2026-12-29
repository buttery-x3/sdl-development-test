/**
 * @file
 * @brief Draw a world's visual representations through the shared SDL renderer.
 * @ingroup graphics
 */
#pragma once

#include "RenderScene2D.hpp"
#include "Shapes.hpp"
#include <ranges>

// Rendering follows the order cached by the scene, so each renderer can share the same world.
namespace Graphics
{
    /**
     * @brief Draw an ordered scene in the current SDL viewport's local coordinates.
     * @ingroup graphics
     * The caller controls clearing, UI overlays and presentation. Multiple renderers
     * can read the same scene without duplicating its order cache.
     */
    class Renderer2D
    {
    public:
        /**
         * @brief Find the frontmost visible and hit-testable visual without drawing or selecting it.
         * @param scene Live scene. Refresh its cached order if input arrives before PreRender.
         * @param point World coordinates, currently identical to coordinates within the SDL viewport.
         * @return Safe handle to the first hit, or an empty handle on a miss.
         * @note Sprite hits include transparent texels. A fully transparent tint disables hits.
         */
        Framework::ObjectHandle<Framework::Visual2D> hitTest(RenderScene2D& scene, SDL_FPoint point) const
        {
            scene.ensureDrawOrder();
            for (const auto& entry : std::views::reverse(scene.order))
            {
                if (!entry.visual->visible || !entry.visual->hitTestable)
                    continue;
                if (std::visit([point](const auto& data) { return containsPoint(data, point); }, entry.data))
                    return entry.visual->handle<Framework::Visual2D>();
            }
            return {};
        }

        /**
         * @brief Refresh stale ordering and draw visible entries from back to front.
         * @param scene Live scene borrowed for this pass on the application thread.
         * @param target Borrowed renderer owning the scene's textures.
         * @return False if any draw failed. Later entries are still attempted.
         */
        bool render(RenderScene2D& scene, SDL_Renderer* target = renderer()) const
        {
            scene.ensureDrawOrder();
            bool success = true;
            for (const auto& entry : scene.order)
            {
                if (!entry.visual->visible)
                    continue;
                if (!std::visit([target](const auto& data) { return drawPrimitive(data, target); }, entry.data))
                    success = false;
            }
            return success;
        }

        /**
         * @brief Outline one visual at its current transform, independent of scene ordering.
         * @param visual Borrowed visual. Visibility controls drawing, hitTestable only controls picking.
         * @param stroke Caller-selected outline appearance in renderer coordinates.
         * @param target Borrowed renderer, defaulting to the framework renderer.
         * @return True on success, including hidden, retired or empty visuals.
         */
        bool drawBounds(const Framework::Visual2D& visual, const Stroke& stroke,
                        SDL_Renderer* target = renderer()) const
        {
            if (!visual.visible || visual.isPendingDestruction())
                return true;
            return std::visit([&stroke, target](const auto& data) { return drawPrimitiveBounds(data, stroke, target); },
                              visual.renderData());
        }

    private:
        /**
         * @brief Outline the same rotated image rectangle used by sprite hit testing.
         * @param data Live transform and image settings, including the anchor.
         * @param stroke Outline appearance.
         * @param target Renderer with the same viewport as the scene.
         * @return True if drawn or the sprite has no visible extent.
         */
        static bool drawPrimitiveBounds(const SpriteRenderData& data, const Stroke& stroke, SDL_Renderer* target)
        {
            const auto& image = *data.appearance;
            const auto& transform = *data.transform;
            if (!image.texture || !image.colour.a || transform.scale.x <= 0 || transform.scale.y <= 0)
                return true;

            const auto corners = image.worldCorners(transform);
            return Graphics::draw(Polyline{.points = corners, .stroke = stroke, .closed = true}, target);
        }

        /**
         * @brief Undo sprite placement and test the unscaled, anchor-relative texture rectangle.
         * @param data Borrowed sprite inputs shared with the drawing pass.
         * @param point World point to test.
         * @return True inside the image, including the top and left edges and excluding bottom and right.
         */
        static bool containsPoint(const SpriteRenderData& data, SDL_FPoint point)
        {
            const auto& image = *data.appearance;
            const auto& transform = *data.transform;
            if (!image.texture || !image.colour.a || transform.scale.x <= 0 || transform.scale.y <= 0)
                return false;

            const auto local = transform.worldToLocal(point);
            const auto area = image.localBounds();
            return local && local->x >= area.x && local->x < area.x + area.w &&
                            local->y >= area.y && local->y < area.y + area.h;
        }

        /**
         * @brief Forward live sprite data to the existing immediate drawing implementation.
         * @param data Cached references to the owning object's members.
         * @param target Renderer owning the texture.
         * @return Whether the sprite drew successfully.
         */
        static bool drawPrimitive(const SpriteRenderData& data, SDL_Renderer* target)
        {
            return Graphics::draw(*data.transform, *data.appearance, target);
        }
    };
}
