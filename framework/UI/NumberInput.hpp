/**
 * @file
 * @brief Single-line decimal editing with a typed baseline and optional live previews.
 * @ingroup ui
 */
#pragma once

#include "TextField.hpp"
#include "../Numeric.hpp"
#include <charconv>
#include <concepts>
#include <limits>
#include <type_traits>

// The field edits ordinary numbers. Apps choose whether to preview drafts or wait for submission.
namespace UI
{
    /**
     * @brief Edit an integer, float or double without rounding the committed value for display.
     * @ingroup ui
     * @tparam T Unqualified numeric type accepted by std::from_chars, excluding bool.
     * Editing uses a decimal point and no exponent. A leading minus is allowed for signed types.
     * Up and Down adjust the draft by step (default 1), stopping at hard limits. Enter commits
     * and keeps focus. Escape or submitting an invalid draft restores the previous value.
     * Focus loss follows SubmitPolicy. Enter-only fields keep unfinished drafts across focus changes.
     *
     * Listen to submitted for commit-only behaviour. For live previews, also listen to changed
     * and restore value() on cancelled. Invalid drafts leave the last preview in place.
     * @code
     * auto& scale = panel.createChild<UI::NumberInput<float>>({
     *     .value = 1.0f,
     *     .numeric = {.limits = {.minimum = 0.1}, .step = 0.1, .precision = 2},
     *     .suffix = "×"
     * });
     * @endcode
     */
    template<class T>
    requires (std::same_as<T, float> || std::same_as<T, double> ||
              (std::integral<T> && requires(const char* p, T& number) { std::from_chars(p, p, number); }))
    class NumberInput : public TextField
    {
    public:
        /// @param type Each numeric specialization sends its own field, without choosing draft or committed value.
        static void reflect(Reflection::Builder<NumberInput>& type)
        {
            type.template base<TextField>();
            type.signal("changed", &NumberInput::changed);
            type.signal("submitted", &NumberInput::submitted);
            type.signal("cancelled", &NumberInput::cancelled);
        }

        /// Numeric configuration is independent of reflected properties.
        struct Options
        {
            WidgetOptions widget = {}; ///< Widget and focus settings shared with TextInput.
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            T value = {}; ///< Finite initial value inside the hard limits.
            Framework::NumericSettings numeric = {}; ///< Precision defaults to two decimals for floating point.
            std::string_view suffix = {}; ///< Unit copied during construction, excluded from editing.
            std::optional<TextInputStyle> style = {}; ///< Omit to use the theme's text input style.
            SubmitPolicy submitPolicy = SubmitPolicy::EnterOrFocusLost; ///< Automatic commit triggers.
        };

        /**
         * @brief Validate settings and format the initial unfocused value.
         * @param selected Effective widget theme.
         * @throws std::runtime_error If the field text cannot be created.
         * @param options Initial number and input behaviour.
         * @throws std::logic_error For incompatible settings or an invalid initial value.
         */
        NumberInput(ThemeHandle selected, const Options& options)
            : TextField(selected, {.widget = options.widget, .layout = options.layout, .text = {.value = initialText(options)},
                                   .style = options.style, .submitPolicy = options.submitPolicy}, options.suffix),
              settings(options.numeric), committed(options.value) {}

        Events::Signal<NumberInput&> changed; ///< Valid user draft. Read draftValue() to preview it.
        Events::Signal<NumberInput&> submitted; ///< Successful commit, with value() already updated.
        Events::Signal<NumberInput&> cancelled; ///< Escape or invalid submission restored value().

        /// @return Last committed number, including digits omitted from the idle display.
        T value() const { return committed; }

        /// @return Current valid preview or no value for incomplete, overflowing or out-of-limit text.
        std::optional<T> draftValue() const { return dirty ? parsed : std::optional<T>{committed}; }

        /// @return Whether the user has edited the line since the last commit or restoration.
        bool hasChanges() const override { return dirty; }

        /**
         * @brief Replace the baseline and display silently, discarding any pending preview.
         * @param next Finite number within the configured hard limits.
         * @return False on invalid input or display failure. The old state remains intact.
         */
        bool setValue(T next)
        {
            if (!allowed(next, settings) || !setDraftText(format(next, settings, hasFocus())))
                return false;
            committed = next;
            parsed.reset();
            dirty = false;
            return true;
        }

        /// Commit a valid draft without snapping. Reject invalid submissions through cancel().
        void submit() override
        {
            const auto next = draftValue();
            if (!next)
                cancel();
            else if (setValue(*next))
                submitted.emit(*this);
        }

        /// Restore full precision before notifying preview listeners.
        void cancel() override
        {
            if (setValue(committed))
                cancelled.emit(*this);
        }

