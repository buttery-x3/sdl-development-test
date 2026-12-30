/**
 * @file
 * @brief Combine reusable styles into the sandbox theme.
 * @ingroup app_styling
 */
#pragma once

#include "Styles.hpp"
#include "../../../framework/UI/Theme.hpp"

/**
 * @defgroup app_styling Styling
 * @ingroup app_ui
 * @brief Combine editor colours, fonts and widget styles into the canvas theme.
 */

// Combine reusable styles into the sandbox theme.
namespace Editor
{
    /** @brief Compose sandbox styles from the loaded application resources.
     *  @ingroup app_styling
     */
    namespace Theme
    {
        /** @addtogroup app_styling
         * @{
         */
        /// @return Canvas theme with blue buttons and compact windows.
        inline UI::Theme dark()
        {
            return {
                .label = Styles::body(),
                .button = Styles::blue(),
                .window = Styles::slate()
            };
        }
        /** @} */
    }
}
