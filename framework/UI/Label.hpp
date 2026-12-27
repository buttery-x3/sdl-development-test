/**
 * @file
 * @brief A themed widget displaying persistent Graphics::Text.
 * @ingroup ui
 */
#pragma once

#include "Theme.hpp"
#include "Widget.hpp"
#include "../Graphics/Text.hpp"
#include <algorithm>

namespace UI
{
    /**
     * @brief Resolve a text style and place persistent text inside the widget's padding.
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
              text(textOptions(*selected, options)) {}

        /**
         * @brief Check whether SDL_ttf created the text object.
         * @return True when the label has a text object.
         */
        bool valid() const { return text.valid(); }

        /**
         * @brief Measure the displayed text independently of the layout rectangle.
         * @return Natural width and height in renderer units, or zero on failure.
         */
        SDL_FPoint textSize() const { return text.size(); }

        /**
         * @brief Replace the string. The next measurement refreshes dynamic dimensions.
         * @param value Null-terminated UTF-8 text.
         * @return False if the text object is missing or SDL_ttf rejects the update.
         */
        bool setText(const char* value) { return text.setText(value); }

    private:
        /**
         * @brief Resolve the inherited or local style before applying the optional font override.
         * @param selected Effective widget theme.
         * @param options Initial label settings.
         * @return Graphics settings independent of widget sizing and padding.
         */
        static Graphics::Text::Options textOptions(const Theme& selected, const Options& options)
        {
            const auto style = options.textStyle.orDefault(selected.label);
            return {
                .engine = options.engine,
                .font = options.font ? options.font : style.font,
                .text = options.text,
                .colour = style.colour
            };
        }

        /// @return Padded text size expanded to fit any participating children.
        Size measure() const override
        {
            const auto textExtent = textSize();
            const auto children = Widget::measure();
            const auto insets = padding.extent();
            return {std::max(textExtent.x + insets.width, children.width),
                    std::max(textExtent.y + insets.height, children.height)};
        }

    protected:
        /// @return Borrowed display text for derived widgets querying the current layout.
        const Graphics::Text& displayText() const { return text; }

        /**
         * @param area Resolved rectangle including the canvas origin.
         * @return Padded position before Graphics::Text::drawOrigin applies pixel snapping.
         */
        SDL_FPoint textPosition(const SDL_FRect& area) const
        {
            const auto inner = padding.inset(area);
            return {inner.x, inner.y};
        }

        /**
         * @brief Draw the text at its padded origin.
         * @param area Resolved rectangle including the canvas origin. Only its position is used.
         */
        void draw(SDL_Renderer*, const SDL_FRect& area) const override
        {
            if (text.valid() && !Graphics::draw(text, textPosition(area)))
                SDL_Log("Text drawing failed: %s", SDL_GetError());
        }

    private:
        Graphics::Text text; ///< Owned display text, released before the borrowed font and engine expire.
    };
}
