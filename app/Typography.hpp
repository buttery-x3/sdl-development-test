/**
 * @file
 * @brief Sandbox typeface and size choices for the framework's text roles.
 * @ingroup sandbox
 */
#pragma once

#include "Resources.hpp"
#include "../framework/UI/Typography.hpp"

/** @brief Defines the sandbox typography using loaded application fonts.
 *  @ingroup sandbox
 */
namespace AppTypography
{
    /**
     * @brief Build the sandbox defaults once the core resources are loaded.
     * @return Regular body and button text with semibold window titles.
     */
    inline UI::Typography create()
    {
        return {
            .body = {.font = AppFonts::regular(15)},
            .windowTitle = {.font = AppFonts::heading(14)},
            .button = {} // Inherit the body style.
        };
    }
}
