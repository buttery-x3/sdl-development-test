#include "../framework/Async/CompletionQueue.hpp"
#include "../framework/Events/Signal.hpp"
#include "../framework/Scheduling/Scheduler.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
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

/// Model a dialog that owns its completion signal.
struct Dialog
{
    Events::Signal<const std::string&> completed; ///< Borrow the queued result during emission.
};

/// Model a window with automatically managed subscriptions.
struct Window : Events::Subscriber
{
    std::string received; ///< Results delivered while this recipient exists.

    /**
     * @brief Record the result before the queued callback releases its copy.
     * @param value Owned by the queued callback.
     */
    void receive(const std::string& value) { received += value; }
};

/// Queue first, subscribe second and retire either or both endpoints before delivery.
static void checkEmitterLifetime()
{
    Async::CompletionQueue queue;
    for (bool destroyDialog : {false, true})
    {
        for (bool destroyWindow : {false, true})
        {
            auto dialog = std::make_unique<Dialog>();
            auto window = std::make_unique<Window>();
            bool collected = false;
            int calls = 0;
            check(queue.sender().post([notify = dialog->completed.emitter(),
                                       result = std::string("scene.json"), &collected] {
                collected = true;
                notify.emit(result);
            }));
            dialog->completed.subscribe(*window, &Window::receive);
            dialog->completed.subscribe(*window, [&calls](const auto&) { ++calls; });
            Window other;
            dialog->completed.subscribe(other, &Window::receive);
            if (destroyDialog)
                dialog.reset();
            if (destroyWindow)
                window.reset();
            check(!collected && calls == 0);
            queue.collect();
            check(collected && calls == (!destroyDialog && !destroyWindow));
            check(other.received == (destroyDialog ? "" : "scene.json"));
            if (window)
                check(window->received == other.received);
        }
    }
}

/// Verify dispatch observes removals immediately and additions on the next emission.
static void checkEmitterDispatch()
{
    auto signal = std::make_unique<Events::Signal<>>();
    auto notify = signal->emitter();
    std::string order;
    Events::Connection removed, added;
    auto first = signal->connect([&] {
        order += 'a';
        removed.disconnect();
        if (!added.connected())
            added = signal->connect([&] { order += 'c'; });
    });
    removed = signal->connect([] { check(false); });
    auto second = signal->connect([&] { order += 'b'; });
    notify.emit();
    check(order == "ab");
    signal->emit();
    check(order == "ababc");
    auto destroy = signal->connect([&] {
        signal.reset();
        order += 'd';
    });
    auto skipped = signal->connect([] { check(false); });
    notify.emit();
    notify.emit();
    check(order == "ababcabcd" && !first.connected());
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
    Events::Signal<size_t, int> submitted;
    auto connection = submitted.connect([&](size_t i, int j) {
        check(std::this_thread::get_id() == mainThread);
        check(delivered[i]++ == j);
    });
    std::atomic<int> remaining{4};
    for (size_t i = 0; i < producers.size(); ++i)
    {
        producers[i] = std::thread([&, i, sender = queue.sender(), notify = submitted.emitter()] {
            for (int j = 0; j < count; ++j)
                check(sender.post([notify, i, j] { notify.emit(i, j); }));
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
    checkEmitterLifetime();
    checkEmitterDispatch();
    std::puts("Signal emitter lifetime and dispatch checks passed");
#ifndef __EMSCRIPTEN__
    checkProducers();
#endif
    std::puts("Completion queue checks passed");
}
