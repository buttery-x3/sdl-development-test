/**
 * @file
 * @brief Single-line string input with a committed baseline and change notifications.
 * @ingroup ui
 */
#pragma once

#include "TextField.hpp"

// TextInput keeps the accepted string for Escape. TextField manages the draft visible to the user.
namespace UI
{
    /**
     * @brief Edit one line using SDL committed text and layout-cluster navigation.
     * @ingroup ui
     * Enter keeps focus. Losing logical focus submits only a changed draft when enabled.
     * Escape restores the last submitted or programmatically assigned value and releases focus.
     * See TextField for shared options, navigation, selection and scrolling. Keep signal
     * connections alive for as long as the corresponding listener should receive updates.
     * @code
     * auto& input = row.content().createChild<UI::TextInput>({
     *     .layout = {
     *         .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
     *     },
     *     .text = {.value = "Orange Spark"},
     *     .submitPolicy = UI::SubmitPolicy::EnterOrFocusLost
     * });
     * auto submission = input.submitted.connect([](UI::TextInput& field) {
     *     SDL_Log("Accepted %s", field.text().c_str());
     * });
     * @endcode
     */
    class TextInput : public TextField
    {
    public:
        /// @param type Editing events send the field itself, including its current draft.
        static void reflect(Reflection::Builder<TextInput>& type)
        {
            type.name("TextInput");
            type.base<TextField>();
            type.signal("changed", &TextInput::changed);
            type.signal("submitted", &TextInput::submitted);
            type.signal("cancelled", &TextInput::cancelled);
        }

        /**
         * @brief Construct a field with the caret at the end of its initial value.
         * @param selected Effective widget theme.
         * @throws std::runtime_error If the field text cannot be created.
         * @param options Geometry, editing policy, appearance and initial value.
         */
        TextInput(ThemeHandle selected, const Options& options)
            : TextField(selected, options), originalValue(draftText()) {}

        Events::Signal<TextInput&> changed; ///< User edit or cancellation that restored different text.
        Events::Signal<TextInput&> submitted; ///< The current draft became the new baseline.
        Events::Signal<TextInput&> cancelled; ///< Restoration completed, after any changed notification.

        /// @return Current draft, borrowed until the next modification or destruction.
        const std::string& text() const { return draftText(); }

        /// @return Whether the draft differs from the most recent submission or setText().
        bool hasChanges() const override { return text() != originalValue; }

        /**
         * @brief Silently replace both draft and baseline, moving the caret to the end.
         * @param source UTF-8 text. Line breaks, tabs and other ASCII controls are discarded.
         * @return False if the display update failed. The previous value is kept.
         */
        bool setText(std::string_view source)
        {
            if (!setDraftText(source))
                return false;
            originalValue = text();
            return true;
        }

        /// Accept the current draft even if unchanged. Listeners see a clean baseline and focus stays put.
        void submit() override
        {
            originalValue = text();
            resetCaretBlink();
            submitted.emit(*this);
        }

        /// Restore the baseline before notifying listeners. Escape additionally releases focus.
        void cancel() override
        {
            if (hasChanges())
            {
                if (!setText(originalValue))
                {
                    SDL_Log("Could not restore input: %s", SDL_GetError());
                    return;
                }
                changed.emit(*this);
            }
            cancelled.emit(*this);
        }

    private:
        /// Forward user edits only. Programmatic replacements stay silent.
        void onDraftChanged() override { changed.emit(*this); }

        std::string originalValue; ///< Last accepted string, restored on cancellation.
    };
}
