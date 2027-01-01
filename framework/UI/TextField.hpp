/**
 * @file
 * @brief A single-line UTF-8 editor with selection, scrolling and typed-field hooks.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../Graphics/DebugPrimitives.hpp"
#include "TextOptions.hpp"
#include "../Timer.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Derived editors share caret and selection handling while deciding which drafts to accept or commit.
namespace UI
{
    /**
     * @brief Automatic submission triggers. Explicit calls to submit() bypass this policy.
     * @ingroup ui
     */
    enum class SubmitPolicy { Enter, FocusLost, EnterOrFocusLost };

    /**
     * @brief Shared single-line editor. Subclasses decide which drafts and commits are valid.
     * @ingroup ui
     * Enter requests submission without releasing focus. Focus loss submits changed drafts
     * according to policy, except during retirement. Escape cancels before releasing focus.
     * Long lines scroll to reveal the focused caret. Unfocused fields show the start of the line.
     * Shift extends selection with arrows, Home or End. Ctrl+Left/Right navigates word starts.
     * Ctrl+Backspace deletes the selection or back to the previous Ctrl+Left stop.
     * Ctrl+A selects all. Typing replaces the selection. Clicking or losing focus clears it.
     * Text, highlight and caret are clipped to the padded interior.
     */
    class TextField : public Widget
    {
    public:
        /// @param type Preserve Widget actions on reflected text and number fields.
        static void reflect(Reflection::Builder<TextField>& type)
        {
            type.name("TextField");
            type.base<Widget>();
        }

        /// Standard widget layout, local style overrides and editing defaults.
        struct Options
        {
            /// Shared settings. Click and Tab focus by default. Padding follows the input style.
            WidgetOptions widget = {};
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            TextOptions text = {}; ///< Initial single-line draft and overrides for the input style.
            std::optional<TextInputStyle> style = {}; ///< Replace this field's theme style.
            SubmitPolicy submitPolicy = SubmitPolicy::EnterOrFocusLost; ///< Automatic acceptance triggers.
        };

        /// @return Whether focus loss should submit this draft when permitted by policy.
        virtual bool hasChanges() const = 0;

        /// Ask the concrete field to validate and commit, even when invoked explicitly.
        virtual void submit() = 0;

        /// Restore the committed draft before any cancellation notifications.
        virtual void cancel() = 0;

        /// @return Whether the caret and selection anchor enclose any text.
        bool hasSelection() const { return cursor != selectionAnchor; }

        /// @return First selected UTF-8 byte, or the caret for an empty range.
        int selectionStart() const { return std::min(cursor, selectionAnchor); }

        /// @return Exclusive end of the selection in UTF-8 bytes.
        int selectionEnd() const { return std::max(cursor, selectionAnchor); }

        /// @return Selected bytes in string order, borrowed until the next edit or destruction.
        std::string_view selectedText() const
        {
            return std::string_view(value).substr(selectionStart(), selectionEnd() - selectionStart());
        }

        /// Select the entire line with the caret at the end, without changing focus.
        void selectAll()
        {
            selectionAnchor = 0;
            moveCaret(static_cast<int>(value.size()), true);
        }

        /// Collapse the selection at its active end without changing the draft.
        void clearSelection()
        {
            selectionAnchor = cursor;
            highlight.clear();
        }

    protected:
        /**
         * @brief Initialise the single-line draft without calling virtual hooks during construction.
         * @param selected Effective widget theme.
         * @param options Widget settings and the initial text supplied by the concrete field.
         * @param ending Optional fixed suffix outside the selectable and scrolling text.
         * @throws std::runtime_error If the display or suffix cannot be created.
         */
        TextField(ThemeHandle selected, const Options& options, std::string_view ending = {})
            : TextField(selected, options, options.style.value_or(selected->textInput), ending) {}

        /// @return True to outline a draft that cannot currently be submitted.
        virtual bool invalidDraft() const { return false; }

        /// @return Current draft, borrowed until the next modification or destruction.
        const std::string& draftText() const { return value; }

        /// Restart the visible caret phase after a successful submission.
        void resetCaretBlink() { blink.reset(); }

        /**
         * @brief Filter a complete proposed line before changing text, selection or caret.
         * @param proposed Single-line UTF-8 after insertion, replacement or deletion.
         * @return True to allow the edit. Intermediate drafts need not be ready for submission.
         */
        virtual bool acceptsDraft(std::string_view proposed) const
        {
            (void)proposed;
            return true;
        }

        /// Called once after a successful user edit, with the new draft and caret already installed.
        virtual void onDraftChanged() = 0;

        /**
         * @brief Silently install a subclass-supplied draft, bypassing user-edit hooks.
         * @param source UTF-8 text. ASCII controls are stripped and the caret moves to the end.
         * @return False on display failure, leaving the draft and selection intact.
         */
        bool setDraftText(std::string_view source)
        {
            auto next = singleLine(source);
            if (!display.setText(next.c_str()))
                return false;
            value = std::move(next);
            moveCaret(static_cast<int>(value.size()));
            return true;
        }

    private:
        /**
         * @brief Resolve widget overrides and borrow the selected font for the persistent display.
         * @param selected Inherited theme used for missing style fields.
         * @param options Field settings.
         * @param appearance Effective style for this instance.
         * @param ending Fixed suffix copied into a separate text object when present.
         */
        TextField(ThemeHandle selected, const Options& options, const TextInputStyle& appearance,
                  std::string_view ending)
            : Widget(selected, options.widget, options.layout,
                     {.focusPolicy = FocusPolicy::Interaction, .padding = appearance.padding}),
              style(appearance), policy(options.submitPolicy), value(singleLine(options.text.value)),
              cursor(static_cast<int>(value.size())), selectionAnchor(cursor),
              display(createWidgetText(displayOptions(*selected, options, appearance, value), "Text field"))
        {
            if (!ending.empty())
                suffix.emplace(createWidgetText(displayOptions(*selected, options, appearance, ending), "Field suffix"));
        }

        /**
         * @param theme Inherited defaults.
         * @param options Local overrides.
         * @param appearance Effective field style.
         * @param initial Sanitised single-line UTF-8 borrowed from the field.
         * @return Text settings that retain individual caret positions for trailing spaces.
         */
        static Graphics::Text::Options displayOptions(const Theme& theme, const Options& options,
                                                      const TextInputStyle& appearance, std::string_view initial)
        {
            auto display = options.text.graphicsOptions(
                theme.textDefaults(theme.textInput.textStyle, appearance.textStyle));
            display.text = initial;
            display.preserveWhitespace = true;
            return display;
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

        /**
         * @brief Move the active end and cache text-local highlight rectangles for subsequent draws.
         * @param offset Layout-cluster boundary in UTF-8 bytes.
         * @param extend Keep the anchor fixed when selecting in either direction.
         */
        void moveCaret(int offset, bool extend = false)
        {
            cursor = offset;
            if (extend && hasSelection())
                highlight = display.rangeBounds(selectionStart(), selectionEnd() - selectionStart());
            else
                clearSelection();
            blink.reset();
        }

        /// Runs used for Ctrl+Arrow navigation within a single line.
        enum class Run { Space, Word, Punctuation };

        /**
         * @param offset First byte of an existing layout cluster.
         * @return Word, space or punctuation. ASCII punctuation (including underscores) forms
         * separate runs. Non-ASCII characters other than recognised spaces stay in words.
         */
        Run runAt(int offset) const
        {
            const char* start = value.c_str() + offset;
            const auto c = SDL_StepUTF8(&start, nullptr);
            if (c == ' ' || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) ||
                c == 0x202F || c == 0x205F || c == 0x3000)
                return Run::Space;
            if (c < 128 && SDL_ispunct(c))
                return Run::Punctuation;
            return Run::Word;
        }

        /// @return Start of the preceding run, skipping spaces immediately left of the caret.
        int previousWord() const
        {
            int at = cursor;
            auto run = Run::Space;
            while (at > 0)
            {
                const int before = display.previousOffset(at);
                const auto current = runAt(before);
                if (run != Run::Space && current != run)
                    break;
                run = current;
                at = before;
            }
            return at;
        }

        /// @return Start of the next run after the current run and any following spaces.
        int nextWord() const
        {
            int at = cursor;
            const int end = static_cast<int>(value.size());
            if (at == end)
                return end;
            auto run = runAt(at);
            while (at < end)
            {
                const auto current = runAt(at);
                if (current != run && current != Run::Space)
                    break;
                run = current;
                const int next = display.nextOffset(at);
                if (next <= at)
                    break;
                at = next;
            }
            return at;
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
            if (!acceptsDraft(next))
                return;
            if (!display.setText(next.c_str()))
            {
                SDL_Log("Text edit failed: %s", SDL_GetError());
                return;
            }
            value = std::move(next);
            // Shaping may have joined adjacent characters into a new cluster.
            const int end = first + static_cast<int>(insertion.size());
            moveCaret(end ? display.nextOffset(end - 1) : 0);
            onDraftChanged();
        }

        /// @param event Completed text only. Temporary IME composition never changes the draft.
        void onTextInput(TextEvent& event) override
        {
            event.consume();
            const auto insertion = singleLine(event.text.value);
            if (!insertion.empty())
                replace(selectionStart(), selectionEnd(), insertion);
        }

    protected:
        /// @param event Focus transfer. Preserve the caret and restart its visible phase.
        void onFocusGained(InteractionEvent& event) override
        {
            (void)event;
            blink.reset();
        }

        /// @param event Logical focus loss. Retirement discards the draft without submitting.
        void onFocusLost(InteractionEvent& event) override
        {
            clearSelection();
            if (event.focusReason != FocusReason::Destruction && policy != SubmitPolicy::Enter && hasChanges())
                submit();
        }

    private:
        /// @param event Left press in renderer coordinates. Canvas grants click focus before dispatch.
        void onPointerDown(PointerEvent& event) override
        {
            if (!hasFocus() || event.pointer.button != SDL_BUTTON_LEFT)
                return;
            event.consume();
            auto area = canvasBounds();
            area.x += canvasOrigin().x;
            area.y += canvasOrigin().y;
            auto content = contentBounds(area);
            content.w -= suffixWidth();
            if (SDL_RectEmpty(&content))
                return;
            // Use the last drawn scroll position, even on the click that acquired focus.
            const auto origin = textOrigin(content);
            const float x = std::clamp(event.pointer.position.x, static_cast<float>(content.x),
                                      static_cast<float>(content.x + content.w - 1));
            moveCaret(display.offsetAt({x - origin.x, event.pointer.position.y - origin.y}));
        }

    protected:
        /**
         * @brief Handle editing commands. Tab remains available for canvas traversal.
         * @param event Focused key press. Navigation and deletion allow key repeat.
         */
        void onKeyDown(KeyEvent& event) override
        {
            const auto code = event.key.code;
            const auto mods = event.key.modifiers;
            const bool extend = mods & SDL_KMOD_SHIFT;
            const bool control = mods & SDL_KMOD_CTRL;
            switch (code)
            {
                case SDLK_A:
                    if (!control || extend || (mods & (SDL_KMOD_ALT | SDL_KMOD_GUI)))
                        return;
                    selectAll();
                    break;
                case SDLK_LEFT:
                    if (!extend && !control && hasSelection())
                        moveCaret(selectionStart());
                    else
                        moveCaret(control ? previousWord() : display.previousOffset(cursor), extend);
                    break;
                case SDLK_RIGHT:
                    if (!extend && !control && hasSelection())
                        moveCaret(selectionEnd());
                    else
                        moveCaret(control ? nextWord() : display.nextOffset(cursor), extend);
                    break;
                case SDLK_HOME: moveCaret(0, extend); break;
                case SDLK_END: moveCaret(static_cast<int>(value.size()), extend); break;
                case SDLK_BACKSPACE:
                case SDLK_DELETE:
                    if (hasSelection())
                        replace(selectionStart(), selectionEnd(), {});
                    else if (code == SDLK_BACKSPACE)
                        replace(control ? previousWord() : display.previousOffset(cursor), cursor, {});
                    else
                        replace(cursor, display.nextOffset(cursor), {});
                    break;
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

    private:
        /// @return Reserved pixels after the editable area, including a gap before the suffix.
        int suffixWidth() const { return suffix ? static_cast<int>(std::ceil(suffix->size().x)) + 4 : 0; }

        /// @return Natural field size including padding, the caret and any participating children.
        Size measure() const override
        {
            const auto line = display.size();
            const auto insets = resolvedInsets().extent();
            const auto children = Widget::measure();
            const float height = std::max(line.y, static_cast<float>(display.caretRect(0).h));
            return {std::max(children.width, line.x + 1 + suffixWidth() + insets.width),
                    std::max(children.height, height + insets.height)};
        }

        /**
         * @param area Resolved field in renderer coordinates.
         * @return Padded interior with both edges snapped to the same pixel grid as the glyphs.
         */
        SDL_Rect contentBounds(const SDL_FRect& area) const
        {
            const auto inner = resolvedInsets().inset(area);
            const int left = static_cast<int>(std::round(inner.x));
            const int top = static_cast<int>(std::round(inner.y));
            return {left, top, static_cast<int>(std::round(inner.x + inner.w)) - left,
                               static_cast<int>(std::round(inner.y + inner.h)) - top};
        }

        /**
         * @param content Snapped interior in renderer pixels.
         * @return Shared scrolled origin for glyphs, caret and mouse positioning.
         */
        SDL_FPoint textOrigin(const SDL_Rect& content) const
        {
            const float height = static_cast<float>(display.caretRect(0).h);
            return Graphics::Text::drawOrigin({static_cast<float>(content.x - scrollX),
                                               content.y + (content.h - height) * 0.5f});
        }

        /**
         * @brief Keep the caret visible with minimal movement, including during its blink.
         * @param width Positive interior width before any outer renderer clipping.
         * @param caret Insertion rectangle in text-local pixels.
         * @return Pixels to hide on the left. Shrinking text or widening the field reveals more of the line.
         */
        int scrollForCaret(int width, SDL_Rect caret) const
        {
            if (!hasFocus())
                return 0;
            const int right = caret.x + caret.w;
            const int extent = std::max(static_cast<int>(display.size().x) + 1, right);
            const int maxScroll = std::max(0, extent - width);
            int offset = std::min(scrollX, maxScroll);
            if (caret.x < offset)
                offset = caret.x;
            else if (right > offset + width)
                offset = right - width;
            return std::max(0, offset);
        }

        /**
         * @brief Narrow any existing canvas clip for the line, then restore it for subsequent widgets.
         * @param renderer Borrowed renderer associated with the text engine.
         * @param content Padded interior in renderer pixels.
         */
        void drawContent(SDL_Renderer* renderer, SDL_Rect content) const
        {
            if (SDL_RectEmpty(&content))
                return;
            SDL_Rect previous{};
            SDL_Rect clip = content;
            const bool clipped = SDL_RenderClipEnabled(renderer);
            if (clipped && (!SDL_GetRenderClipRect(renderer, &previous) ||
                            !SDL_GetRectIntersection(&content, &previous, &clip)))
                return;
            if (!SDL_SetRenderClipRect(renderer, &clip))
                return;

            if (suffix)
            {
                const auto size = suffix->size();
                Graphics::draw(*suffix, Graphics::Text::drawOrigin({
                    content.x + content.w - size.x, content.y + (content.h - size.y) * 0.5f
                }));
                content.w -= suffixWidth();
                SDL_Rect textClip{};
                if (content.w <= 0 || !SDL_GetRectIntersection(&content, &clip, &textClip) ||
                    !SDL_SetRenderClipRect(renderer, &textClip))
                {
                    SDL_SetRenderClipRect(renderer, clipped ? &previous : nullptr);
                    return;
                }
            }

            const auto caret = display.caretRect(cursor);
            scrollX = scrollForCaret(content.w, caret);
            const auto origin = textOrigin(content);
            if (hasFocus())
            {
                for (const auto& rect : highlight)
                {
                    const SDL_FRect area{origin.x + rect.x, origin.y + rect.y,
                                         static_cast<float>(rect.w), static_cast<float>(rect.h)};
                    Graphics::draw(Graphics::Debug::Rectangle{area, style.selection, true}, renderer);
                }
            }
            Graphics::draw(display, origin);
            if (hasFocus() && std::fmod(blink.elapsed(), 1.0) < 0.5)
            {
                const SDL_FRect bounds{origin.x + caret.x, origin.y + caret.y, 1, static_cast<float>(caret.h)};
                Graphics::draw(Graphics::Debug::Rectangle{bounds, style.caret, true}, renderer);
            }
            SDL_SetRenderClipRect(renderer, clipped ? &previous : nullptr);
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
            drawContent(renderer, contentBounds(area));
            if (invalidDraft())
                Graphics::draw(Graphics::Debug::Rectangle{area, style.invalidBorder}, renderer);
            else if (hasFocus())
                Graphics::draw(Graphics::Debug::Rectangle{area, style.focusBorder}, renderer);
        }

        TextInputStyle style; ///< Local appearance copied at construction.
        SubmitPolicy policy; ///< Automatic submission triggers.
        std::string value; ///< Current editable UTF-8 line.
        int cursor; ///< Insertion boundary in UTF-8 bytes.
        int selectionAnchor; ///< Fixed UTF-8 boundary while Shift moves the caret.
        std::vector<SDL_Rect> highlight; ///< Text-local selection bounds, refreshed on caret moves and cleared on edits.
        mutable int scrollX = 0; ///< Leftmost text pixel in the last draw, reused for pointer hit testing.
        Graphics::Text display; ///< Owned rendering and geometry for the current draft.
        std::optional<Graphics::Text> suffix; ///< Non-editable unit at the right edge of the padded line.
        Timer blink; ///< Time since the last focus, caret or edit action.
    };
}
