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

    /// @return Blue controls using the theme's label style.
    inline UI::ButtonStyle blue()
    {
        return {
            .normal = {33, 98, 170, 255},
            .hovered = {38, 119, 201, 255},
            .pressed = {19, 65, 120, 255}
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

    /// @return Muted captions for the inspector's left column.
    inline UI::TextStyle caption() { return {.font = AppFonts::regular(14), .colour = {188, 202, 222, 255}}; }

    /// @return Section headings within the inspector.
    inline UI::TextStyle section() { return {.font = AppFonts::heading(14), .colour = {130, 208, 255, 255}}; }
}
