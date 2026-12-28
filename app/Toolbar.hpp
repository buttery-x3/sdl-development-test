/**
 * @file
 * @brief Permanent composition tools along the left edge of the canvas.
 * @ingroup sandbox
 */
#pragma once

#include "Styles.hpp"
#include "../framework/Graphics/Shapes.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Window.hpp"
#include <array>
#include <cmath>
#include <numbers>

/**
 * @brief App-specific controls for canvas-owned tool windows.
 * @ingroup sandbox
 * App creates the protected windows first. Their X buttons must hide them so
 * references remain valid until the canvas and toolbar are released together.
 */
class Toolbar : public UI::Panel
{
public:
    /// App supplies the windows independently of the toolbar's internal button layout.
    struct Options
    {
        UI::Canvas& canvas; ///< Owning canvas, used to raise reopened windows.
        UI::Window& inspector; ///< Protected, hide-on-close sibling.
        std::optional<UI::Theme> theme = {}; ///< Optional replacement for the canvas theme.
    };

    /**
     * @brief Overlay a vertical strip on the full-size composition viewport.
     * @param selected Theme inherited by buttons and captions.
     * @param options Borrowed app controls that outlive all toolbar interactions.
     */
    Toolbar(UI::ThemeHandle selected, const Options& options)
        : Panel(selected, {.name = "Toolbar",
                          .size = {.width = UI::Dimension::dynamic(), .height = UI::Dimension::dynamic()},
                          .position = UI::Position::aligned({
                              .anchor = UI::Point::TopLeft,
                              .alignment = UI::Point::TopLeft,
                              .offset = {.direction = UI::OffsetDirection::Inside, .x = 8, .y = 8}
                          }),
                          .padding = UI::padding(0),
                          .allowDirectDestruction = false, .background = SDL_Color{30, 39, 53, 255}}),
          canvas(options.canvas), inspector(options.inspector),
          tools(createChild<UI::Container>({
              .name = "Tools",
              .size = {.width = UI::Dimension::dynamic(), .height = UI::Dimension::dynamic()},
              .padding = UI::padding(0),
              .allowDirectDestruction = false, .direction = UI::Direction::Vertical, .spacing = 6
          })),
          inspect(addTool("Inspector", Symbol::Info, true)),
          create(addTool("Create", Symbol::Document, false)),
          edit(addTool("Edit", Symbol::Pen, false))
    {
        setStrata(UI::Strata::High);
        inspectClick = inspect.clicked.connect(this, &Toolbar::toggleInspector);
        refresh();
    }

    /// @return Whether the captions and the active tool's connection are ready.
    bool valid() const { return inspect.valid() && create.valid() && edit.valid() && inspectClick.connected(); }

    /// Mirror visibility after input, including a title-bar close. Folded windows are still open.
    void refresh() { inspect.setSelected(inspector.isVisible()); }

private:
    /// Original line symbols drawn on a 24-unit grid.
    enum class Symbol { Info, Document, Pen };

    /// Non-interactive decoration. Its parent button receives all pointer input.
    class Icon : public UI::Widget
    {
    public:
        /// Fixed artwork and tint for one tool.
        struct Options
        {
            Symbol symbol; ///< Path set to render.
            SDL_Color colour; ///< Matches the caption.
            std::optional<UI::Theme> theme = {}; ///< Inherited unless overridden.
        };

        /**
         * @brief Rest the icon above the caption at the lower edge of the button's top padding.
         * @param selected Button theme.
         * @param options Artwork copied at construction.
         */
        Icon(UI::ThemeHandle selected, const Options& options)
            : Widget(selected, {.width = UI::Dimension::fixed(24), .height = UI::Dimension::fixed(24)},
                     "Icon", UI::HitTestMode::Disabled, false,
                     UI::Position::aligned({.anchor = UI::Point::Middle, .alignment = UI::Point::Middle}), {}, false),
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
        SDL_Color colour; ///< Stroke colour shared with this tool's caption.
    };

    /**
     * @brief Add a captioned button and a click-through icon to the vertical stack.
     * @param name Literal caption and diagnostic name.
     * @param symbol Icon above the caption.
     * @param enabled False for planned windows with no action yet.
     * @return Borrowed button owned by the stack.
     */
    UI::Button& addTool(const char* name, Symbol symbol, bool enabled)
    {
        auto style = AppStyles::tool();
        if (!enabled)
            style.textStyle.colour = {134, 151, 174, 255};
        auto& button = tools.createChild<UI::Button>({
            .name = name,
            .size = {.width = UI::Dimension::fixed(48), .height = UI::Dimension::fixed(48)},
            .allowDirectDestruction = false, .text = "", .style = style, .padding = UI::padding(0), .enabled = enabled
        });
        button.createChild<Icon>({.symbol = symbol, .colour = style.textStyle.colour});
        return button;
    }

    /// Toggle the protected inspector and raise it above other windows when reopened.
    void toggleInspector(UI::Button&)
    {
        inspector.toggleVisibility();
        if (inspector.isVisible())
            canvas.bringToFront(inspector);
        refresh();
    }

    UI::Canvas& canvas; ///< Owner of this toolbar and the inspector.
    UI::Window& inspector; ///< App-created sibling retained while hidden.
    UI::Container& tools; ///< Owned vertical stack.
    UI::Button& inspect; ///< Reflects inspector visibility.
    UI::Button& create; ///< Disabled until the creation window exists.
    UI::Button& edit; ///< Disabled until the editing window exists.
    Events::Connection inspectClick; ///< Disconnects before the button tree is destroyed.
};
