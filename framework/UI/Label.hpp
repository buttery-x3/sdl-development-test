/**
 * @file
 * @brief A themed widget displaying persistent Graphics::Text.
 * @ingroup ui
 */
#pragma once

#include "Theme.hpp"
#include "Widget.hpp"
#include "TextOptions.hpp"
#include <algorithm>

// A label measures and draws the same text object so layout follows changes to its contents.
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
            /// Shared settings. Only children receive hits unless click focus or direct hits are requested.
            WidgetOptions widget = {};
            TextOptions text = {}; ///< Initial content and overrides for the theme's label style.
        };

        /**
         * @brief Create persistent text and apply its colour without modifying the font.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial label settings.
         * @code
         * auto& label = panel.createChild<UI::Label>({
         *     .text = {.value = "60 FPS", .font = AppFonts::mono(13), .colour = SDL_Color{130, 220, 150, 255}}
         * });
         * @endcode
         * @see valid()
         */
        Label(ThemeHandle selected, const Options& options)
            : Widget(selected, options.widget, WidgetDefaults::forPassiveWidget(options.widget)),
              text(options.text.graphicsOptions(selected->label)) {}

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
        /// @return Padded text size expanded to fit any participating children.
        Size measure() const override
        {
            const auto textExtent = textSize();
            const auto children = Widget::measure();
            const auto insets = resolvedInsets().extent();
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
            const auto inner = resolvedInsets().inset(area);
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
