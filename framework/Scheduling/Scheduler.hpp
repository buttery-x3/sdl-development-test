/**
 * @file
 * @brief Named member callbacks dispatched at explicit frame boundaries.
 * @ingroup scheduling
 */
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <source_location>
#include <string>
#include <utility>

/** @defgroup scheduling Scheduling
 *  @brief Register work once and request it when needed on the main thread.
 */

/**
 * @brief Single-threaded task registry shared by the application and framework.
 * @ingroup scheduling
 */
namespace Scheduling
{
    /**
     * @brief Dispatch points in SDL_AppIterate, in execution order.
     * @ingroup scheduling
     */
    enum class Phase { BeginFrame, PreUpdate, PostUpdate, PreRender, EndFrame };

    /**
     * @brief Debug name and execution boundary for a persistent registration.
     * @ingroup scheduling
     */
    struct TaskOptions
    {
        /// Human-readable label. Different owners may use the same name.
        std::string name;
        /// Phase at which pending requests run.
        Phase phase;
    };

    /**
     * @brief Scheduler-owned records and FIFO queues of non-owning task IDs.
     * @ingroup scheduling
     */
    namespace Internal
    {
        /// A fresh ID prevents a stale request from targeting a replacement task.
        /// @ingroup scheduling
        using TaskID = std::uint64_t;

        /// Inspect this record at dispatch to trace a callback to its caller.
        /// @ingroup scheduling
        struct Task
        {
            TaskOptions options;                    ///< Name and phase.
            std::function<void()> callback;         ///< Borrows the target object.
            std::source_location registeredFrom;    ///< Registration site.
            std::source_location requestedFrom{};   ///< First request in the current batch.
            bool pending = false;                   ///< Already queued for execution.
        };

        inline TaskID nextID = 1;                       ///< Zero denotes an empty registration.
        inline std::map<TaskID, Task> tasks;             ///< Live registrations.
        inline std::map<Phase, std::deque<TaskID>> queues; ///< Pending IDs by phase.
    }

    class TaskRegistration;

    template<typename T>
    [[nodiscard]] TaskRegistration registerTask(TaskOptions options, T* owner, void (T::*method)(),
                                               std::source_location from = std::source_location::current());

    /**
     * @ingroup scheduling
     * @brief Move-only owner of a scheduler registration.
     * @warning Keep the target at a stable address until the registration is
     * released. Store the registration on its target to tie their lifetimes together.
     */
    class TaskRegistration
    {
    public:
        /// Start empty, ready for assignment during application initialisation.
        TaskRegistration() = default;

        /// Remove this registration and invalidate any outstanding request.
        ~TaskRegistration() { reset(); }

        /**
         * @brief Transfer cancellation responsibility to this handle.
         * @param other Registration to take, leaving it empty.
         */
        TaskRegistration(TaskRegistration&& other) noexcept
            : id(std::exchange(other.id, 0)) {}

        /**
         * @brief Cancel the current task and take ownership of another.
         * @param other Registration to transfer.
         * @return This registration.
         */
        TaskRegistration& operator=(TaskRegistration&& other) noexcept
        {
            if (this != &other)
            {
                reset();
                id = std::exchange(other.id, 0);
            }
            return *this;
        }

        /// Cancel future calls. A callback already on the stack finishes normally.
        void reset()
        {
            if (id)
                Internal::tasks.erase(std::exchange(id, 0));
        }

        /**
         * @brief Queue one execution at the next dispatch of this task's phase.
         * @param from Call site, captured automatically for debugging.
         * @return True if newly queued. Empty and already pending registrations return false.
         */
        bool request(std::source_location from = std::source_location::current()) const
        {
            auto it = Internal::tasks.find(id);
            if (it == Internal::tasks.end() || it->second.pending)
                return false;

            auto& task = it->second;
            Internal::queues[task.options.phase].push_back(id);
            task.requestedFrom = from;
            task.pending = true;
            return true;
        }

    private:
        /// Registry key held until reset or transfer. Zero means no registration.
        Internal::TaskID id = 0;

        /**
         * @brief Take responsibility for cancelling a newly registered task.
         * @param id Live registry key assigned by registerTask().
         */
        explicit TaskRegistration(Internal::TaskID id) : id(id) {}

        template<typename T>
        friend TaskRegistration registerTask(TaskOptions, T*, void (T::*)(), std::source_location);
    };

    /** @addtogroup scheduling
     *  @{
     */

    /**
     * @brief Bind a named task to a member function without queuing it.
     * @tparam T Class that implements the callback.
     * @param options Debug name and execution phase.
     * @param owner Borrowed instance at a stable address.
     * @param method Parameterless member function to invoke.
     * @param from Registration site captured automatically.
     * @return A move-only registration, empty if owner or method is null.
     * @code
     * timingTask = Scheduling::registerTask({"Frame statistics", Scheduling::Phase::PostUpdate},
     *                                       this, &App::logTiming);
     * timingTask.request();
     * @endcode
     */
    template<typename T>
    [[nodiscard]] TaskRegistration registerTask(TaskOptions options, T* owner, void (T::*method)(),
                                               std::source_location from)
    {
        if (!owner || !method)
            return {};

        const auto id = Internal::nextID++;
        Internal::tasks.emplace(id, Internal::Task{
            std::move(options), [owner, method]() { (owner->*method)(); }, from
        });
        return TaskRegistration(id);
    }

    /**
     * @brief Run live tasks in request order, once per queued ID.
     * Requests made during this phase wait for its next execution. A registration
     * cancelled before its turn leaves a stale ID that dispatch safely skips.
     * @param phase Frame boundary reached by the host.
     * @pre Only the main loop dispatches phases. Callbacks can request or cancel work.
     */
    inline void executePhase(Phase phase)
    {
        auto& queue = Internal::queues[phase];
        // Requests made during this pass wait for the next visit to this phase.
        const auto count = queue.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto id = queue.front();
            queue.pop_front();
            auto it = Internal::tasks.find(id);
            if (it == Internal::tasks.end())
                continue;

            auto& task = it->second;
            task.pending = false;
            // Keep the callable alive even if it unregisters itself during execution.
            auto callback = task.callback;
            callback();
        }
    }

    /** @} */
}
