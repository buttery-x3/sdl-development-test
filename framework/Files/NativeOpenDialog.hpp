/**
 * @file
 * @brief SDL implementation included by OpenDialog.hpp for desktop builds.
 * @ingroup file_access
 */
#pragma once

#include "NativeDialog.hpp"

// Keep filter pointers valid across the native picker and copy all data before returning to SDL.
namespace Files::Internal
{
    /// @brief Storage handed to SDL until its one selection callback.
    /// @ingroup file_access
    struct NativeOpenRequest : OpenRequest
    {
        NativeDialog dialog; ///< Storage borrowed by SDL until selected().

        /**
         * @brief Launch the native picker with the editor window as modal parent.
         * @param request Ownership passes to the callback even if SDL calls it immediately.
         * @param settings Native title, filters and multiple selection policy.
         */
        static void start(std::unique_ptr<NativeOpenRequest> request, OpenDialog::Options settings)
        {
            const auto props = request->dialog.properties(settings.title, std::move(settings.filters), settings.allowMultiple);
            if (!props)
            {
                request->finish(OpenResult{Error{SDL_GetError()}});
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
