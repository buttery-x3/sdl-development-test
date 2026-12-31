#include "../framework/Async/CompletionQueue.hpp"
#include "../framework/Scheduling/Scheduler.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#ifndef __EMSCRIPTEN__
#include <array>
#include <atomic>
#include <thread>
#endif

/// Keep checks active even in release builds.
static void check(bool condition)
{
    if (!condition)
        std::abort();
}

/// Record when scheduled work actually executes.
struct Receiver
{
    int calls = 0; ///< Number of scheduled invocations.
    /// Count one BeginFrame execution.
    void run() { ++calls; }
};

/// Test snapshot ordering and the boundary between delivery and scheduling.
static void checkFrames()
{
    Async::CompletionQueue queue;
    auto sender = queue.sender();
    Receiver receiver;
    auto task = Scheduling::registerTask({"Completion test", Scheduling::Phase::BeginFrame},
                                         &receiver, &Receiver::run);
    std::string order;
    check(!sender.post(std::function<void()>{}));
    check(sender.post([&] {
        order += 'a';
        check(task.request());
        check(sender.post([&] { order += 'c'; }));
        try
        {
            queue.collect();
            check(false);
        }
        catch (const std::logic_error&) {}
    }));
    check(sender.post([&] {
        order += 'b';
        check(!task.request());
    }));
    check(order.empty());
    queue.collect();
    check(order == "ab" && receiver.calls == 0);
    Scheduling::executePhase(Scheduling::Phase::BeginFrame);
    check(receiver.calls == 1);
    queue.collect();
    check(order == "abc");
    check(sender.post([&] { check(task.request()); }));
    queue.collect();
    task.reset();
    Scheduling::executePhase(Scheduling::Phase::BeginFrame);
    check(receiver.calls == 1);
}

/// Check error propagation, shutdown during delivery and submissions after destruction.
static void checkLifetime()
{
    Async::CompletionQueue queue;
    auto sender = queue.sender();
    check(sender.post([] { throw std::runtime_error("delivery"); }));
    check(sender.post([] { check(false); }));
    try
    {
        queue.collect();
        check(false);
    }
    catch (const std::runtime_error&) {}

    auto token = std::make_shared<int>(1);
    check(sender.post([&] {
        check(sender.post([token] { check(false); }));
        queue.close();
        check(token.use_count() == 1);
    }));
    check(sender.post([] { check(false); }));
    queue.collect();
    check(!sender.post([] {}));
    queue.collect();
    auto expired = Async::CompletionQueue{}.sender();
    check(!expired.post([] {}));
}

#ifndef __EMSCRIPTEN__
/// Exercise real concurrent producers only in the standalone native test.
static void checkProducers()
{
    Async::CompletionQueue queue;
    const auto mainThread = std::this_thread::get_id();
    constexpr int count = 5000;
    std::array<std::thread, 4> producers;
    std::array<int, 4> delivered{};
    std::atomic<int> remaining{4};
    for (size_t i = 0; i < producers.size(); ++i)
    {
        producers[i] = std::thread([&, i, sender = queue.sender()] {
            for (int j = 0; j < count; ++j)
                check(sender.post([&, i, j] {
                    check(std::this_thread::get_id() == mainThread);
                    check(delivered[i]++ == j);
                }));
            --remaining;
        });
    }
    while (remaining.load())
        queue.collect();
    for (auto& producer : producers)
        producer.join();
    queue.collect();
    for (int total : delivered)
        check(total == count);
    std::puts("20000 concurrent submissions passed");
}
#endif

/// Run independently of SDL and the editor.
int main()
{
    checkFrames();
    checkLifetime();
#ifndef __EMSCRIPTEN__
    checkProducers();
#endif
    std::puts("Completion queue checks passed");
}
