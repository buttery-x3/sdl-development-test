/**
 * @file
 * @brief Style selection for a canvas or widget subtree.
 * @ingroup ui
 */
#pragma once

#include "Styles.hpp"
#include <memory>

namespace UI
{
    /** @addtogroup ui
     *  @{
     */

    /**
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

        /// @return Whether this theme can supply text for every widget.
        bool valid() const { return label.font != nullptr; }

        /// @return An immutable snapshot with missing caption and title styles filled in.
        std::shared_ptr<const Theme> snapshot() const
        {
            auto copy = *this;
            copy.button.textStyle = button.textStyle.orDefault(label);
            copy.textInput.textStyle = textInput.textStyle.orDefault(label);
            copy.window.titleTextStyle = window.titleTextStyle.orDefault(label);
            return std::make_shared<const Theme>(copy);
        }
    };

    /// Shared by widgets inheriting the same snapshot, including composite controls.
    using ThemeHandle = std::shared_ptr<const Theme>;

    /** @} */
}
