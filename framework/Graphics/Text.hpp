/**
 * @file
 * @brief Persistent SDL_ttf text for standalone drawing and widget content.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>
#include <vector>

// A persistent text object supplies both glyph placement and the geometry used by editing controls.
namespace Graphics
{
    /**
     * @ingroup graphics
     * @brief Own one reusable SDL_ttf text object and borrow its font and renderer text engine.
     * Geometry uses UTF-8 byte offsets and rectangles relative to the snapped top-left draw origin.
     * Boundaries follow SDL_ttf layout clusters, which can span several bytes or code points.
     * Requery geometry after changing the string, font or wrap width.
     * @pre Create, update, draw and destroy on the renderer thread. Release before unloading fonts
     * or shutting down the text engine. Moving transfers ownership. Copying is disabled.
     * @code
     * Graphics::Text caption({.font = Editor::Fonts::regular(16), .text = "Orange Spark"});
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
            std::string_view text = {}; ///< UTF-8 bytes copied on creation. No trailing null is required.
            SDL_Color colour = {255, 255, 255, 255}; ///< Per-object RGBA, independent of the shared font.
            int wrapWidth = 0; ///< Maximum line width in pixels. Zero wraps only at explicit newlines.
            bool preserveWhitespace = false; ///< Enable for editing so trailing spaces keep separate caret positions.
        };

        /**
         * @brief Create persistent text. Check valid() before using it.
         * @param options Initial string, borrowed resources and appearance.
         */
        explicit Text(const Options& options)
        {
            if (!options.engine || !options.font)
            {
                SDL_SetError("%s", !options.font ? "Text requires a loaded font. Check the selected text style."
                                                : "Text requires a renderer text engine.");
                return;
            }
            // SDL_ttf treats zero length as null-terminated input, even for an empty subview.
            const char* bytes = options.text.empty() ? "" : options.text.data();
            handle.reset(TTF_CreateText(options.engine, options.font, bytes, options.text.size()));
            if (handle && (!setColour(options.colour) || !setWrapWidth(options.wrapWidth) ||
                           (options.preserveWhitespace && !TTF_SetTextWrapWhitespaceVisible(handle.get(), true))))
                handle.reset();
        }

        /// @return True when creation succeeded and ownership has not been moved away.
        bool valid() const { return handle != nullptr; }

        /**
         * @param position Requested top-left in renderer coordinates.
         * @return Pixel-snapped origin shared by drawing and text-local hit testing.
         */
        static SDL_FPoint drawOrigin(SDL_FPoint position)
        {
            return {std::round(position.x), std::round(position.y)};
        }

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

        /**
         * @brief Locate the nearest insertion boundary in horizontal text.
         * @param point Text-local position in pixels. Points outside the text still resolve to a boundary.
         * @param[out] hovered Optional bounds of the cluster under the point, empty in gaps or beyond the text.
         * @return UTF-8 byte offset, or zero for empty text or a failed query.
         * @code
         * SDL_Rect hovered;
         * int offset = caption.offsetAt({14, 6}, &hovered);
         * SDL_Rect caret = caption.caretRect(offset);
         * @endcode
         */
        int offsetAt(SDL_FPoint point, SDL_Rect* hovered = nullptr) const
        {
            if (hovered)
                *hovered = {};
            const SDL_Point pixel{static_cast<int>(std::floor(point.x)), static_cast<int>(std::floor(point.y))};
            TTF_SubString hit{};
            if (!handle || !TTF_GetTextSubStringForPoint(handle.get(), pixel.x, pixel.y, &hit))
                return 0;

            // SDL also returns the nearest cluster for points outside its rectangle.
            if (hovered && SDL_PointInRect(&pixel, &hit.rect))
                *hovered = hit.rect;
            if (hit.flags & (TTF_SUBSTRING_LINE_END | TTF_SUBSTRING_TEXT_END))
                return hit.offset;

            const float middle = hit.rect.x + hit.rect.w * 0.5f;
            const bool before = rightToLeft(hit) ? point.x > middle : point.x < middle;
            return before ? hit.offset : hit.offset + hit.length;
        }

        /**
         * @brief Locate a one-pixel vertical insertion caret in horizontal text.
         * @param offset UTF-8 byte position. Interior offsets snap to the cluster start.
         * @return Text-local caret, including font height for empty text, or an empty rectangle on failure.
         * @note At a soft wrap shared by two lines, prefer the beginning of the following line.
         */
        SDL_Rect caretRect(int offset) const
        {
            TTF_SubString cluster{};
            if (!clusterAt(offset, cluster))
                return {};
            const auto& rect = cluster.rect;
            const int height = rect.h ? rect.h : TTF_GetFontHeight(TTF_GetTextFont(handle.get()));
            return {rightToLeft(cluster) ? rect.x + rect.w : rect.x, rect.y, 1, height};
        }

        /**
         * @brief Step backward in logical string order without splitting a layout cluster.
         * @param offset UTF-8 byte position, clamped to the string.
         * @return Start of the cluster containing the preceding byte, or zero at the start or on failure.
         */
        int previousOffset(int offset) const
        {
            TTF_SubString previous{};
            const int end = std::min(offset, byteCount());
            return end > 0 && clusterAt(end - 1, previous) ? previous.offset : 0;
        }

        /**
         * @brief Step forward in logical string order without splitting a layout cluster.
         * @param offset UTF-8 byte position, clamped to the string.
         * @return End of the current cluster, unchanged at the end of text, or zero on failure.
         * @note Set Options::preserveWhitespace to navigate individual trailing spaces.
         */
        int nextOffset(int offset) const
        {
            TTF_SubString current{};
            return clusterAt(offset, current) ? current.offset + current.length : 0;
        }

        /**
         * @brief Measure a selection, expanding partial clusters to their full bounds.
         * @param offset First UTF-8 byte, clamped to the string.
         * @param length Byte count from that start, or -1 for the remainder.
         * @return Text-local rectangles in layout order, or an empty vector for an empty range or failure.
         * @note This query allocates. Keep its result until the selection or layout changes.
         */
        std::vector<SDL_Rect> rangeBounds(int offset, int length) const
        {
            const int bytes = byteCount();
            offset = std::clamp(offset, 0, bytes);
            length = length == -1 ? bytes - offset : std::min(length, bytes - offset);
            TTF_SubString first{};
            if (length <= 0 || !clusterAt(offset, first))
                return {};
            const int end = nextOffset(offset + length - 1);
            if (end <= first.offset)
                return {};

            // SDL owns the layout. This query returns one separate allocation for all results.
            int count = 0;
            std::unique_ptr<TTF_SubString*, decltype(&SDL_free)> spans(
                TTF_GetTextSubStringsForRange(handle.get(), first.offset, end - first.offset, &count), SDL_free);
            std::vector<SDL_Rect> bounds;
            if (spans)
            {
                bounds.reserve(count);
                for (int i = 0; i < count; ++i)
                    bounds.push_back(spans.get()[i]->rect);
            }
            return bounds;
        }

    private:
        friend bool draw(const Text& text, SDL_FPoint position);

        /// @return Length in UTF-8 bytes for SDL_ttf's signed offset API, or zero without a string.
        int byteCount() const
        {
            return handle && handle->text ? static_cast<int>(SDL_strlen(handle->text)) : 0;
        }

        /**
         * @param cluster SDL layout record with directional flags.
         * @return Whether the leading edge lies on the right.
         */
        static bool rightToLeft(const TTF_SubString& cluster)
        {
            return (cluster.flags & TTF_SUBSTRING_DIRECTION_MASK) == TTF_DIRECTION_RTL;
        }

        /**
         * @brief Resolve an offset against the current layout, skipping a zero-byte soft break.
         * @param offset Byte position, with out-of-range requests mapped to the nearest end.
         * @param[out] cluster Current layout record, invalidated by layout changes.
         * @return Whether SDL_ttf resolved the position.
         */
        bool clusterAt(int offset, TTF_SubString& cluster) const
        {
            if (!handle || !TTF_GetTextSubString(handle.get(), std::max(0, offset), &cluster))
                return false;
            if (cluster.length == 0 && (cluster.flags & TTF_SUBSTRING_LINE_END) &&
                !(cluster.flags & TTF_SUBSTRING_TEXT_END))
                return TTF_GetNextTextSubString(handle.get(), &cluster, &cluster);
            return true;
        }

        /// Sole owner of the SDL_ttf object. Its renderer engine determines the draw target.
        std::unique_ptr<TTF_Text, decltype(&TTF_DestroyText)> handle{nullptr, TTF_DestroyText};
    };

    /** @addtogroup graphics
     *  @{
     */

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
        const auto origin = Text::drawOrigin(position);
        return TTF_DrawRendererText(text.handle.get(), origin.x, origin.y);
    }

    /** @} */
}
