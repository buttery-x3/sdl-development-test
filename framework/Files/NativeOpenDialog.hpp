/**
 * @file
 * @brief SDL implementation included by OpenDialog.hpp for desktop builds.
 * @ingroup file_access
 */
#pragma once

#include "../Graphics/Graphics.hpp"

// Keep filter pointers valid across the native picker and copy all data before returning to SDL.
namespace Files::Internal
{
    /// @brief Storage handed to SDL until its one selection callback.
    /// @ingroup file_access
    struct NativeOpenRequest : OpenRequest
    {
        OpenDialog::Options options; ///< Owns the filter labels.
        std::vector<std::string> patterns; ///< Semicolon-separated SDL extension lists.
        std::vector<SDL_DialogFileFilter> filters; ///< Borrows stable labels and patterns.

        /**
         * @brief Launch the native picker with the editor window as modal parent.
         * @param request Ownership passes to the callback even if SDL calls it immediately.
         * @param settings Native title, filters and multiple selection policy.
         */
        static void start(std::unique_ptr<NativeOpenRequest> request, OpenDialog::Options settings)
        {
            request->options = std::move(settings);
            const auto& options = request->options;
            request->patterns.reserve(options.filters.size());
            for (const auto& filter : options.filters)
            {
                auto& pattern = request->patterns.emplace_back();
                for (const auto& extension : filter.extensions)
                {
                    if (extension.empty())
                        continue;
                    if (!pattern.empty())
                        pattern += ';';
                    pattern += extension;
                }
                if (!pattern.empty())
                    request->filters.push_back({filter.name.c_str(), pattern.c_str()});
            }

            const auto props = SDL_CreateProperties();
            if (!props ||
                !SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, Graphics::window()) ||
                !SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, options.allowMultiple) ||
                (!options.title.empty() && !SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, options.title.c_str())) ||
                (!request->filters.empty() &&
                 (!SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, request->filters.data()) ||
                  !SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, request->filters.size()))))
            {
                Error error{SDL_GetError()};
                if (props)
                    SDL_DestroyProperties(props);
                request->finish(OpenResult{std::move(error)});
                return;
            }
            SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, selected, request.release(), props);
            SDL_DestroyProperties(props);
        }

        /**
         * @brief Read the selection on SDL's callback thread without accessing the UI.
         * @param data Request transferred by start().
         * @param paths Borrowed UTF-8 paths, empty on cancellation or null on failure.
         */
        static void SDLCALL selected(void* data, const char* const* paths, int) noexcept
        {
            std::unique_ptr<NativeOpenRequest> request(static_cast<NativeOpenRequest*>(data));
            try
            {
                request->finish(request->read(paths));
            }
            catch (...)
            {
                // No C++ exceptions may escape SDL's callback.
                request->finish(OpenResult{Error{"Read failed"}});
            }
        }

        /**
         * @brief Bound allocation before reading each file, including zero-byte documents.
         * @param paths SDL's null-terminated list, valid only inside selected().
         * @return All documents or a single failure or cancellation.
         */
        OpenResult read(const char* const* paths)
        {
            if (!paths)
                return OpenResult{Error{SDL_GetError()}};
            if (!*paths)
                return OpenResult{Cancelled{}};

            auto remaining = OpenDialog::maxBytes;
            for (; *paths; ++paths)
            {
                if (documents.size() >= OpenDialog::maxFiles)
                    return OpenResult{Error{"Too many selected files"}};
                const std::string_view path(*paths);
                Document file{.name = std::string(path.substr(path.find_last_of("/\\") + 1)), .contents = {}};
                std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> stream(SDL_IOFromFile(*paths, "rb"), SDL_CloseIO);
                if (!stream)
                    return OpenResult{Error{file.name + ": " + SDL_GetError()}};
                const auto size = SDL_GetIOSize(stream.get());
                if (size < 0)
                    return OpenResult{Error{file.name + ": cannot determine file size"}};
                if (static_cast<Uint64>(size) > remaining)
                    return OpenResult{Error{"Selection exceeds the total file size limit"}};
                file.contents.resize(static_cast<std::size_t>(size));
                if (size && SDL_ReadIO(stream.get(), file.contents.data(), file.contents.size()) != file.contents.size())
                    return OpenResult{Error{file.name + ": incomplete read"}};
                remaining -= file.contents.size();
                documents.push_back(std::move(file));
            }
            return OpenResult{std::move(documents)};
        }
    };
}
