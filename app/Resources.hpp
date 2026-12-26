/**
 * @file
 * @brief Sandbox asset definitions. Registration performs no SDL work.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Resources/ResourceCollection.hpp"
#include "../framework/Graphics/Font.hpp"
#include "../framework/Graphics/Texture.hpp"

/** @brief Resource groups managed by the app lifecycle.
 *  @ingroup sandbox
 */
namespace AppResources
{
    inline Framework::ResourceCollection core; ///< Owns assets shared throughout the sandbox.
}

/** @brief Stable references to the core collection's fonts. Borrow sizes between load and unload.
 *  @ingroup sandbox
 */
namespace AppFonts
{
    /// Proportional interface text.
    inline auto& regular = AppResources::core.create<Graphics::Font>("assets/fonts/Inter-Regular.ttf");
    /// Semibold window titles.
    inline auto& heading = AppResources::core.create<Graphics::Font>("assets/fonts/Inter-SemiBold.ttf", 17);
    /// Fixed-width text for diagnostics.
    inline auto& mono = AppResources::core.create<Graphics::Font>("assets/fonts/IBMPlexMono-Regular.ttf", 13);
}

/** @brief Images shared by sandbox sprites while the core collection is loaded.
 *  @ingroup sandbox
 */
namespace AppTextures
{
    /// White spark with transparent edges, suitable for tinting.
    inline auto& spark = AppResources::core.create<Graphics::Texture>("assets/particles/spark_2.png");
}
