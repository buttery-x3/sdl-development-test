/**
 * @file
 * @brief Reusable sandbox styles. Build font-backed styles after loading the core resources.
 * @ingroup app_styling
 */
#pragma once

#include "../../Resources.hpp"
#include "../../../framework/UI/Styles.hpp"

// Reusable sandbox styles. Build font-backed styles after loading the core resources.
namespace Editor
{
    /// Build reusable widget styles from the loaded application fonts.
    /// @ingroup app_styling
    namespace Styles
    {
        /** @addtogroup app_styling
         * @{
         */
        /// @return Standard body copy and the fallback for captions.
        inline UI::TextStyle body() { return {.font = Fonts::regular(15)}; }

        /// @return Blue controls using the theme's label style.
        inline UI::ButtonStyle blue()
        {
            return {
                .normal = {33, 98, 170, 255},
                .hovered = {38, 119, 201, 255},
                .pressed = {19, 65, 120, 255}
            };
        }

        /// @return Toolbar colours with zero insets for centred icons.
        inline UI::ButtonStyle tool()
        {
            return {
                .textStyle = UI::TextStyle{.font = Fonts::heading(12)},
                .padding = {},
                .normal = {0, 0, 0, 0},
                .hovered = {51, 67, 88, 255},
                .pressed = {24, 70, 122, 255},
                .disabled = {0, 0, 0, 0},
                .selected = {33, 98, 170, 255},
                .selectedHovered = {38, 119, 201, 255}
            };
        }

        /// @return Compact window with a blue title bar.
        inline UI::WindowStyle slate()
        {
            return {
                .titleTextStyle = UI::TextStyle{.font = Fonts::heading(14)},
                .titleHeight = 32,
                .titlePadding = UI::Insets::symmetric({.horizontal = 8}),
                .titleBackground = {39, 66, 106, 255},
                .background = {40, 50, 65, 255}
            };
        }

        /// @return Muted captions for the inspector's left column.
        inline UI::TextStyle caption() { return {.font = Fonts::regular(14), .colour = {188, 202, 222, 255}}; }

        /// @return Section headings within the inspector.
        inline UI::TextStyle section() { return {.font = Fonts::heading(14), .colour = {130, 208, 255, 255}}; }
        /** @} */
    }
}
