/**
 * @file
 * @brief Draw a world's visual representations through the shared SDL renderer.
 * @ingroup graphics
 */
#pragma once

#include "RenderScene2D.hpp"

namespace Graphics
{
    /**
     * @brief Draw an ordered scene using world coordinates directly as renderer coordinates.
     * @ingroup graphics
     * The caller controls clearing, UI overlays and presentation. Multiple renderers
     * can read the same scene without duplicating its order cache.
     */
    class Renderer2D
    {
    public:
        /**
         * @brief Refresh stale ordering and draw visible entries from back to front.
         * @param scene Live scene borrowed for this pass on the application thread.
         * @return False if any draw failed. Later entries are still attempted.
         */
        bool render(RenderScene2D& scene) const
        {
            scene.ensureDrawOrder();
            bool success = true;
            for (const auto& entry : scene.order)
            {
                if (!entry.visual->visible)
                    continue;
                if (!std::visit([](const auto& data) { return drawPrimitive(data); }, entry.data))
                    success = false;
            }
            return success;
        }

    private:
        /**
         * @brief Forward live sprite data to the existing immediate drawing implementation.
         * @param data Cached references to the owning object's members.
         * @return Whether the sprite drew successfully.
         */
        static bool drawPrimitive(const SpriteRenderData& data)
        {
            return Graphics::draw(*data.transform, *data.appearance);
        }
    };
}
