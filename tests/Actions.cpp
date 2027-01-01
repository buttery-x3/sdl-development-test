/** @file Verify reflection registration and invocation without starting the editor. */
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Window.hpp"
#include "../framework/UI/TextInput.hpp"
#include "../framework/UI/NumberInput.hpp"
#include "../framework/Reflection/ActionMap.hpp"
#include <cstdio>

namespace
{
    /// @param passed Required invariant in both debug and release builds.
    /// @param message Diagnostic for a failed check.
    void check(bool passed, const char* message)
    {
        if (!passed)
            throw std::runtime_error(message);
    }

    /// Exercise signatures beyond the widgets' single boolean arguments.
    struct Record
    {
        std::string text; ///< Last successful write.

        /// @param type Register a mixed signature alongside a serializable field.
        static void reflect(Reflection::Builder<Record>& type)
        {
            type.property("text", &Record::text);
            type.action("write", &Record::write);
        }

        /// @param prefix Borrowed label.
        /// @param number Nonnegative suffix.
        void write(const std::string& prefix, int number)
        {
            if (number < 0)
                throw std::invalid_argument("Negative suffix");
            text = prefix + std::to_string(number);
        }
    };

    /// Derived registrations must not silently replace inherited actions.
    struct Duplicate : Record
    {
        /// @param type Deliberately reuse the base action key with a different signature.
        static void reflect(Reflection::Builder<Duplicate>& type)
        {
            type.base<Record>();
            type.action("write", &Duplicate::reset);
        }
        /// Never called because registration fails.
        void reset() {}
    };

    /// Check signature matching, separate property lookup and propagation of method errors.
    void signatures()
    {
        Record record;
        auto target = Reflection::view(record);
        const std::string prefix = "Item ";
        check(target.invoke("write", prefix, 3) && record.text == "Item 3", "Mixed signature");
        check(!target.invoke("write", 4, prefix) && !target.invoke("write", prefix, 4.0) &&
              !target.invoke("text") && target.type()->properties().size() == 1, "Argument or property mismatch");
        try
        {
            target.invoke("write", prefix, -1);
            throw std::runtime_error("Method exception swallowed");
        }
        catch (const std::invalid_argument&) {}
        try
        {
            Reflection::typeOf<Duplicate>();
            throw std::runtime_error("Inherited duplicate accepted");
        }
        catch (const std::logic_error&) {}
        std::puts("Action signatures, exceptions and registration checks passed");
    }

    /// Check exact forwarding of typed values and references without an XML loader.
    struct Source
    {
        Events::Signal<const std::string&, int> written; ///< Text and suffix in declared order.
        Events::Signal<> cleared; ///< No arguments.

        /// @param type Expose both notifications for signature checks.
        static void reflect(Reflection::Builder<Source>& type)
        {
            type.signal("written", &Source::written);
            type.signal("cleared", &Source::cleared);
        }
    };

    /// Allow inherited signal lookup to use a real base adjustment.
    struct DerivedSource : Record, Source
    {
        /// @param type Register only the signal-owning base.
        static void reflect(Reflection::Builder<DerivedSource>& type) { type.base<Source>(); }
    };

    /// Reject attempts to override inherited signal names.
    struct DuplicateSignal : Source
    {
        Events::Signal<> extra; ///< Competing event.
        /// @param type Reuse an inherited key deliberately.
        static void reflect(Reflection::Builder<DuplicateSignal>& type)
        {
            type.base<Source>();
            type.signal("written", &DuplicateSignal::extra);
        }
    };

    /// A subscriber can receive an action inherited from a plain reflected base.
    struct Recipient : Events::Subscriber, Record
    {
        /// @param type Combine inherited and local actions.
        static void reflect(Reflection::Builder<Recipient>& type)
        {
            type.base<Record>();
            type.action("reset", &Recipient::reset);
        }
        /// Clear the record on a parameterless notification.
        void reset() { text.clear(); }
    };

    /// Application recipient with no reflection registration.
    struct Commands : Events::Subscriber
    {
        int calls = 0; ///< Calls received through the named method.
        /// Count requests independently of their signal arguments.
        void increment() { ++calls; }
        /// Simulate early cleanup before the recipient itself goes away.
        void reset() { disconnectSubscriptions(); }
    };

