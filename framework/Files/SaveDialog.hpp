/**
 * @file
 * @brief Save an owned document through the host platform.
 * @ingroup file_access
 */
#pragma once

#include "DialogRequest.hpp"

// The caller supplies the finished bytes. Neither platform needs access to the live editor.
namespace Files
{
    /**
     * @brief Save one document at a time from the application thread.
     * @ingroup file_access
     * Windows asks for a destination and reports the write result. Web requests a
     * download during the user gesture and cannot observe its eventual outcome.
     * Destroying the dialog suppresses notification, but does not cancel a save.
     * @code
     * dialog.completed.subscribe(*this, &Editor::onSaved);
     * dialog.save(Files::Document::fromText("Scene.json", json), {
     *     .title = "Save scene", .filters = {{.name = "JSON", .extensions = {"json"}}}
     * });
     * @endcode
     */
    class SaveDialog
    {
    public:
        /// Browser downloads use the document name and ignore native picker hints.
        struct Options
        {
            std::string title; ///< Optional native caption.
            std::vector<FileFilter> filters; ///< Optional extension groups for the native picker.
        };

        Events::Signal<const SaveResult&> completed; ///< Borrow the result during main-thread emission.

        /**
         * @brief Submit a snapshot directly from a user interaction.
         * @param document Owns the suggested filename and exact bytes to write, including empty files.
         * @param options Optional native picker settings.
         * @return False if already pending. True means accepted, including a deferred failure.
         * @note Passing an rvalue transfers it even if busy. Check pending() before expensive work.
         */
        bool save(Document document, Options options = {});

        /// @return True until the queued result begins delivery.
        [[nodiscard]] bool pending() const { return !active.expired(); }

    private:
        std::weak_ptr<Internal::DialogRequest<SaveResult>::Emitter> active; ///< Observes this save only.
    };
}

#ifdef __EMSCRIPTEN__
#include "WebSaveDialog.hpp"
#else
#include "NativeSaveDialog.hpp"
#endif

inline bool Files::SaveDialog::save(Document document, Options options)
{
    if (pending())
        return false;

#ifdef __EMSCRIPTEN__
    using Request = Internal::WebSaveRequest;
#else
    using Request = Internal::NativeSaveRequest;
#endif
    auto request = std::make_unique<Request>();
    request->target = std::make_shared<Request::Emitter>(completed.emitter());
    active = request->target;
    Request::start(std::move(request), std::move(document), std::move(options));
    return true;
}
