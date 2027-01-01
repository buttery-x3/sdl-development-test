/**
 * @file
 * @brief Permanent scene tools along the left edge of the canvas.
 * @ingroup app_ui
 */
#pragma once

#include "Styling/Styles.hpp"
#include "../../framework/Files/OpenDialog.hpp"
#include "../../framework/Graphics/Shapes.hpp"
#include "../../framework/UI/Canvas.hpp"
#include "../../framework/UI/Window.hpp"
#include <array>
#include <cmath>
#include <numbers>

// Permanent scene tools along the left edge of the canvas.
namespace Editor
{
    /**
     * @brief App-specific controls for viewport-hosted tool windows.
     * @ingroup app_ui
     * The workspace creates the protected windows first. Their X buttons must hide them so
     * references remain valid until the canvas and toolbar are released together.
     */
    class Toolbar : public UI::Panel
    {
    public:
        Events::Signal<> saveRequested; ///< Ask the workspace to capture its current world.

        /// The workspace supplies the windows independently of the toolbar's internal button layout.
        struct Options
        {
            UI::WidgetOptions widget = {}; ///< Shared policies for this protected toolbar.
            UI::LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            UI::Canvas& canvas; ///< Owning canvas, used to raise reopened windows.
            UI::Window& creator; ///< Protected Create window retained when closed.
            UI::Window& editor; ///< Protected Edit window retained when closed.
            UI::Window& inspector; ///< Protected, hide-on-close inspector.
        };

        /**
         * @brief Overlay a vertical strip on the full-size editor viewport.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Borrowed app controls that outlive all toolbar interactions.
         */
        Toolbar(const UI::WidgetContext& context, const Options& options)
            : Panel(context, options.widget, options.layout, {}, {30, 39, 53, 255}),
              canvas(options.canvas), creator(options.creator), editor(options.editor), inspector(options.inspector),
              tools(createChild<UI::Container>({
                  .widget = {.name = "Tools"},
                  .layout = {
                      .size = {.width = UI::Dimension::dynamic(), .height = UI::Dimension::dynamic()},
                      .padding = UI::Padding::none()
                  },
                  .direction = UI::Direction::Vertical, .spacing = 6
              })),
              inspect(addTool("Inspector", Symbol::Info, true)),
              create(addTool("Create", Symbol::Document, true)),
              edit(addTool("Edit", Symbol::Pen, true))
        {
            setStrata(UI::Strata::High);
            inspect.clicked.subscribe(*this, [this](auto&) { toggle(inspector); });
            create.clicked.subscribe(*this, [this](auto&) { toggle(creator); });
            edit.clicked.subscribe(*this, [this](auto&) { toggle(editor); });
            auto& open = addTool("Open files (test)", Symbol::Folder, true);
            open.clicked.subscribe(*this, [this](auto&) {
                if (!picker.open({
                    .title = "Open files (test)",
                    .filters = {{.name = "JSON files", .extensions = {"json"}}},
                    .allowMultiple = true
                }))
                    SDL_Log("Open already pending");
            });
            picker.completed.subscribe(*this, &Toolbar::logFiles);
            auto& save = addTool("Save scene (test)", Symbol::Save, true);
            save.clicked.subscribe(*this, [this](auto&) { saveRequested.emit(); });
            refresh();
        }

        /// Mirror visibility after input, including a title-bar close. Folded windows are still open.
        void refresh()
        {
            inspect.setSelected(inspector.isVisible());
            create.setSelected(creator.isVisible());
            edit.setSelected(editor.isVisible());
        }

    private:
        /// Original line symbols drawn on a 24-unit grid.
        enum class Symbol { Info, Document, Pen, Folder, Save };

        /// @param result Temporary picker diagnostic. Leave the active scene untouched.
        void logFiles(const Files::OpenResult& result)
        {
            if (result.cancelled())
                SDL_Log("Open cancelled");
            else if (result.failed())
                SDL_Log("Open failed: %s", result.error().c_str());
            else
                for (const auto& document : result.documents())
                    SDL_Log("Opened %s (%u bytes)", document.name.c_str(), static_cast<unsigned>(document.contents.size()));
        }

        /// Non-interactive decoration. Its parent button receives all pointer input.
        class Icon : public UI::Widget
        {
        public:
            /// Fixed artwork and tint for one tool.
            struct Options
            {
                UI::WidgetOptions widget = {}; ///< Artwork defaults to a protected, click-through overlay.
                UI::LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
                Symbol symbol; ///< Path set to render.
                SDL_Color colour; ///< Stroke colour from the button text style.
            };

            /**
             * @brief Centre the icon in the button without intercepting clicks.
             * @param context Parent and effective theme supplied by the widget tree.
             * @param options Artwork copied at construction.
             */
            Icon(const UI::WidgetContext& context, const Options& options)
                : Widget(context, options.widget, options.layout, {
                      .hitTestMode = UI::HitTestMode::Disabled,
                      .affectsParentSize = false
                  }),
                  symbol(options.symbol), colour(options.colour) {}

