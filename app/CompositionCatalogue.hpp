/**
 * @file
 * @brief Object choices and initial settings offered by the composition editor.
 * @ingroup sandbox
 */
#pragma once

#include "Resources.hpp"
#include "../framework/World/ObjectCatalogue.hpp"
#include "../framework/World/Sprite.hpp"

/** @brief Application defaults shared by creation tools and their editable drafts.
 * @ingroup sandbox
 */
namespace Composition
{
    using Catalogue = Framework::ObjectCatalogue<Framework::World2D>; ///< Ordered choices for this app.
    using Draft = Framework::ObjectDraft<Framework::World2D>; ///< One editable configuration.
    using ObjectType = Framework::ObjectType<Framework::World2D>; ///< A catalogue choice and its factory.

    /**
     * @brief Start new sprites at world origin regardless of the viewport size.
     * @ingroup sandbox
     * @pre Load the core assets before building the catalogue.
     * @return Choices whose defaults borrow the spark texture until resource unload.
     */
    inline Catalogue createCatalogue()
    {
        Catalogue catalogue;
        catalogue.add<Framework::Sprite>({
            .object = {.name = "New Sprite"},
            .transform = {.position = {0, 0}, .scale = {3, 3}},
            .appearance = {.texture = AppTextures::spark()}
        });
        return catalogue;
    }
}
