/**
 * @file
 * @brief Text appearance and application-supplied defaults for UI widgets.
 * @ingroup ui
 */
#pragma once

#include <SDL3_ttf/SDL_ttf.h>

namespace UI
{
    /** @addtogroup ui
     *  @{
     */

    /**
     * @brief A borrowed font variant and a per-text colour.
     * @note The font owner must outlive all widgets and saved options using the style.
     * Colour is copied into each text object and never changes the shared font.
     */
    struct TextStyle
    {
        TTF_Font* font = nullptr; ///< Borrowed font including size and decorations.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA, with alpha 0 transparent and 255 opaque.
    };

    /**
     * @brief Default styles for built-in controls. Only the body font is required.
     * @see setTypography()
     */
    struct Typography
    {
        TextStyle body = {};        ///< Default for standalone labels.
        TextStyle windowTitle = {}; ///< Window title and its close glyph.
        TextStyle button = {};      ///< Button captions.
    };

    /** @} */

    namespace Internal
    {
        /// Resolved snapshots for new widget options. Fonts remain owned by their resources.
        inline Typography currentTypography{};
    }

    /** @addtogroup ui
     *  @{
     */

    /**
     * @brief Install defaults after loading fonts, before constructing widget options.
     * @param defaults Roles without a font inherit the entire body style, including colour.
     * @return False if the body font is missing. The previous settings remain active.
     * @note Existing options and widgets retain their snapshots.
     * @code
     * UI::setTypography({.body = {.font = AppFonts::regular(15)}});
     * @endcode
     */
    inline bool setTypography(Typography defaults)
    {
        if (!defaults.body.font)
            return SDL_SetError("UI typography requires a body font");
        if (!defaults.windowTitle.font)
            defaults.windowTitle = defaults.body;
        if (!defaults.button.font)
            defaults.button = defaults.body;
        Internal::currentTypography = defaults;
        return true;
    }

    /// @return Active defaults. Copy a style to keep a snapshot across subsequent changes.
    inline const Typography& typography() { return Internal::currentTypography; }

    /// Clear borrowed defaults after destroying widgets and before unloading their fonts.
    inline void resetTypography() { Internal::currentTypography = {}; }

    /** @} */
}
