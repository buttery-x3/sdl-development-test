/**
 * @file
 * @brief Object choices and initial settings offered by the scene editor.
 * @ingroup app_world
 */
#pragma once

#include "../Resources.hpp"
#include "../../framework/World/ObjectCatalogue.hpp"
#include "../../framework/World/Sprite.hpp"

/**
 * @defgroup app_world World tools
 * @ingroup sandbox
 * @brief Choose available object types, their initial settings and the active selection.
 */

// Object choices and initial settings offered by the scene editor.
namespace Editor
{
    /** @addtogroup app_world
     * @{
     */
    using ObjectCatalogue = Framework::ObjectCatalogue<Framework::World2D>; ///< Ordered choices for this app.
    using ObjectDraft = Framework::ObjectDraft<Framework::World2D>; ///< One editable configuration.
    using ObjectType = Framework::ObjectType<Framework::World2D>; ///< A catalogue choice and its factory.

    /**
     * @brief Start new sprites at world origin regardless of the viewport size.
     * @pre Load the core assets before building the catalogue.
     * @return Choices whose defaults borrow the spark texture until resource unload.
     */
    inline ObjectCatalogue createObjectCatalogue()
    {
        ObjectCatalogue catalogue;
        catalogue.add<Framework::Sprite>({
            .object = {.name = "New Sprite"},
            .transform = {.position = {0, 0}, .scale = {3, 3}},
            .appearance = {.texture = Textures::spark()}
        });
        return catalogue;
    }

    /** @} */
}
