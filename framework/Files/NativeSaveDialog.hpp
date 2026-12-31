/**
 * @file
 * @brief SDL implementation included by SaveDialog.hpp for desktop builds.
 * @ingroup file_access
 */
#pragma once

#include "NativeDialog.hpp"

// The native callback borrows a destination path and owns everything needed to write it.
namespace Files::Internal
{
    /// @brief Keep a snapshot alive until SDL returns a destination or cancellation.
    /// @ingroup file_access
    struct NativeSaveRequest : DialogRequest<SaveResult>
    {
        Document snapshot; ///< Exact bytes supplied when the user invoked Save.
        NativeDialog dialog; ///< Storage borrowed by SDL until selected().

        /**
         * @brief Suggest the document name and transfer the request to SDL.
         * @param request Callback state released even if SDL calls back immediately.
         * @param document Contents retained until the picker finishes.
         * @param settings Native caption and extension groups.
         */
        static void start(std::unique_ptr<NativeSaveRequest> request, Document document, SaveDialog::Options settings)
        {
            request->snapshot = std::move(document);
            const auto props = request->dialog.properties(settings.title, std::move(settings.filters),
                                                          false, request->snapshot.name);
            if (!props)
            {
                request->finish(SaveResult{Error{SDL_GetError()}});
                return;
            }
            SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_SAVEFILE, selected, request.release(), props);
            SDL_DestroyProperties(props);
        }

        /**
         * @brief Write on SDL's callback thread and post the outcome to the application thread.
         * @param data Request handed to SDL by start().
         * @param paths Borrowed destination, empty for cancellation or null on failure.
         */
        static void SDLCALL selected(void* data, const char* const* paths, int) noexcept
        {
            std::unique_ptr<NativeSaveRequest> request(static_cast<NativeSaveRequest*>(data));
            try
            {
                if (!paths)
                    request->finish(SaveResult{Error{SDL_GetError()}});
                else if (!*paths)
                    request->finish(SaveResult{Cancelled{}});
                else
                    request->finish(request->write(*paths));
            }
            catch (...)
            {
                request->finish(SaveResult{Error{"Save failed"}});
            }
        }

        /**
         * @brief Replace the chosen file directly, checking both byte count and final close.
         * @param path UTF-8 destination selected by the user.
         * @return Confirmed write or error. A failed write can leave a partial file.
         */
        SaveResult write(const char* path) const
        {
            auto* stream = SDL_IOFromFile(path, "wb");
            if (!stream)
                return SaveResult{Error{SDL_GetError()}};
            const auto& bytes = snapshot.contents;
            const auto written = bytes.empty() ? 0 : SDL_WriteIO(stream, bytes.data(), bytes.size());
            if (!SDL_CloseIO(stream))
                return SaveResult{Error{SDL_GetError()}};
            if (written != bytes.size())
                return SaveResult{Error{"Incomplete file write"}};
            return SaveResult{Saved{}};
        }
    };
}
