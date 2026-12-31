/**
 * @file
 * @brief Shared SDL picker properties and filter storage.
 * @ingroup file_access
 */
#pragma once

#include "DialogTypes.hpp"
#include "../Graphics/Graphics.hpp"

// SDL may borrow filter pointers until the callback, even after releasing the property set.
namespace Files::Internal
{
    /// @brief Keep labels, patterns and SDL descriptors stable inside one native request.
    /// @ingroup file_access
    struct NativeDialog
    {
        std::vector<FileFilter> labels; ///< Own the strings borrowed by the native descriptors.
        std::vector<std::string> patterns; ///< Semicolon-separated SDL extension lists.
        std::vector<SDL_DialogFileFilter> filters; ///< Borrows stable labels and patterns.

        /**
         * @brief Set up the host window, selection policy and optional native hints once.
         * @param title Picker caption, empty for the system default.
         * @param groups File types retained until the native callback.
         * @param many Permit multiple files when opening.
         * @param filename Suggested name for saving, empty for opening.
         * @return Owned property set to destroy after launch, or zero on SDL error.
         */
        SDL_PropertiesID properties(const std::string& title, std::vector<FileFilter> groups,
                                    bool many, const std::string& filename = {})
        {
            labels = std::move(groups);
            patterns.reserve(labels.size());
            for (const auto& filter : labels)
            {
                auto& pattern = patterns.emplace_back();
                for (const auto& extension : filter.extensions)
                {
                    if (extension.empty())
                        continue;
                    if (!pattern.empty())
                        pattern += ';';
                    pattern += extension;
                }
                if (!pattern.empty())
                    filters.push_back({filter.name.c_str(), pattern.c_str()});
            }

            const auto props = SDL_CreateProperties();
            if (!props)
                return 0;
            if (!SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, Graphics::window()) ||
                !SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, many) ||
                (!title.empty() && !SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str())) ||
                (!filename.empty() && !SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, filename.c_str())) ||
                (!filters.empty() &&
                 (!SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters.data()) ||
                  !SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, filters.size()))))
            {
                SDL_DestroyProperties(props);
                return 0;
            }
            return props;
        }
    };
}
