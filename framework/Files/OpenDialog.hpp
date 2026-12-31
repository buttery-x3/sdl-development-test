/**
 * @file
 * @brief Select and read local files into owned documents.
 * @ingroup file_access
 */
#pragma once

#include "DialogTypes.hpp"
#include "../Async/CompletionQueue.hpp"
#include "../Events/Signal.hpp"
#include <memory>

// The application owns the dialog. Each platform owns its outstanding callback data.
namespace Files
{
    /**
     * @brief Reusable main-thread picker with one outstanding selection per instance.
     * @ingroup file_access
     * A successful result owns every selected file in platform order. A failed read
     * discards the entire selection. Destroying this object abandons delivery without
     * closing the platform picker. Keep the dialog alive to receive its result.
     * @code
     * dialog.completed.subscribe(*this, &Editor::onFiles);
     * dialog.open({.title = "Open scene", .filters = {{.name = "Scenes", .extensions = {"json"}}}});
     * @endcode
     */
    class OpenDialog
    {
    public:
        /// Platform hints for one selection. Always validate the contents independently.
        struct Options
        {
            std::string title; ///< Optional native caption. Browsers control their own title.
            std::vector<FileFilter> filters; ///< Empty allows all files. Web combines the extensions.
            bool allowMultiple = false; ///< Permit more than one file in the same selection.
        };

        static constexpr std::size_t maxBytes = 8 * 1024 * 1024; ///< Total content bytes per selection.
        static constexpr std::size_t maxFiles = 128; ///< Maximum documents per selection, including empty ones.

        Events::Signal<const OpenResult&> completed; ///< Borrow the result during main-thread emission.

        /**
         * @brief Start a picker directly from a user interaction, especially on the web.
         * @param options Settings copied for this request.
         * @return False if already pending. True accepts a request, including a deferred error.
         * @note Completion runs through the host queue even for cancellation or immediate failure.
         */
        bool open(Options options);

        /// @return True until delivery begins, including while the result waits in the queue.
        [[nodiscard]] bool pending() const { return !active.expired(); }

    private:
        std::weak_ptr<Events::Signal<const OpenResult&>::Emitter> active; ///< Observes the outstanding request.
    };

    // Both platforms transfer ownership to their callback, which never borrows the dialog.
    namespace Internal
    {
        /// @brief Own one selection until its callback hands the result to the main thread.
        /// @ingroup file_access
        struct OpenRequest
        {
            using Emitter = Events::Signal<const OpenResult&>::Emitter; ///< Weak signal endpoint.
            Async::CompletionQueue::Sender queue = Async::completions.sender(); ///< Rejects late posts after shutdown.
            std::shared_ptr<Emitter> target; ///< Last owner releases the pending flag before emission.
            std::vector<Document> documents; ///< Files accumulated in selection order.

            /**
             * @brief Transfer the result without retaining the signal owner.
             * @param result Owned outcome to deliver once. Queue shutdown discards it.
             */
            void finish(OpenResult result) noexcept
            {
                // A rejected post releases the endpoint too. Never fall back to inline delivery.
                (void)queue.post([endpoint = std::move(target), result = std::move(result)]() mutable {
                    auto notify = *endpoint;
                    endpoint.reset();
                    notify.emit(result);
                });
            }
        };
    }
}

#ifdef __EMSCRIPTEN__
#include "WebOpenDialog.hpp"
#else
#include "NativeOpenDialog.hpp"
#endif

inline bool Files::OpenDialog::open(Options options)
{
    if (pending())
        return false;

#ifdef __EMSCRIPTEN__
    using Request = Internal::WebOpenRequest;
#else
    using Request = Internal::NativeOpenRequest;
#endif
    auto request = std::make_unique<Request>();
    request->target = std::make_shared<Internal::OpenRequest::Emitter>(completed.emitter());
    active = request->target;
    Request::start(std::move(request), std::move(options));
    return true;
}
