/**
 * @file
 * @brief Reusable sandbox styles. Build font-backed styles after loading the core resources.
 * @ingroup sandbox
 */
#pragma once

#include "Resources.hpp"
#include "../framework/UI/Styles.hpp"

/// @ingroup sandbox
namespace AppStyles
{
    /// @return Standard body copy and the fallback for captions.
    inline UI::TextStyle body() { return {.font = AppFonts::regular(15)}; }

    /// @return Cool blue sample text on dark panels.
    inline UI::TextStyle sky() { return {.font = AppFonts::regular(16), .colour = {123, 200, 240, 255}}; }

    /// @return Blue controls using the theme's label style.
    inline UI::ButtonStyle blue()
    {
        return {
            .normal = {33, 98, 170, 255},
            .hovered = {38, 119, 201, 255},
            .pressed = {19, 65, 120, 255}
        };
    }

    /// @return Teal controls with a separate white caption.
    inline UI::ButtonStyle teal()
    {
        return {
            .textStyle = {.font = AppFonts::regular(16)},
            .padding = UI::padding(20, 7),
            .normal = {45, 110, 98, 255},
            .hovered = {55, 130, 124, 255},
            .pressed = {16, 74, 62, 255}
        };
    }

    /// @return Compact window with a blue title bar.
    inline UI::WindowStyle slate()
    {
        return {
            .titleTextStyle = {.font = AppFonts::heading(14)},
            .titleHeight = 32,
            .titlePadding = UI::padding(8, 0),
            .titleBackground = {39, 66, 106, 255},
            .background = {40, 50, 65, 255}
        };
    }

    /// @return Taller window with an amber title and a contrasting close control.
    inline UI::WindowStyle plum()
    {
        UI::WindowStyle style{
            .titleTextStyle = {.font = AppFonts::heading(18), .colour = {255, 235, 180, 255}},
            .titleHeight = 46,
            .titlePadding = {12, 4, 12, 4},
            .titleBackground = {90, 56, 101, 255},
            .background = {44, 31, 49, 255},
            .padding = UI::padding(12),
            .closeSize = 26
        };
        style.closeButton.normal = {160, 60, 80, 255};
        return style;
    }

    /// Sample surface for the Plum theme.
    inline constexpr UI::PanelStyle lavender{.padding = UI::padding(7), .background = {90, 80, 110, 255}};

    /// Shared local override used in every second sample window.
    inline constexpr UI::PanelStyle inset{.padding = UI::padding(4), .background = {19, 23, 32, 255}};
}
