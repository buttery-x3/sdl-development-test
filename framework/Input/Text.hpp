/**
 * @file
 * @brief UTF-8 text committed or being composed by the host input method.
 * @ingroup input
 */
#pragma once

#include <SDL3/SDL_stdinc.h>
#include <string_view>

// A field inserts committed text. Composition updates describe temporary input from the host.
namespace Input
{
    /**
     * @brief Only committed text belongs in the document. Editing replaces the temporary preview.
     * @ingroup input
     */
    enum class TextAction { Committed, Editing };

    /**
     * @ingroup input
     * @brief One UTF-8 chunk, independent of physical keys and keyboard repeat.
     * @warning SDL owns the bytes for this dispatch. Copy value before retaining it.
     */
    struct Text
    {
        TextAction action; ///< Completed input or an in-progress composition update.
        std::string_view value; ///< UTF-8 bytes. Empty editing text clears the preview.
        Sint32 start = -1; ///< Selection start within the composition in SDL character units, or -1 if unknown.
        Sint32 length = -1; ///< Selected character count, not a byte count, or -1 if unknown.
    };
}
