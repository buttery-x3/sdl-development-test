/**
 * @file
 * @brief Shared plain text configuration for widget captions, titles and editable fields.
 * @ingroup ui
 */
#pragma once

#include "Styles.hpp"
#include "../Graphics/Text.hpp"
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

// Resolve text overrides against the widget style and theme before creating the graphics text object.
namespace UI
{
    /**
     * @brief Initial UTF-8 content and independent overrides for one piece of widget text.
     * @ingroup ui
     * The widget supplies its effective style, falling back to the theme's matching role
     * and ultimately the label style. A local style replaces the whole font and colour
     * pair before individual overrides apply. A supplied style requires a loaded font.
     * @code
     * UI::TextOptions caption = {
     *     .value = "Delete",
     *     .style = Editor::Styles::section(),
     *     .colour = SDL_Color{255, 80, 80, 255}
     * };
     * @endcode
     */
    struct TextOptions
    {
        std::string_view value = {}; ///< UTF-8 borrowed until widget construction copies the specified bytes.
        std::optional<TextStyle> style = {}; ///< Complete replacement, including the font. Omit to inherit.
        TTF_Font* font = nullptr; ///< Override only the font. Keep it alive while the text uses it.
        std::optional<SDL_Color> colour = {}; ///< Override only RGBA, including explicit zero alpha.
        TTF_TextEngine* engine = Graphics::textEngine(); ///< Borrowed engine. Must outlive the widget.

        /**
         * @brief Apply the complete style first, then independent font and colour overrides.
         * @param defaults Effective text style for this widget role.
         * @return Resolved appearance. A missing font in the selected style stays invalid
         * even if a font override was supplied, so failed style loads remain visible.
         */
        TextStyle resolve(TextStyle defaults) const
        {
            auto result = style.value_or(defaults);
            if (!result.font)
                return result;
            if (font)
                result.font = font;
            if (colour)
                result.colour = *colour;
            return result;
        }

        /**
         * @brief Translate a UI request into the renderer's theme-independent settings.
         * @param defaults Effective text style for this widget role.
         * @return Borrowed settings for immediate construction of Graphics::Text.
         */
        Graphics::Text::Options graphicsOptions(TextStyle defaults) const
        {
            const auto resolved = resolve(defaults);
            return {.engine = engine, .font = resolved.font, .text = value, .colour = resolved.colour};
        }
    };

    /**
     * @ingroup ui
     * @brief Require a usable display before a widget can join the tree.
     * @param options Resolved text settings with borrowed engine and font.
     * @param role Name of the display being constructed for error reporting.
     * @return Owned text ready for drawing.
     * @throws std::runtime_error If text creation or configuration fails.
     */
    inline Graphics::Text createWidgetText(const Graphics::Text::Options& options, const char* role)
    {
        Graphics::Text text(options);
        if (!text.valid())
            throw std::runtime_error(std::string(role) + ": " + SDL_GetError());
        return text;
    }
}
