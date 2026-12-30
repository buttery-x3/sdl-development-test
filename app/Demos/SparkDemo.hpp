/**
 * @file
 * @brief Sample world content and startup reflection checks.
 * @ingroup app_demos
 */
#pragma once

#include "ReflectionDemo.hpp"
#include "../Resources.hpp"
#include "../World/ObjectCatalogue.hpp"
#include "../../framework/World/Sprite.hpp"

// Populate the editor's example world without retaining any object handles.
namespace Editor
{
    /**
     * @brief Two editable sprites positioned once at startup.
     * @ingroup app_demos
     */
    namespace SparkDemo
    {
        /** @addtogroup app_demos
         * @{
         */
        /**
         * @brief Test the catalogue in isolation, then add the sample pair to the editor world.
         * @param world Destination that owns both sprites.
         * @param catalogue Choices offered by the Create window.
         * @param width Initial viewport width in world units.
         * @param height Initial viewport height in world units.
         * @pre The editor's core resources are loaded.
         */
        inline void populate(Framework::World2D& world, const ObjectCatalogue& catalogue,
                             float width, float height)
        {
            const auto& spark = Textures::spark;
            ReflectionDemo::runCatalogue(catalogue, spark.get());
            auto& orange = world.create<Framework::Sprite>({
                .object = {.name = "Orange Spark"},
                .transform = {.position = {width * 0.35f, height * 0.55f}, .scale = {4, 4}},
                .visual = {.zIndex = 10},
                .appearance = {.texture = spark, .colour = {255, 149, 48, 255}}
            });
            auto& blue = world.create<Framework::Sprite>({
                .object = {.name = "Blue Spark"},
                .transform = {.position = {width * 0.65f, height * 0.55f}, .scale = {3, 3}},
                .visual = {.zIndex = 20},
                .appearance = {.texture = spark, .colour = {64, 207, 255, 215}}
            });
            ReflectionDemo::run(orange, blue);
        }
        /** @} */
    }
}
