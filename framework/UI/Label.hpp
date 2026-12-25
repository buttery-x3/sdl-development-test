/**
 * @file
 * @brief A widget that owns one SDL_ttf text object and borrows its font and engine.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <memory>

namespace UI
{
    /**
     * @brief A widget that owns one SDL_ttf text object and borrows its font and engine.
     * @ingroup ui
     */
    class Label : public Widget
    {
    public:
        /// Text and rendering resources required to construct a label.
        struct Options
        {
            /// Optional diagnostic name copied into the widget.
            std::string_view name = {};
            /// Local origin and layout size. Text draws at its natural size without clipping.
            SDL_FRect bounds;
            /// Anchor on this widget and alignment on its parent. Omitted fields follow parent defaults.
            Placement placement = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// False excludes this widget from parent sizing and container slots.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Text engine for the target renderer. Must outlive the label.
            TTF_TextEngine* engine;
            /// Loaded font that must outlive the label.
            TTF_Font* font;
            /// Null-terminated UTF-8 string copied during construction.
            const char* text;
        };

        /**
         * @brief Create persistent text for the supplied font and renderer.
         * @param options Initial label settings.
         * @see valid()
         */
        explicit Label(Options options)
            : Widget(options.bounds, options.name, HitTestMode::ChildrenOnly,
                     options.allowDirectDestruction, options.placement, options.sizing, options.affectsParentSize),
              text(TTF_CreateText(options.engine, options.font, options.text, 0), TTF_DestroyText) {}

        /**
         * @brief Check whether SDL_ttf created the text object.
         * @return True when the label has a text object.
         */
        bool valid() const { return text != nullptr; }

        /**
         * @brief Measure the displayed text independently of the layout rectangle.
         * @return Natural width and height in renderer units, or zero on failure.
         */
        SDL_FPoint textSize() const
        {
            int width, height;
            if (!text || !TTF_GetTextSize(text.get(), &width, &height))
                return {};
            return {static_cast<float>(width), static_cast<float>(height)};
        }

        /**
         * @brief Replace the string. The next measurement refreshes dynamic dimensions.
         * @param value Null-terminated UTF-8 text.
         * @return False if the text object is missing or SDL_ttf rejects the update.
         */
        bool setText(const char* value)
        {
            return text && TTF_SetTextString(text.get(), value, 0);
        }

    private:
        /// @return Natural text size expanded to fit any participating children.
        Size measure() const override
        {
            const auto textExtent = textSize();
            const auto children = Widget::measure();
            return {std::max(textExtent.x, children.width), std::max(textExtent.y, children.height)};
        }

        /**
         * @brief Snap the final text origin to whole renderer units to avoid sampling
         * neighbouring glyph pixels at half-pixel positions. Layout retains its precision.
         * @param area Resolved rectangle including the canvas origin. Only its position is used.
         */
        void draw(SDL_Renderer*, const SDL_FRect& area) const override
        {
            if (text && !TTF_DrawRendererText(text.get(), std::round(area.x), std::round(area.y)))
                SDL_Log("Text drawing failed: %s", SDL_GetError());
        }

        /// Owned text released by TTF_DestroyText before its borrowed font and engine expire.
        std::unique_ptr<TTF_Text, decltype(&TTF_DestroyText)> text;
    };
}
