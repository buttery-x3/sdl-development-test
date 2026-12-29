/**
 * @file
 * @brief Reusable indexed triangles in renderer coordinates.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include <limits>
#include <vector>

// Build triangles once and reuse them across draws while their positions and colours stay fixed.
namespace Graphics
{
    /**
     * @brief Owns CPU-side triangles. Rebuild when positions or colours change.
     * @ingroup graphics
     */
    struct Geometry
    {
        std::vector<SDL_Vertex> vertices; ///< Positions and straight RGBA colours. Texture coordinates are unused.
        std::vector<int> indices; ///< Each group of three indexes one triangle in vertices.

        /// Discard the current mesh and retain both buffers for the next build.
        void clear()
        {
            vertices.clear();
            indices.clear();
        }
    };

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Submit untextured triangles on the main thread using the current viewport and clip.
     * @param geometry Borrowed for this call. No indices means nothing to draw.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False on invalid geometry or SDL failure. Check SDL_GetError() for details.
     * @note Vertex colours supply the alpha. Restore the prior blend mode even if submission fails.
     */
    inline bool draw(const Geometry& geometry, SDL_Renderer* target = renderer())
    {
        if (geometry.indices.empty())
            return true;
        if (geometry.vertices.empty() || geometry.indices.size() % 3 != 0 ||
            geometry.vertices.size() > std::numeric_limits<int>::max() ||
            geometry.indices.size() > std::numeric_limits<int>::max())
            return SDL_SetError("Geometry requires vertices and complete triangles within SDL count limits");

        SDL_BlendMode previous;
        if (!SDL_GetRenderDrawBlendMode(target, &previous))
            return false;

        const bool drawn = SDL_SetRenderDrawBlendMode(target, SDL_BLENDMODE_BLEND) &&
                           SDL_RenderGeometry(target, nullptr,
                                              geometry.vertices.data(), static_cast<int>(geometry.vertices.size()),
                                              geometry.indices.data(), static_cast<int>(geometry.indices.size()));
        const bool restored = SDL_SetRenderDrawBlendMode(target, previous);
        return drawn && restored;
    }

    /** @} */
}
