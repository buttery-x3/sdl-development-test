/**
 * @file
 * @brief Shared SDL_ttf font variants backed by one font file.
 * @ingroup graphics
 */
#pragma once

#include "../Resources/Resource.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <compare>
#include <map>
#include <memory>

// A font resource owns its size variants. Text objects borrow them until the resource unloads.
namespace Graphics
{
    /**
     * @brief Settings shared by all text using one cached font variant.
     * @ingroup graphics
     * Bold and italic apply synthetic styling to the selected face. Use a separate
     * Font resource to select a designed weight or italic face. Colour belongs to text.
     */
    struct FontOptions
    {
        float size = 16;             ///< Positive finite point size.
        bool bold = false;           ///< Embolden the glyphs.
        bool italic = false;         ///< Slant the glyphs.
        bool underline = false;      ///< Draw a line below the text.
        bool strikethrough = false;  ///< Draw a line through the text.
        int outline = 0;             ///< Outline thickness in pixels. Zero disables it.
        bool kerning = true;         ///< Allow pair spacing adjustments supported by the face.

        /**
         * @brief Compare every field in declaration order for the variant cache.
         * @param other Settings to compare against this request.
         * @return Memberwise ordering. Font rejects non-finite sizes before lookup.
         */
        auto operator<=>(const FontOptions& other) const = default;

        /// @return SDL_ttf style mask combining all requested decorations.
        constexpr TTF_FontStyleFlags styleFlags() const
        {
            TTF_FontStyleFlags flags = TTF_STYLE_NORMAL;
            if (bold) flags |= TTF_STYLE_BOLD;
            if (italic) flags |= TTF_STYLE_ITALIC;
            if (underline) flags |= TTF_STYLE_UNDERLINE;
            if (strikethrough) flags |= TTF_STYLE_STRIKETHROUGH;
            return flags;
        }
    };

    /**
     * @brief Open one typeface at startup and cache additional variants on demand.
     * @ingroup graphics
     * @note Access on the loading thread. Each distinct combination stays cached
     * until the owning collection unloads, so use a bounded set for animation.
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
            : Resource(std::move(path)), initial{.size = initialSize} {}

        /**
         * @brief Request a point size with all other FontOptions defaults.
         * @param points Positive finite point size.
         * @return Borrowed font until unload, or nullptr on failure. Never modify or close it.
         */
        TTF_Font* operator()(float points)
        {
            return (*this)(FontOptions{.size = points});
        }

        /**
         * @brief Borrow a variant, creating it once per distinct set of options.
         * @param options Font-level settings. Omitted fields use FontOptions defaults.
         * @return Shared font until unload, or nullptr on failure. Check SDL_GetError().
         * @warning Never close or modify the returned font. Other labels may share it.
         * @code
         * auto* caption = Editor::Fonts::regular(15);
         * auto* emphasis = Editor::Fonts::regular({.size = 15, .italic = true, .underline = true});
         * @endcode
         */
        TTF_Font* operator()(FontOptions options)
        {
            if (variants.empty())
            {
                SDL_SetError("Font resource is not loaded");
                return nullptr;
            }
            if (!std::isfinite(options.size) || options.size <= 0 || options.outline < 0)
            {
                SDL_SetError("Font size must be finite and positive and outline must be nonnegative");
                return nullptr;
            }
            if (auto it = variants.find(options); it != variants.end())
                return it->second.get();

            // Always copy the plain face. A previously requested style must never leak into another.
            Handle copy{TTF_CopyFont(variants.at(initial).get()), TTF_CloseFont};
            if (!copy || (options.size != initial.size && !TTF_SetFontSize(copy.get(), options.size)))
                return nullptr;
            TTF_SetFontStyle(copy.get(), options.styleFlags());
            TTF_SetFontKerning(copy.get(), options.kerning);
            if (options.outline && !TTF_SetFontOutline(copy.get(), options.outline))
                return nullptr;

            return variants.emplace(options, std::move(copy)).first->second.get();
        }

    private:
        /// Each variant owns a distinct SDL_ttf object sharing the underlying file.
        using Handle = std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>;

        /**
         * @brief Open the initial size after SDL_ttf startup.
         * @param file Resolved font file path.
         * @return True when the first size is ready to borrow.
         */
        bool load(const std::string& file) override
        {
            if (!std::isfinite(initial.size) || initial.size <= 0)
            {
                SDL_Log("Invalid initial point size for %s", file.c_str());
                return false;
            }
            Handle font{TTF_OpenFont(file.c_str(), initial.size), TTF_CloseFont};
            if (!font)
            {
                SDL_Log("Failed to open %s: %s", file.c_str(), SDL_GetError());
                return false;
            }
            variants.emplace(initial, std::move(font));
            return true;
        }

        /// Close every cached variant after all borrowing labels have been destroyed.
        void unload() override { variants.clear(); }

        FontOptions initial; ///< Plain preloaded face used as the source of every copy.
        std::map<FontOptions, Handle> variants; ///< Owned fonts keyed by all font-level settings.
    };
}
