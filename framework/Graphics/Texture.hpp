/**
 * @file
 * @brief Renderer textures loaded from packaged PNG assets.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include "../Resources/Resource.hpp"
#include <memory>

// Drawables borrow loaded textures. Keep the resource alive until the last draw that uses it.
namespace Graphics
{
    /**
     * @brief Own one renderer texture shared by any number of sprites.
     * @ingroup graphics
     * Load and unload on the main thread while the graphics renderer is alive.
     * SDL's PNG decoder is intended for trusted application assets.
     */
    class Texture : public Framework::Resource
    {
    public:
        /**
         * @brief Register an image without touching the renderer during static initialisation.
         * @param path PNG path relative to the application base directory.
         */
        explicit Texture(std::string path) : Resource(std::move(path)) {}

        /// @return Borrowed texture until collection unload, or nullptr while unloaded.
        SDL_Texture* operator()() const { return handle.get(); }

    private:
        /**
         * @brief Decode the PNG, upload it once and release the temporary CPU surface.
         * @param file Resolved path supplied by the resource collection.
         * @return True when the renderer texture is ready for alpha-blended drawing.
         */
        bool load(const std::string& file) override
        {
            std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
                SDL_LoadPNG(file.c_str()), SDL_DestroySurface
            };
            if (surface)
                handle.reset(SDL_CreateTextureFromSurface(renderer(), surface.get()));

            if (!handle || !SDL_SetTextureBlendMode(handle.get(), SDL_BLENDMODE_BLEND))
            {
                SDL_Log("Failed to load texture %s: %s", file.c_str(), SDL_GetError());
                return false;
            }
            return true;
        }

        /// Release the texture after sprites stop using it and before renderer shutdown.
        void unload() override { handle.reset(); }

        /// Exclusive owner of the renderer resource while loaded.
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> handle{nullptr, SDL_DestroyTexture};
    };
}
