/**
 * @file
 * @brief Combine reusable styles into sandbox themes.
 * @ingroup sandbox
 */
#pragma once

#include "Styles.hpp"
#include "../framework/UI/Theme.hpp"

/** @brief Compose sandbox styles from the loaded application resources.
 *  @ingroup sandbox
 */
namespace AppTheme
{
    /// @return Canvas theme with blue buttons and compact windows.
    inline UI::Theme dark()
    {
        return {
            .label = AppStyles::body(),
            .button = AppStyles::blue(),
            .window = AppStyles::slate()
        };
    }

    /// @return Alternate subtree theme for the right launcher and its spawned windows.
    inline UI::Theme plum()
    {
        return {
            .label = AppStyles::sky(),
            .button = AppStyles::teal(),
            .window = AppStyles::plum(),
            .panel = AppStyles::lavender
        };
    }
}