    /// Verify late binding in both lifetime orders and reuse ordinary signature validation.
    void applicationActions()
    {
        Source source;
        const auto from = Reflection::view(source);
        Commands owner;
        std::string saved;
        Events::Connection individual;
        {
            Reflection::ActionMap actions;
            actions.add("open", owner, &Commands::increment);
            actions.add("save", owner, [&saved](const std::string& text, int suffix) {
                saved = text + std::to_string(suffix);
            });
            check(actions.invoke("open") && owner.calls == 1, "Direct application method");
            check(actions.invoke("save", std::string("Version "), 1) && saved == "Version 1",
                  "Direct typed application callback");
            check(!actions.invoke("save", std::string("Bad"), 1.0) && !actions.invoke("Open") &&
                  !Reflection::subscribe(from, "cleared", actions, "save") &&
                  !Reflection::subscribe(from, "written", actions, "missing") &&
                  !Reflection::subscribe(from, "missing", actions, "open"), "Invalid application binding");
            try
            {
                actions.add("open", owner, [] {});
                throw std::runtime_error("Duplicate application action accepted");
            }
            catch (const std::logic_error&) {}
            check(Reflection::subscribe(from, "written", actions, "open"), "Application method binding");
            individual = Reflection::connect(from, "written", actions, "save");
        }
        source.written.emit("Scene ", 2);
        check(individual.connected() && owner.calls == 2 && saved == "Scene 2", "Map lifetime leaked into binding");
        individual.disconnect();
        source.written.emit("Ignored ", 3);
        check(owner.calls == 3 && saved == "Scene 2", "Individual application disconnection");

        Reflection::ActionMap persistent;
        persistent.add("early", owner, &Commands::increment);
        owner.reset();
        source.written.emit("Disconnected ", 4);
        check(owner.calls == 3 && !persistent.invoke("early"), "Early subscriber cleanup");
        persistent.add("fresh", owner, &Commands::increment);
        check(persistent.invoke("fresh") && !persistent.invoke("early"), "Old command revived");
        {
            Commands temporary;
            persistent.add("later", temporary, &Commands::increment);
            individual = Reflection::connect(from, "cleared", persistent, "later");
            check(individual.connected(), "Late command binding");
        }
        source.cleared.emit();
        check(!individual.connected() && !persistent.invoke("later") &&
              !Reflection::subscribe(from, "cleared", persistent, "later"), "Expired recipient accepted");
        std::puts("Application actions, typed captures, map lifetime and recipient cleanup passed");
    }

    /// Verify declared argument order, registration errors and disconnection during delivery.
    void forwarding()
    {
        using Reflection::view;
        DerivedSource source;
        Recipient recipient;
        Record plain;
        const auto from = view(source);
        const auto to = view(recipient);
        check(from.type()->signals().size() == 2 &&
              Reflection::subscribe(from, "written", to, "write") &&
              Reflection::subscribe(from, "cleared", to, "reset"), "Inherited subscription");
        check(!Reflection::subscribe(from, "written", view(plain), "write") &&
              !Reflection::subscribe(from, "cleared", to, "write") &&
              !Reflection::subscribe(view(std::as_const(source)), "written", to, "write") &&
              !Reflection::subscribe(from, "written", view(std::as_const(recipient)), "write") &&
              !Reflection::subscribe(from, "unknown", to, "write") &&
              !Reflection::subscribe(from, "written", to, "unknown"), "Invalid subscription accepted");
        source.written.emit("Item ", 4);
        check(recipient.text == "Item 4", "Forwarded arguments");
        source.cleared.emit();
        check(recipient.text.empty(), "Zero argument signal");
        try
        {
            Reflection::typeOf<DuplicateSignal>();
            throw std::runtime_error("Duplicate inherited signal accepted");
        }
        catch (const std::logic_error&) {}

        auto temporary = std::make_unique<Recipient>();
        auto first = source.written.connect([&](const std::string&, int) { temporary.reset(); });
        auto later = Reflection::connect(from, "written", view(*temporary), "write");
        check(later.connected(), "Missing independent listener");
        source.written.emit("Next ", 5);
        check(!later.connected() && recipient.text == "Next 5", "Destroyed recipient survived into its turn");
        std::puts("Reflected signal signatures, inheritance and mid-dispatch destruction passed");
    }

