/**
 * @file
 * @brief Sample world content and startup reflection checks.
 * @ingroup app_demos
 */
#pragma once

#include "ReflectionDemo.hpp"
#include "../Resources.hpp"
#include "../World/ObjectCatalogue.hpp"
#include "../../framework/World/Scene2D.hpp"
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
         * @brief Describe two independently editable sparks using the same texture ID.
         * @param width Initial viewport width in world units.
         * @param height Initial viewport height in world units.
         * @return Ordered scene data, independent of any world or loaded texture.
         */
        inline Framework::Scene2D create(float width, float height)
        {
            Framework::Scene2D scene;
            const auto& spark = Textures::spark;
            scene.add<Framework::Sprite>({
                .object = {.name = "Orange Spark"},
                .transform = {.position = {width * 0.35f, height * 0.55f}, .scale = {4, 4}},
                .visual = {.zIndex = 10},
                .appearance = {.texture = spark, .colour = {255, 149, 48, 255}}
            });
            scene.add<Framework::Sprite>({
                .object = {.name = "Blue Spark"},
                .transform = {.position = {width * 0.65f, height * 0.55f}, .scale = {3, 3}},
                .visual = {.zIndex = 20},
                .appearance = {.texture = spark, .colour = {64, 207, 255, 215}}
            });
            return scene;
        }

        /**
         * @brief Instantiate once and check that the editor world can outlive the scene and handles.
         * @param world Destination that owns both sprites.
         * @param catalogue Choices offered by the Create window.
         * @param width Initial viewport width in world units.
         * @param height Initial viewport height in world units.
         * @pre The editor's core resources are loaded.
         */
        inline void populate(Framework::World2D& world, const ObjectCatalogue& catalogue,
                             float width, float height)
        {
            ReflectionDemo::runCatalogue(catalogue, Textures::spark.get());
            const auto scene = create(width, height);
            Framework::ResourceCollection dependencies;
            scene.collectResources(dependencies);
            const auto created = scene.instantiate(world);
            if (created.size() != 2)
                throw std::logic_error("Expected two objects in the spark demo");

            auto copy = scene;
            copy.at(0).properties().read("object").set(Framework::Object::nameProperty, std::string{"Copy"});

            auto* orange = dynamic_cast<Framework::Sprite*>(created[0].get());
            auto* blue = dynamic_cast<Framework::Sprite*>(created[1].get());
            const auto* texture = Textures::spark.get();
            const bool passed = dependencies.size() == 1 && texture && orange && blue &&
                copy.at(0).properties().read("object").read(Framework::Object::nameProperty) == "Copy" &&
                scene.at(0).properties().read("object").read(Framework::Object::nameProperty) == "Orange Spark" &&
                orange->name == "Orange Spark" && blue->name == "Blue Spark" &&
                orange->appearance.texture.get() == texture && blue->appearance.texture.get() == texture;
            SDL_Log("Scene2D: independent copies, one texture and ordered creation %s", passed ? "passed" : "FAILED");
            if (orange && blue)
                ReflectionDemo::run(*orange, *blue);
        }
        /** @} */
    }
}
