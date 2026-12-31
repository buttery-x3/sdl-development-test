/**
 * @file
 * @brief Shared main-thread delivery for platform file pickers.
 * @ingroup file_access
 */
#pragma once

#include "DialogTypes.hpp"
#include "../Async/CompletionQueue.hpp"
#include "../Events/Signal.hpp"
#include <memory>

// Only the application thread emits signals. A platform callback may post from any thread.
namespace Files::Internal
{
    /**
     * @brief Keep a dialog pending from launch until main-thread delivery begins.
     * @ingroup file_access
     * @tparam Result Owned OpenResult or SaveResult sent to subscribers.
     */
    template<class Result>
    struct DialogRequest
    {
        using Emitter = Events::Signal<const Result&>::Emitter; ///< Weak signal endpoint.
        Async::CompletionQueue::Sender queue = Async::completions.sender(); ///< Rejects late posts after shutdown.
        std::shared_ptr<Emitter> target; ///< The dialog observes this endpoint through a weak pointer.

        /**
         * @brief Transfer one result to the host without retaining the dialog.
         * @param result Owned outcome. A rejected post releases the pending flag without delivery.
         */
        void finish(Result result) noexcept
        {
            (void)queue.post([endpoint = std::move(target), result = std::move(result)]() mutable {
                auto notify = *endpoint;
                // A listener may immediately start another request on this dialog.
                endpoint.reset();
                notify.emit(result);
            });
        }
    };
}