    /**
     * @brief Drive normal canvas clicks and deferred destruction in both ownership directions.
     * @param theme Baseline font borrowed throughout the test.
     * @param engine Surface engine used by the real widget captions.
     */
    void subscriptions(const UI::Theme& theme, TTF_TextEngine* engine)
    {
        using namespace UI;
        using Reflection::view;
        Canvas canvas(theme);
        canvas.setSize(500, 300);
        auto makeButton = [&]() -> Button& {
            return canvas.create<Button>({
                .widget = {.allowDirectDestruction = true},
                .layout = {.size = {.width = Dimension::fixed(100), .height = Dimension::fixed(40)}},
                .text = {.value = "Hide", .engine = engine}
            });
        };
        auto& button = makeButton();
        auto& window = canvas.create<Window>({
            .widget = {.allowDirectDestruction = true},
            .layout = {.size = {.width = Dimension::fixed(160), .height = Dimension::fixed(120)},
                       .position = Position::manual({.x = 150, .y = 50})},
            .title = {.value = "Tools", .engine = engine}
        });
        const auto* clicked = view(button).type()->findSignal("clicked");
        check(clicked && clicked->argumentCount() == 1 && &clicked->argumentType(0) == view(button).type(),
              "Button signal argument");
        check(!Reflection::subscribe(view(button), "clicked", view(window), "setCollapsed"),
              "Button reference converted to bool");
        check(Reflection::subscribe(view(button), "clicked", view(window), "hide"), "Click binding");
        auto click = [&] {
            canvas.pointerDown({24, 20}, SDL_BUTTON_LEFT);
            canvas.pointerUp({24, 20}, SDL_BUTTON_LEFT);
        };
        click();
        check(!window.isVisible(), "Real click did not hide window");
        auto individual = Reflection::connect(view(button), "clicked", view(window), "show");
        click();
        check(window.isVisible(), "Listeners out of order");
        individual.disconnect();
        click();
        check(!window.isVisible(), "Manual disconnection removed wrong listener");

        auto tracked = Reflection::connect(view(button), "clicked", view(window), "show");
        check(tracked.connected() && window.destroy(), "Recipient retirement");
        Scheduling::executePhase(Scheduling::Phase::EndFrame);
        check(!tracked.connected(), "Swept recipient still connected");
        click();

        auto& panel = canvas.create<Panel>({});
        auto retained = Reflection::connect(view(button), "clicked", view(panel), "hide");
        check(Reflection::subscribe(view(button), "clicked", view(panel), "collapse"), "Managed sender binding");
        auto emitter = button.clicked.emitter();
        check(retained.connected() && button.destroy(), "Sender retirement");
        Scheduling::executePhase(Scheduling::Phase::EndFrame);
        auto& replacement = makeButton();
        emitter.emit(replacement);
        check(!retained.connected() && panel.isVisible(), "Expired sender delivered to live target");
        {
            auto scoped = Reflection::connect(view(replacement), "clicked", view(panel), "hide");
            check(scoped.connected(), "Missing scoped listener");
        }
        click();
        check(panel.isVisible(), "Scoped listener survived handle destruction");

        auto& input = canvas.create<TextInput>({.text = {.value = "Submit", .engine = engine}});
        check(Reflection::subscribe(view(input), "submitted", view(panel), "hide"), "Submit binding");
        input.submit();
        check(!panel.isVisible(), "Submit did not hide panel");
        const auto& numeric = Reflection::typeOf<NumberInput<float>>();
        check(numeric.signals().size() == 3 && numeric.findSignal("changed") &&
              &numeric.findSignal("changed")->argumentType(0) == &numeric, "Numeric field registration");
        std::puts("Canvas clicks, field submission, disconnection and both widget destruction orders passed");
    }

    /// Exercise visible behaviour and focus through the normal widget implementations.
    void widgets()
    {
        using namespace UI;
        std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font(
            TTF_OpenFont("assets/fonts/Inter-Regular.ttf", 15), TTF_CloseFont);
        check(font != nullptr, SDL_GetError());
        std::unique_ptr<TTF_TextEngine, decltype(&TTF_DestroySurfaceTextEngine)> engine(
            TTF_CreateSurfaceTextEngine(), TTF_DestroySurfaceTextEngine);
        check(engine != nullptr, SDL_GetError());
        Theme theme{.label = {.font = font.get()}};
        subscriptions(theme, engine.get());
        Canvas canvas(theme);
        auto& window = canvas.create<Window>({.title = {.value = "Tools", .engine = engine.get()}});
        auto& button = window.content().createChild<Button>({.text = {.value = "Test", .engine = engine.get()}});
        auto target = Reflection::view(button);
        auto frame = Reflection::view(window);
        const auto* enable = target.type()->findAction("setEnabled");
        check(enable && enable->argumentCount() == 1 && enable->argumentType(0).native() == typeid(bool),
              "Missing boolean signature");
        for (const auto& action : target.type()->actions())
            std::printf("Button.%.*s (%zu arguments)\n", static_cast<int>(action.name().size()),
                        action.name().data(), action.argumentCount());

        check(button.focus(), "Button did not take focus");
        check(!target.invoke("setEnabled", 0) && !target.invoke("setEnabled") && !target.invoke("hide", true) &&
              !target.invoke("Hide") && !Reflection::Value{}.invoke("hide") &&
              !Reflection::view(std::as_const(button)).invoke("hide") && button.isVisible() && button.isEnabled(),
              "Invalid invocation changed the button");
        check(target.invoke("setEnabled", false) && !button.isEnabled() && !canvas.focusedWidget(),
              "Reflected disable bypassed focus cleanup");
        bool yes = true;
        const std::array args{Reflection::view(yes)};
        check(!enable->invoke(frame, args) && enable->invoke(target, args) && button.isEnabled(),
              "Resolved action target validation");
        check(target.invoke("setSelected", true) && button.isSelected(), "Selected state");
        check(target.invoke("hide") && !button.isVisible() && target.invoke("show") && button.isVisible(),
              "Inherited visibility");
        check(frame.invoke("setCollapsed", true) && window.isCollapsed() && window.isVisible() &&
              !button.isVisible(), "Window folding");
        check(frame.invoke("setCollapsed", false) && button.isVisible() && frame.invoke("collapse") &&
              window.visibility() == Visibility::Collapsed && !window.isCollapsed(), "Whole-widget collapse");
        std::puts("Button and Window actions, inherited visibility, focus and rejected calls passed");
    }
}

/// @return Zero when registration and live widget invocation both succeed.
int main()
{
    if (!TTF_Init())
        return 1;
    int status = 0;
    try
    {
        signatures();
        applicationActions();
        forwarding();
        widgets();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Action check failed: %s\n", error.what());
        status = 1;
    }
    TTF_Quit();
    return status;
}
