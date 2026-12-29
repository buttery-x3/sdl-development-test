/**
 * @file
 * @brief Style selection for a canvas or widget subtree.
 * @ingroup ui
 */
#pragma once

#include "Styles.hpp"
#include <memory>
#include <stdexcept>

// A canvas supplies the initial theme. Descendants can replace it for their own subtree.
namespace UI
{
    /**
     * @ingroup ui
     * @brief A complete set of widget styles. The label font is required.
     * Canvas selects the first theme. A widget's optional theme replaces the entire set
     * for its subtree. Local style overrides never change the set passed to children.
     * Keep the borrowed fonts alive until all widgets using them have been destroyed.
     */
    struct Theme
    {
        TextStyle label = {};   ///< Standalone text and fallback for other text roles.
        ButtonStyle button = {}; ///< Ordinary button appearance.
        WindowStyle window = {}; ///< Window frame, title and close control.
        PanelStyle panel = {};   ///< Standalone panels, independent of composite widget internals.
        TextInputStyle textInput = {}; ///< Single-line fields and their caret.

        /// @return True when the baseline and all explicitly supplied text styles have loaded fonts.
        bool valid() const
        {
            const auto loaded = [](const std::optional<TextStyle>& style) {
                return !style || style->font;
            };
            return label.font && loaded(button.textStyle) && loaded(textInput.textStyle) &&
                   loaded(window.titleTextStyle) && loaded(window.closeButton.textStyle) &&
                   loaded(window.collapseButton.textStyle);
        }

        /**
         * @brief Choose the base appearance before applying per-text overrides.
         * @param role Default caption, title or field style from the theme.
         * @param local Text style from the selected widget appearance, possibly omitted.
         * @return The local choice, then the theme role, then the required label style.
         */
        TextStyle textDefaults(const std::optional<TextStyle>& role,
                               const std::optional<TextStyle>& local) const
        {
            return local.value_or(role.value_or(label));
        }

        /// @return An immutable snapshot with missing caption and title styles filled in.
        /// @throws std::invalid_argument If a required font is missing. Only omitted styles inherit.
        std::shared_ptr<const Theme> snapshot() const
        {
            if (!valid())
                throw std::invalid_argument("UI theme requires a loaded label font and fonts for all supplied text styles");

            auto copy = *this;
            copy.button.textStyle = button.textStyle.value_or(label);
            copy.textInput.textStyle = textInput.textStyle.value_or(label);
            copy.window.titleTextStyle = window.titleTextStyle.value_or(label);
            return std::make_shared<const Theme>(copy);
        }
    };

    /**
     * @brief Shared by widgets inheriting the same snapshot, including composite controls.
     * @ingroup ui
     */
    using ThemeHandle = std::shared_ptr<const Theme>;
}
