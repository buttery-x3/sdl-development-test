/**
 * @file
 * @brief Sandbox asset definitions. Registration performs no SDL work.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Resources/ResourceCollection.hpp"
#include "../framework/Graphics/Font.hpp"
#include "../framework/Graphics/Texture.hpp"

// Sandbox asset definitions. Registration performs no SDL work.
namespace Editor
{
    /** @brief Resource groups managed by the app lifecycle.
     *  @ingroup sandbox
     */
    namespace Resources
    {
        inline Framework::ResourceCollection core; ///< Retains assets shared throughout the sandbox.
    }

    /** @brief Stable references to the core collection's fonts. Borrow sizes between load and unload.
     *  @ingroup sandbox
     */
    namespace Fonts
    {
        /**
         * @brief Borrow cached variants from a face retained by the editor.
         * @ingroup sandbox
         */
        struct Face
        {
            const Framework::ResourceRef<Graphics::Font>& font; ///< Stable core preload entry.

            /// @param size Positive point size.
            /// @return Shared plain variant until core unload, or null on failure.
            TTF_Font* operator()(float size) const { return (*this)(Graphics::FontOptions{.size = size}); }

            /// @param options Size and style settings for this request.
            /// @return Shared variant until core unload, or null on failure.
            TTF_Font* operator()(Graphics::FontOptions options) const
            {
                if (auto* loaded = font.get())
                    return (*loaded)(options);
                SDL_SetError("Load the editor fonts before requesting a variant");
                return nullptr;
            }
        };

        /// Proportional interface text.
        inline const Face regular{Resources::core.add<Graphics::Font>("fonts/Inter-Regular.ttf")};
        /// Semibold window titles.
        inline const Face heading{Resources::core.add<Graphics::Font>("fonts/Inter-SemiBold.ttf")};
        /// Fixed-width text for diagnostics.
        inline const Face mono{Resources::core.add<Graphics::Font>("fonts/IBMPlexMono-Regular.ttf")};
    }

    /** @brief Named defaults copied into sprite drafts as inactive IDs.
     *  @ingroup sandbox
     */
    namespace Textures
    {
        /// Preload the editor's default image. Each live sprite retains its own claim.
        inline const auto& spark = Resources::core.add<Graphics::Texture>("particles/spark_2.png");
    }
}
