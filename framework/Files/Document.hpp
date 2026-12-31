/**
 * @file
 * @brief Named file contents independent of platform storage.
 * @ingroup file_access
 */
#pragma once

#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/**
 * @defgroup file_access Files
 * Exchange owned documents and distinguish the outcomes of opening and saving files.
 */

/**
 * @brief Represent files in memory without requiring a filesystem path or platform handle.
 * @ingroup file_access
 */
namespace Files
{
    /**
     * @brief Own a filename and its exact bytes, including any embedded zeroes.
     * @ingroup file_access
     * Readers interpret the format. A document carries no permission to reopen or
     * overwrite its source. Empty files are valid.
     * @code
     * auto file = Files::Document::fromText("Sparks.scene.json",
     *     Framework::SceneSerialization::write(scene));
     * auto restored = Framework::SceneSerialization::read(file.text(), catalogue);
     * @endcode
     */
    struct Document
    {
        std::string name; ///< UTF-8 filename including extension, used as a suggestion on save.
        std::vector<std::byte> contents; ///< Complete file data with no added terminator.

        /**
         * @brief View all bytes as characters without copying, decoding or validating them.
         * @return Borrowed view. Keep the document alive and its storage unchanged during use.
         */
        [[nodiscard]] std::string_view text() const
        {
            if (contents.empty())
                return {};
            return {reinterpret_cast<const char*>(contents.data()), contents.size()};
        }

        /**
         * @brief Copy text into independent storage without changing encoding or line endings.
         * @param name Filename including extension.
         * @param text Exact character range to copy, which may be empty.
         * @return Document safe to retain after the source text is released.
         */
        [[nodiscard]] static Document fromText(std::string name, std::string_view text)
        {
            Document file{std::move(name), std::vector<std::byte>(text.size())};
            if (!text.empty())
                std::memcpy(file.contents.data(), text.data(), text.size());
            return file;
        }
    };
}
