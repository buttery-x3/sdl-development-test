/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "Demos/SparkDemo.hpp"
#include "Resources.hpp"
#include "UI/EditorWorkspace.hpp"
#include "World/ObjectCatalogue.hpp"
#include "World/ObjectSelection.hpp"
#include "../framework/World/World2D.hpp"
#include <optional>

/** @defgroup sandbox Toaster Sandbox
 * @brief Scene editor built on the reusable framework. The app owns the tools and selection.
 */

/** @brief Scene editing tools and application lifecycle.
 * @ingroup sandbox
 */
namespace Editor
{
    /**
     * @brief Owns the scene, its selection and the canvas displaying both.
     * @ingroup sandbox
     */
    class App : public Framework::Application
    {
    public:
        /**
         * @brief Choose the sandbox display settings before graphics startup.
         * @return Initial desktop size, host resizing options and rendering preferences.
         */
        Framework::AppConfig configure() const override
        {
            return {
                .title = title,
                .width = 1280,
                .height = 720,
                .resizable = true,
                .maximized = false,
                .fillDocument = true,
                .vsync = true,
                .clearColor = {20, 25, 35, 255}
            };
        }

        /// @return Whether the sandbox fonts and spark texture are ready.
        bool loadResources() override { return Resources::core.load(); }

        /**
         * @brief Open the editor and populate the sample world once.
         * @return Whether the initial property views are ready.
         */
        bool init() override
        {
            world.emplace();
            catalogue.emplace(createObjectCatalogue());
            workspace.emplace(*world, *catalogue, selection);

            const auto extent = workspace->size();
            SparkDemo::populate(*world, *catalogue, extent.width, extent.height);
            return workspace->refresh();
        }

        /// @param event Borrowed input routed through the editor tools.
        void handleInput(Input::Event& event) override { workspace->handleInput(event); }

        /// Resolve expired selections before the tools sample live properties.
        void update() override
        {
            selection.refresh();
            if (!workspace->refresh())
                SDL_Log("Workspace update failed: %s", SDL_GetError());
        }

        /// Draw the editor and its world together.
        void render() override { workspace->render(); }

        /// Release the tools before their borrowed data, including after partial startup.
        void shutdown() override
        {
            workspace.reset();
            selection.clear();
            world.reset();
            catalogue.reset();
        }

        /// Unload shared fonts and textures after shutdown.
        void unloadResources() override { Resources::core.unload(); }

    private:
        static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
        std::optional<Framework::World2D> world; ///< Constructed at init and released before textures unload.
        std::optional<ObjectCatalogue> catalogue; ///< Built after assets load and retained through canvas teardown.
        ObjectSelection selection; ///< Shared editor target, independent of the world contents.
        std::optional<EditorWorkspace> workspace; ///< Destroyed before the services it borrows.
    };
}
