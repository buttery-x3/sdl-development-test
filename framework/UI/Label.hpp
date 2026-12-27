/**
 * @file
 * @brief A widget that owns one SDL_ttf text object and borrows its font and engine.
 * @ingroup ui
 */
#pragma once

#include "Theme.hpp"
#include "Widget.hpp"
#include "../Graphics/Graphics.hpp"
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
            /// Requested dimensions in canvas units for fixed axes only.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Choose fixed, dynamic or stretch sizing and limits independently per axis.
            Sizing sizing = {};
            /// Replace the inherited theme for this widget and its descendants.
            std::optional<Theme> theme = {};
            /// Inset the text and inside-aligned children.
            Padding padding = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Ways to acquire keyboard focus. Explicit focus is allowed for every policy except None.
            FocusPolicy focusPolicy = FocusPolicy::None;
            /// Borrowed engine, defaulting to the framework renderer's text engine.
            TTF_TextEngine* engine = Graphics::textEngine();
            /// Optional complete text style. A missing font selects the inherited label style.
            TextStyle textStyle = {};
            /// Optional font override. Keeps the style colour and must outlive the label.
            TTF_Font* font = nullptr;
            /// Null-terminated UTF-8 string copied during construction.
            const char* text;
        };

        /**
         * @brief Create persistent text and apply its colour without modifying the font.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial label settings.
         * @code
         * auto& label = panel.createChild<UI::Label>({.textStyle = {.font = AppFonts::mono(13), .colour = {130, 220, 150, 255}},
         *                  .text = "60 FPS"});
         * @endcode
         * @see valid()
         */
        Label(ThemeHandle selected, const Options& options)
            : Widget(selected, options.size, options.name,
                     options.focusPolicy == FocusPolicy::Interaction || options.focusPolicy == FocusPolicy::ClickOnly
                         ? HitTestMode::Enabled : HitTestMode::ChildrenOnly,
                     options.allowDirectDestruction, options.position, options.sizing, options.padding, options.affectsParentSize, options.focusPolicy),
              text(nullptr, TTF_DestroyText)
        {
            const auto style = options.textStyle.orDefault(selected->label);
            auto* font = options.font ? options.font : style.font;
            if (!options.engine || !font)
            {
                SDL_SetError("Label requires a text engine and font. Initialise graphics and load the theme fonts first.");
                return;
            }
            text.reset(TTF_CreateText(options.engine, font, options.text, 0));
            const auto colour = style.colour;
            if (text && !TTF_SetTextColor(text.get(), colour.r, colour.g, colour.b, colour.a))
                text.reset();
        }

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
        /// @return Padded text size expanded to fit any participating children.
        Size measure() const override
        {
            const auto textExtent = textSize();
            const auto children = Widget::measure();
            const auto insets = padding.extent();
            return {std::max(textExtent.x + insets.width, children.width),
                    std::max(textExtent.y + insets.height, children.height)};
        }

        /**
         * @brief Snap the final text origin to whole renderer units to avoid sampling
         * neighbouring glyph pixels at half-pixel positions. Layout retains its precision.
         * @param area Resolved rectangle including the canvas origin. Only its position is used.
         */
        void draw(SDL_Renderer*, const SDL_FRect& area) const override
        {
            const auto inner = padding.inset(area);
            if (text && !TTF_DrawRendererText(text.get(), std::round(inner.x), std::round(inner.y)))
                SDL_Log("Text drawing failed: %s", SDL_GetError());
        }

        /// Owned text released by TTF_DestroyText before its borrowed font and engine expire.
        std::unique_ptr<TTF_Text, decltype(&TTF_DestroyText)> text;
    };
}
