/**
 * @file
 * @brief Combine reusable styles into the sandbox theme.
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
}
