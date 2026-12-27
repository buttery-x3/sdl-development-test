/**
 * @file
 * @brief Persistent SDL_ttf text for standalone drawing and widget content.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include <cmath>
#include <memory>

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Own one reusable SDL_ttf text object and borrow its font and renderer text engine.
     * @pre Create, update, draw and destroy on the renderer thread. Release before unloading fonts
     * or shutting down the text engine. Moving transfers ownership. Copying is disabled.
     * @code
     * Graphics::Text caption({.font = AppFonts::regular(16), .text = "Orange Spark"});
     * if (caption.valid())
     *     Graphics::draw(caption, {100, 200});
     * @endcode
     */
    class Text
    {
    public:
        /// Initial contents and rendering settings. No UI theme or layout is required.
        struct Options
        {
            TTF_TextEngine* engine = textEngine(); ///< Borrowed renderer text engine, defaulting to the framework's.
            TTF_Font* font = nullptr; ///< Required, borrowed until replaced or the text is destroyed.
            const char* text = ""; ///< Null-terminated UTF-8 copied on creation.
            SDL_Color colour = {255, 255, 255, 255}; ///< Per-object RGBA, independent of the shared font.
            int wrapWidth = 0; ///< Maximum line width in pixels. Zero wraps only at explicit newlines.
        };

        /**
         * @brief Create persistent text. Check valid() before using it.
         * @param options Initial string, borrowed resources and appearance.
         */
        explicit Text(const Options& options)
        {
            if (!options.engine || !options.font)
            {
                SDL_SetError("Text requires a renderer text engine and a loaded font");
                return;
            }
            handle.reset(TTF_CreateText(options.engine, options.font, options.text, 0));
            if (handle && (!setColour(options.colour) || !setWrapWidth(options.wrapWidth)))
                handle.reset();
        }

        /// @return True when creation succeeded and ownership has not been moved away.
        bool valid() const { return handle != nullptr; }

        /**
         * @brief Replace the contents while retaining the font, colour and wrap width.
         * @param value Null-terminated UTF-8 copied by SDL_ttf.
         * @return False for an invalid object or failed update.
         */
        bool setText(const char* value)
        {
            return handle && TTF_SetTextString(handle.get(), value, 0);
        }

        /**
         * @brief Switch this text to another font or cached size.
         * @param font Loaded font borrowed until replaced or the text is destroyed.
         * @return False for a missing font, invalid object or failed update.
         */
        bool setFont(TTF_Font* font)
        {
            if (!font)
                return SDL_SetError("Text requires a loaded font");
            return handle && TTF_SetTextFont(handle.get(), font);
        }

        /**
         * @brief Change this object's colour without altering the shared font.
         * @param colour RGBA including opacity.
         * @return False for an invalid object or failed update.
         */
        bool setColour(SDL_Color colour)
        {
            return handle && TTF_SetTextColor(handle.get(), colour.r, colour.g, colour.b, colour.a);
        }

        /**
         * @brief Reflow text to a new line width on the next measurement or draw.
         * @param width Maximum line width in pixels. Zero keeps only explicit line breaks.
         * @return False for negative widths, an invalid object or failed update.
         */
        bool setWrapWidth(int width)
        {
            if (width < 0)
                return SDL_SetError("Text wrap width must be nonnegative");
            return handle && TTF_SetTextWrapWidth(handle.get(), width);
        }

        /// @return Current laid-out width and height in pixels, or zero on failure.
        SDL_FPoint size() const
        {
            int width, height;
            if (!handle || !TTF_GetTextSize(handle.get(), &width, &height))
                return {};
            return {static_cast<float>(width), static_cast<float>(height)};
        }

    private:
        friend bool draw(const Text& text, SDL_FPoint position);

        /// Sole owner of the SDL_ttf object. Its renderer engine determines the draw target.
        std::unique_ptr<TTF_Text, decltype(&TTF_DestroyText)> handle{nullptr, TTF_DestroyText};
    };

    /**
     * @brief Draw persistent text through the renderer associated with its engine.
     * @param text Text borrowed for this draw.
     * @param position Top-left in renderer coordinates, rounded only at draw time for crisp glyphs.
     * @return True on success. Check SDL_GetError() on failure.
     */
    inline bool draw(const Text& text, SDL_FPoint position)
    {
        if (!text.valid())
            return SDL_SetError("Cannot draw invalid text");
        return TTF_DrawRendererText(text.handle.get(), std::round(position.x), std::round(position.y));
    }

    /** @} */
}
