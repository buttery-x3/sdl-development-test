/**
 * @file
 * @brief Appearance and spacing for individual widgets.
 * @ingroup ui
 */
#pragma once

#include "Layout.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <optional>

// A theme selects these styles. A local style override affects only the widget that requested it.
namespace UI
{
    /**
     * @brief Borrowed font variant and per-text colour. Keep fonts alive until all users are gone.
     * @ingroup ui
     */
    struct TextStyle
    {
        TTF_Font* font = nullptr; ///< Required loaded font including size and decorations.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA, with alpha 0 transparent and 255 opaque.
    };

    /**
     * @brief Appearance of an ordinary panel. Padding affects inside-aligned children.
     * @ingroup ui
     */
    struct PanelStyle
    {
        Insets padding = {}; ///< Interior margins in canvas units.
        SDL_Color background = {40, 50, 65, 255}; ///< Fill including opacity.
    };

    /**
     * @brief Caption, interior spacing and background colours for the button's interaction states.
     * @ingroup ui
     */
    struct ButtonStyle
    {
        std::optional<TextStyle> textStyle = {}; ///< Complete caption style. Omit to inherit the theme role.
        Insets padding = Insets::symmetric({.horizontal = 16, .vertical = 5}); ///< Insets around the centred caption.
        SDL_Color normal   = {39, 66, 106, 255}; ///< Idle.
        SDL_Color hovered  = {55, 90, 140, 255}; ///< Pointer inside.
        SDL_Color pressed  = {25, 45, 75, 255};  ///< Left button held inside.
        SDL_Color disabled = {55, 60, 70, 255};  ///< Activation disabled.
        SDL_Color selected = {33, 98, 170, 255}; ///< Persistent selection set by the owner.
        SDL_Color selectedHovered = {38, 119, 201, 255}; ///< Pointer over a selected button.
    };

    /**
     * @brief Single-line field appearance. Focus takes precedence over hover.
     * @ingroup ui
     */
    struct TextInputStyle
    {
        std::optional<TextStyle> textStyle = {}; ///< Complete field style. Omit to inherit the theme role.
        Insets padding = Insets::symmetric({.horizontal = 6, .vertical = 4}); ///< Space around the text and insertion caret.
        SDL_Color normal = {23, 30, 42, 255}; ///< Idle background.
        SDL_Color hovered = {30, 42, 59, 255}; ///< Background under the pointer.
        SDL_Color focused = {20, 33, 51, 255}; ///< Background during editing.
        SDL_Color focusBorder = {103, 184, 246, 255}; ///< One-pixel outline while focused.
        SDL_Color caret = {255, 255, 255, 255}; ///< Blinking insertion marker.
        SDL_Color selection = {38, 91, 153, 255}; ///< Highlight behind selected text while focused.
        SDL_Color invalidBorder = {255, 121, 99, 255}; ///< Overrides the focus outline for invalid drafts.
    };

    /**
     * @brief Appearance and layout of a window's frame. Content widgets select their own styles.
     * @ingroup ui
     */
    struct WindowStyle
    {
        std::optional<TextStyle> titleTextStyle = {}; ///< Complete title style. Omit to inherit the theme role.
        float titleHeight = 32; ///< Height of the bar above the content in canvas units.
        Insets titlePadding = Insets::symmetric({.horizontal = 8, .vertical = 0}); ///< Right margin separates title and controls when present.
        SDL_Color titleBackground = {39, 66, 106, 255}; ///< Title bar fill.
        SDL_Color background = {40, 50, 65, 255}; ///< Window fill behind the content.
        Insets padding = {}; ///< Margins around the content below the bar.
        float closeSize = 30; ///< Shared square size for title controls, limited to the padded bar height.
        /// A separate button style. An omitted caption style follows the window title.
        ButtonStyle closeButton = {
            .padding = {},
            .normal = {0, 0, 0, 0},
            .hovered = {190, 55, 65, 255},
            .pressed = {140, 35, 45, 255}
        };
        /// Collapse and expand share a neutral button style and inherit the title font by default.
        ButtonStyle collapseButton = {
            .padding = {},
            .normal = {0, 0, 0, 0},
            .hovered = {255, 255, 255, 40},
            .pressed = {0, 0, 0, 50}
        };
    };
}