        private:
            /**
             * @brief Draw the symbol using the framework's anti-aliased strokes.
             * @param renderer Canvas renderer borrowed for this draw.
             * @param area Icon bounds in renderer coordinates.
             */
            void draw(SDL_Renderer* renderer, const SDL_FRect& area) const override
            {
                const Graphics::Stroke stroke{colour, 1.9f, Graphics::LineCap::Round, Graphics::LineJoin::Round};
                const auto point = [&](float x, float y) { return SDL_FPoint{area.x + x, area.y + y}; };
                const auto line = [&](float x, float y, float u, float v) {
                    Graphics::draw(Graphics::Line{point(x, y), point(u, v), stroke}, renderer);
                };
                switch (symbol)
                {
                    case Symbol::Save:
                    {
                        const SDL_FPoint disk[]{point(3, 3), point(16, 3), point(21, 8),
                            point(21, 21), point(3, 21)};
                        const SDL_FPoint label[]{point(7, 21), point(7, 13), point(17, 13), point(17, 21)};
                        Graphics::draw(Graphics::Polyline{disk, stroke, true}, renderer);
                        Graphics::draw(Graphics::Polyline{label, stroke, false}, renderer);
                        line(8, 3, 8, 8);
                        line(8, 8, 15, 8);
                        line(15, 8, 15, 3);
                        break;
                    }
                    case Symbol::Folder:
                    {
                        const SDL_FPoint folder[]{point(2, 20), point(2, 4), point(9, 4),
                            point(12, 7), point(20, 7), point(20, 10), point(5, 10),
                            point(2, 20), point(19, 20), point(22, 10), point(20, 10)};
                        Graphics::draw(Graphics::Polyline{folder, stroke, false}, renderer);
                        break;
                    }
                    case Symbol::Info:
                    {
                        std::array<SDL_FPoint, 32> ring;
                        for (std::size_t i = 0; i < ring.size(); ++i)
                        {
                            const float angle = 2 * std::numbers::pi_v<float> * i / ring.size();
                            ring[i] = point(12 + 10 * std::cos(angle), 12 + 10 * std::sin(angle));
                        }
                        Graphics::draw(Graphics::Polyline{ring, stroke, true}, renderer);
                        line(12, 7, 12, 7.5f);
                        line(10.5f, 11, 12, 11);
                        line(12, 11, 12, 17);
                        line(10, 17, 14, 17);
                        break;
                    }
                    case Symbol::Document:
                    {
                        const SDL_FPoint page[]{point(4, 2), point(14, 2), point(20, 8), point(20, 22), point(4, 22)};
                        Graphics::draw(Graphics::Polyline{page, stroke, true}, renderer);
                        line(14, 2, 14, 8);
                        line(14, 8, 20, 8);
                        line(9, 14.5f, 15, 14.5f);
                        line(12, 11.5f, 12, 17.5f);
                        break;
                    }
                    case Symbol::Pen:
                    {
                        const SDL_FPoint pen[]{point(9, 17), point(10, 13), point(20, 3), point(23, 6), point(13, 16)};
                        Graphics::draw(Graphics::Polyline{pen, stroke, true}, renderer);
                        line(17, 6, 20, 9);
                        line(2, 5, 12, 5);
                        line(2, 11, 7, 11);
                        line(2, 21, 21, 21);
                        break;
                    }
                }
            }

            Symbol symbol; ///< Path set chosen by the toolbar.
            SDL_Color colour; ///< Stroke colour selected for the enabled or disabled tool.
        };

        /**
         * @brief Add an icon-only button with a click-through icon to the vertical stack.
         * @param name Diagnostic button name.
         * @param symbol Icon centred in the button.
         * @param enabled False for planned windows with no action yet.
         * @return Borrowed button owned by the stack.
         */
        UI::Button& addTool(const char* name, Symbol symbol, bool enabled)
        {
            const auto style = Styles::tool();
            const auto iconColour = enabled ? theme().textDefaults(theme().button.textStyle, style.textStyle).colour
                                            : SDL_Color{134, 151, 174, 255};
            auto& button = tools.createChild<UI::Button>({
                .widget = {.name = name},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(48), .height = UI::Dimension::fixed(48)}
                },
                .style = style, .enabled = enabled
            });
            button.createChild<Icon>({
                .widget = {.name = "Icon"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(24), .height = UI::Dimension::fixed(24)},
                    .position = UI::Position::aligned({.anchor = UI::Point::Middle, .alignment = UI::Point::Middle})
                },
                .symbol = symbol,
                .colour = iconColour
            });
            return button;
        }

        /// @param window Protected window to toggle and raise when reopened.
        void toggle(UI::Window& window)
        {
            window.toggleVisibility();
            if (window.isVisible())
                canvas.bringToFront(window);
            refresh();
        }

        UI::Canvas& canvas; ///< Owner of this toolbar and its windows.
        UI::Window& creator; ///< Hosted window retaining its draft while hidden.
        UI::Window& editor; ///< Hosted window retained while hidden.
        UI::Window& inspector; ///< Hosted window retained while hidden.
        UI::Container& tools; ///< Owned vertical stack.
        UI::Button& inspect; ///< Reflects inspector visibility.
        UI::Button& create; ///< Reflects Create window visibility.
        UI::Button& edit; ///< Reflects Edit window visibility.
        Files::OpenDialog picker; ///< Temporary diagnostic shared across folder clicks.
    };
}