    private:
        Framework::NumericSettings settings; ///< Validated once against T.
        T committed; ///< Baseline for cancellation and unchanged submissions.
        std::optional<T> parsed; ///< Cached result of the most recent user edit.
        bool dirty = false; ///< Distinguishes an incomplete draft from an untouched formatted value.

        /**
         * @param number Candidate typed value.
         * @param rules Validated configuration for T.
         * @return Whether this value can be accepted independently of the suggested slider range.
         */
        static bool allowed(T number, const Framework::NumericSettings& rules)
        {
            return std::isfinite(number) && rules.limits.accepts(number);
        }

        /**
         * @param options Field configuration before creating SDL text.
         * @return Initial display text after checking both settings and value.
         */
        static std::string initialText(const Options& options)
        {
            options.numeric.template validate<T>("NumberInput");
            if (!allowed(options.value, options.numeric))
                throw std::logic_error("Invalid initial NumberInput value");
            return format(options.value, options.numeric, false);
        }

        /**
         * @brief Fixed notation keeps even very small values editable without exponent syntax.
         * @param number Finite value of the field's exact type.
         * @param rules Display settings.
         * @param editing Use the shortest fixed representation that round-trips during editing.
         * @return Locale-independent decimal text, with rounded negative zero suppressed at rest.
         */
        static std::string format(T number, const Framework::NumericSettings& rules, bool editing)
        {
            // Enough for the smallest subnormal double written without an exponent.
            char buffer[384];
            const auto end = buffer + sizeof buffer;
            std::to_chars_result result;
            if constexpr (std::integral<T>)
                result = std::to_chars(buffer, end, number);
            else if (editing)
                result = std::to_chars(buffer, end, number, std::chars_format::fixed);
            else
                result = std::to_chars(buffer, end, number, std::chars_format::fixed,
                                       static_cast<int>(rules.precision.value_or(2)));
            std::string text(buffer, result.ptr);
            if (!editing && text.starts_with('-') && text.find_first_not_of("0.", 1) == std::string::npos)
                text.erase(0, 1);
            return text;
        }

        /**
         * @param proposed Entire line after replacing the selection.
         * @return True for decimal syntax including empty and incomplete prefixes.
         */
        bool acceptsDraft(std::string_view proposed) const override
        {
            if (std::is_signed_v<T> && proposed.starts_with('-'))
                proposed.remove_prefix(1);
            bool point = false;
            for (char c : proposed)
            {
                if (c == '.' && std::floating_point<T> && !point)
                    point = true;
                else if (c < '0' || c > '9')
                    return false;
            }
            return true;
        }

        /// Cache only complete in-range values. Never commit from a change notification.
        void onDraftChanged() override
        {
            dirty = true;
            parsed.reset();
            const auto& text = draftText();
            const auto end = text.data() + text.size();
            T number{};
            const auto result = std::from_chars(text.data(), end, number);
            if (result.ec == std::errc{} && result.ptr == end && allowed(number, settings))
            {
                parsed = number;
                changed.emit(*this);
            }
        }

        /// @return Whether submitting now would reject this draft.
        bool invalidDraft() const override { return dirty && !parsed; }

        /// @param event Focus acquisition. Expand a clean display to its round-trip representation.
        void onFocusGained(InteractionEvent& event) override
        {
            TextField::onFocusGained(event);
            if (!dirty)
                setValue(committed);
        }

        /// @param event Focus loss. Preserve unsubmitted Enter-only drafts and skip retiring fields.
        void onFocusLost(InteractionEvent& event) override
        {
            const bool clean = !dirty;
            TextField::onFocusLost(event);
            if (clean && event.focusReason != FocusReason::Destruction)
                setValue(committed);
        }

        /// @param event Up and Down change the draft. Other keys retain normal text editing.
        void onKeyDown(KeyEvent& event) override
        {
            const auto code = event.key.code;
            if (code != SDLK_UP && code != SDLK_DOWN)
                return TextField::onKeyDown(event);

            event.consume();
            event.stopPropagation();
            const T start = draftValue().value_or(committed);
            const T step = static_cast<T>(settings.step.value_or(1));
            constexpr T low = std::numeric_limits<T>::lowest();
            constexpr T high = std::numeric_limits<T>::max();
            // Check before adding so that signed overflow and unsigned wrap cannot occur.
            T next = code == SDLK_UP ? (start > high - step ? high : start + step)
                                     : (start < low + step ? low : start - step);
            if (settings.limits.minimum)
                next = std::max(next, static_cast<T>(*settings.limits.minimum));
            if (settings.limits.maximum)
                next = std::min(next, static_cast<T>(*settings.limits.maximum));
            if ((next != start || invalidDraft()) && setDraftText(format(next, settings, true)))
                onDraftChanged();
        }
    };
}
