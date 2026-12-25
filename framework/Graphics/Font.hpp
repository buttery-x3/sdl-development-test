/**
 * @file
 * @brief Shared SDL_ttf font sizes backed by one font file.
 * @ingroup graphics
 */
#pragma once

#include "../Resources/Resource.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <map>
#include <memory>

namespace Graphics
{
    /**
     * @brief Open one typeface at startup and cache additional point sizes on demand.
     * @ingroup graphics
     * @note Access on the same thread that loaded the font. Sizes stay cached until
     * the owning collection unloads, so prefer a bounded set of sizes for animation.
     */
    class Font : public Framework::Resource
    {
    public:
        /**
         * @brief Record the file and the first size to open during collection loading.
         * @param path Asset path relative to the application base directory.
         * @param initialSize Positive point size to preload.
         */
        explicit Font(std::string path, float initialSize = 16)
            : Resource(std::move(path)), initialSize(initialSize) {}

        /**
         * @brief Borrow a cached size, creating it on the first request.
         * @param points Positive finite point size. Exact matches reuse the same object.
         * @return Shared font until unload, or nullptr on failure or outside the loaded lifetime.
         * @warning Never close or modify the returned font. Other labels may share it.
         * @code
         * auto* caption = AppFonts::regular(15);
         * @endcode
         */
        TTF_Font* operator()(float points)
        {
            if (sizes.empty() || !std::isfinite(points) || points <= 0)
            {
                SDL_SetError("Font must be loaded and point size must be finite and positive");
                return nullptr;
            }
            if (auto it = sizes.find(points); it != sizes.end())
                return it->second.get();

            // Copy before resizing so existing labels keep their original metrics.
            Handle copy{TTF_CopyFont(sizes.at(initialSize).get()), TTF_CloseFont};
            if (!copy || !TTF_SetFontSize(copy.get(), points))
                return nullptr;
            return sizes.emplace(points, std::move(copy)).first->second.get();
        }

    private:
        /// Each size owns a distinct SDL_ttf object sharing the underlying file.
        using Handle = std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>;

        /**
         * @brief Open the initial size after SDL_ttf startup.
         * @param file Resolved font file path.
         * @return True when the first size is ready to borrow.
         */
        bool load(const std::string& file) override
        {
            if (!std::isfinite(initialSize) || initialSize <= 0)
            {
                SDL_Log("Invalid initial point size for %s", file.c_str());
                return false;
            }
            Handle font{TTF_OpenFont(file.c_str(), initialSize), TTF_CloseFont};
            if (!font)
            {
                SDL_Log("Failed to open %s: %s", file.c_str(), SDL_GetError());
                return false;
            }
            sizes.emplace(initialSize, std::move(font));
            return true;
        }

        /// Close every cached size after all borrowing labels have been destroyed.
        void unload() override { sizes.clear(); }

        float initialSize; ///< Point size of the original font used to create copies.
        std::map<float, Handle> sizes; ///< Owned fonts keyed by exact point size.
    };
}
