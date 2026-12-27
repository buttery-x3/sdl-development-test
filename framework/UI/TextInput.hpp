/**
 * @file
 * @brief A single-line UTF-8 editor with a local draft and explicit submission.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../Graphics/DebugPrimitives.hpp"
#include "../Graphics/Text.hpp"
#include "../Timer.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace UI
{
    /// Automatic submission triggers. Calling TextInput::submit() always submits explicitly.
    enum class SubmitPolicy { Enter, FocusLost, EnterOrFocusLost };

    /**
     * @brief Edit one line using SDL committed text and layout-cluster navigation.
     * @ingroup ui
     * Enter keeps focus. Losing logical focus submits only a changed draft when enabled.
     * Escape restores the last submitted or programmatically assigned value and releases focus.
     * The caller owns signal connections. Long lines currently draw beyond the field.
     * @code
     * auto& input = row.content().createChild<UI::TextInput>({
     *     .sizing = {.width = UI::SizeMode::Stretch, .height = UI::SizeMode::Dynamic},
     *     .submitPolicy = UI::SubmitPolicy::EnterOrFocusLost, .text = "Orange Spark"
     * });
     * submission = input.submitted.connect(this, &Inspector::applyName);
     * @endcode
     */
    class TextInput : public Widget
    {
    public:
        /// Standard widget layout, local style overrides and editing defaults.
        struct Options
        {
            std::string_view name = {}; ///< Diagnostic widget name.
            Size size = {}; ///< Requested fixed dimensions.
            Positioning position = {}; ///< Parent placement outside a container.
            Sizing sizing = {}; ///< Dynamic axes measure the current line and padding.
            std::optional<Theme> theme = {}; ///< Optional theme for this subtree.
            bool affectsParentSize = true; ///< Include in ordinary parent measurement.
            bool allowDirectDestruction = true; ///< False protects a composite control's field.
            FocusPolicy focusPolicy = FocusPolicy::Interaction; ///< Click and Tab by default.
            TTF_TextEngine* engine = Graphics::textEngine(); ///< Borrowed renderer text engine.
            std::optional<TextInputStyle> style = {}; ///< Replace this field's theme style.
            std::optional<Padding> padding = {}; ///< Override the style's insets.
            TextStyle textStyle = {}; ///< Optional complete local text style.
            TTF_Font* font = nullptr; ///< Optional font override preserving text colour.
            SubmitPolicy submitPolicy = SubmitPolicy::EnterOrFocusLost; ///< Automatic acceptance triggers.
            std::string_view text = {}; ///< Initial UTF-8 copied into the field.
        };

        /**
         * @brief Construct a field with the caret at the end of its initial value.
         * @param selected Effective widget theme.
         * @param options Geometry, editing policy, appearance and initial value.
         */
        TextInput(ThemeHandle selected, const Options& options)
            : TextInput(selected, options, options.style.value_or(selected->textInput)) {}

        Events::Signal<TextInput&> changed; ///< User edit or cancellation that restored different text.
        Events::Signal<TextInput&> submitted; ///< The current draft became the new baseline.
        Events::Signal<TextInput&> cancelled; ///< Restoration completed, after any changed notification.

        /// @return Whether SDL_ttf can display the field.
        bool valid() const { return display.valid(); }

        /// @return Current draft, borrowed until the next modification or destruction.
        const std::string& text() const { return value; }

        /// @return Whether the draft differs from the most recent submission or setText().
        bool hasChanges() const { return value != originalValue; }

        /**
         * @brief Silently replace both draft and baseline, moving the caret to the end.
         * @param source UTF-8 text. Line breaks, tabs and other ASCII controls are discarded.
         * @return False if the display update failed. The previous value is kept.
         */
        bool setText(std::string_view source)
        {
            auto next = singleLine(source);
            if (!display.setText(next.c_str()))
                return false;
            value = std::move(next);
            originalValue = value;
            moveCaret(static_cast<int>(value.size()));
            return true;
        }

        /// Accept the current draft even if unchanged. Listeners see a clean baseline and focus stays put.
        void submit()
        {
            originalValue = value;
            blink.reset();
            submitted.emit(*this);
        }

        /// Restore the baseline before notifying listeners. Escape additionally releases focus.
        void cancel()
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
        /**
         * @brief Resolve widget overrides and borrow the selected font for the persistent display.
         * @param selected Inherited theme used for missing style fields.
         * @param options Field settings.
         * @param appearance Effective style for this instance.
         */
        TextInput(ThemeHandle selected, const Options& options, const TextInputStyle& appearance)
            : Widget(selected, options.size, options.name, HitTestMode::Enabled, options.allowDirectDestruction,
                     options.position, options.sizing, options.padding.value_or(appearance.padding),
                     options.affectsParentSize, options.focusPolicy),
              style(appearance), policy(options.submitPolicy), value(singleLine(options.text)),
              originalValue(value), cursor(static_cast<int>(value.size())),
              display(displayOptions(*selected, options, appearance, value.c_str())) {}

        /**
         * @param theme Inherited defaults.
         * @param options Local overrides.
         * @param appearance Effective field style.
         * @param initial Null-terminated single-line UTF-8.
         * @return Text settings that retain individual caret positions for trailing spaces.
         */
        static Graphics::Text::Options displayOptions(const Theme& theme, const Options& options,
                                                      const TextInputStyle& appearance, const char* initial)
        {
            const auto text = options.textStyle.orDefault(appearance.textStyle.orDefault(theme.textInput.textStyle));
            return {.engine = options.engine, .font = options.font ? options.font : text.font,
                    .text = initial, .colour = text.colour, .preserveWhitespace = true};
        }

        /**
         * @param source UTF-8 from application code or SDL text input.
         * @return A single line without ASCII controls, preserving multibyte sequences.
         */
        static std::string singleLine(std::string_view source)
        {
            std::string result(source);
            std::erase_if(result, [](unsigned char c) { return c < 32 || c == 127; });
            return result;
        }

        /// @return True to request SDL text input while focused.
        bool acceptsTextInput() const override { return true; }

        /// @param offset Layout-cluster boundary in UTF-8 bytes. Movement restarts the visible blink phase.
        void moveCaret(int offset)
        {
            cursor = offset;
            blink.reset();
        }

        /**
         * @brief Apply one edit before notifying listeners, including a whole committed UTF-8 chunk.
         * @param first First byte to replace.
         * @param last Exclusive end byte. Equal endpoints insert at the caret.
         * @param insertion Filtered replacement or an empty string for deletion.
         */
        void replace(int first, int last, std::string_view insertion)
        {
            if (first == last && insertion.empty())
                return;
            auto next = value;
            next.replace(first, last - first, insertion);
            if (!display.setText(next.c_str()))
            {
                SDL_Log("Text edit failed: %s", SDL_GetError());
                return;
            }
            value = std::move(next);
            // Shaping may have joined adjacent characters into a new cluster.
            const int end = first + static_cast<int>(insertion.size());
            moveCaret(end ? display.nextOffset(end - 1) : 0);
            changed.emit(*this);
        }

        /// @param event Completed text only. Temporary IME composition never changes the draft.
        void onTextInput(TextEvent& event) override
        {
            event.consume();
            replace(cursor, cursor, singleLine(event.text.value));
        }

        /// @param event Focus transfer. Preserve the caret and restart its visible phase.
        void onFocusGained(InteractionEvent& event) override
        {
            (void)event;
            blink.reset();
        }

        /// @param event Logical focus loss. Retirement discards the draft without submitting.
        void onFocusLost(InteractionEvent& event) override
        {
            if (event.focusReason != FocusReason::Destruction && policy != SubmitPolicy::Enter && hasChanges())
                submit();
        }

        /// @param event Left press in renderer coordinates. Canvas grants click focus before dispatch.
        void onPointerDown(PointerEvent& event) override
        {
            if (!hasFocus() || event.pointer.button != SDL_BUTTON_LEFT)
                return;
            event.consume();
            auto area = canvasBounds();
            area.x += canvasOrigin().x;
            area.y += canvasOrigin().y;
            const auto origin = textOrigin(area);
            moveCaret(display.offsetAt({event.pointer.position.x - origin.x, event.pointer.position.y - origin.y}));
        }

        /**
         * @brief Handle editing commands. Tab remains available for canvas traversal.
         * @param event Focused key press. Navigation and deletion allow key repeat.
         */
        void onKeyDown(KeyEvent& event) override
        {
            const auto code = event.key.code;
            switch (code)
            {
                case SDLK_LEFT: moveCaret(display.previousOffset(cursor)); break;
                case SDLK_RIGHT: moveCaret(display.nextOffset(cursor)); break;
                case SDLK_HOME: moveCaret(0); break;
                case SDLK_END: moveCaret(static_cast<int>(value.size())); break;
                case SDLK_BACKSPACE: replace(display.previousOffset(cursor), cursor, {}); break;
                case SDLK_DELETE: replace(cursor, display.nextOffset(cursor), {}); break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                    if (!event.key.repeat && policy != SubmitPolicy::FocusLost)
                        submit();
                    break;
                case SDLK_ESCAPE:
                    if (!event.key.repeat)
                    {
                        cancel();
                        clearFocus();
                    }
                    break;
                default: return;
            }
            event.consume();
            event.stopPropagation();
        }

        /// @return Natural field size including padding, the caret and any participating children.
        Size measure() const override
        {
            const auto line = display.size();
            const auto insets = padding.extent();
            const auto children = Widget::measure();
            const float height = std::max(line.y, static_cast<float>(display.caretRect(0).h));
            return {std::max(children.width, line.x + 1 + insets.width),
                    std::max(children.height, height + insets.height)};
        }

        /**
         * @param area Resolved field in renderer coordinates.
         * @return Shared snapped origin for glyphs, caret and mouse positioning.
         */
        SDL_FPoint textOrigin(const SDL_FRect& area) const
        {
            const auto inner = padding.inset(area);
            const float height = static_cast<float>(display.caretRect(0).h);
            return Graphics::Text::drawOrigin({inner.x, inner.y + (inner.h - height) * 0.5f});
        }

        /**
         * @brief Draw the field, persistent text and a caret blinking every half second.
         * @param renderer Borrowed canvas renderer associated with the text engine.
         * @param area Resolved rectangle including canvas origin.
         */
        void draw(SDL_Renderer* renderer, const SDL_FRect& area) const override
        {
            const auto fill = hasFocus() ? style.focused : isHovered() ? style.hovered : style.normal;
            Graphics::draw(Graphics::Debug::Rectangle{area, fill, true}, renderer);
            if (!valid())
                return;
            const auto origin = textOrigin(area);
            Graphics::draw(display, origin);
            if (!hasFocus())
                return;
            Graphics::draw(Graphics::Debug::Rectangle{area, style.focusBorder}, renderer);
            if (std::fmod(blink.elapsed(), 1.0) < 0.5)
            {
                const auto caret = display.caretRect(cursor);
                const SDL_FRect bounds{origin.x + caret.x, origin.y + caret.y, 1, static_cast<float>(caret.h)};
                Graphics::draw(Graphics::Debug::Rectangle{bounds, style.caret, true}, renderer);
            }
        }

        TextInputStyle style; ///< Local appearance copied at construction.
        SubmitPolicy policy; ///< Automatic submission triggers.
        std::string value; ///< Current editable UTF-8 line.
        std::string originalValue; ///< Escape restores this most recently accepted value.
        int cursor; ///< Insertion boundary in UTF-8 bytes.
        Graphics::Text display; ///< Owned rendering and geometry for the current draft.
        Timer blink; ///< Time since the last focus, caret or edit action.
    };
}
