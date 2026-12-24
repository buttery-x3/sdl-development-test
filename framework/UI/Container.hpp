/**
 * @file
 * @brief An invisible widget that arranges its direct children in creation order.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"

namespace UI
{
    /**
     * @brief Vertical advances downwards and Horizontal advances to the right.
     * @ingroup ui
     */
    enum class Direction { Vertical, Horizontal };

    /**
     * @brief An invisible widget that arranges its direct children in creation order.
     * @ingroup ui
     */
    class Container : public Widget
    {
    public:
        /// Initial settings for a single row or column.
        struct Options
        {
            /// Optional diagnostic name copied into the widget.
            std::string_view name = {};
            /// Local rectangle. Children keep their own sizes and may extend beyond it.
            SDL_FRect bounds;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Stack vertically by default.
            Direction direction = Direction::Vertical;
            /// Starting inset on both axes in renderer units.
            float padding = 0;
            /// Gap between consecutive children in renderer units.
            float spacing = 0;
        };

        /**
         * @brief Position children before drawing or hit testing. Only children receive hits by default.
         * @param options Initial geometry, direction and gaps.
         */
        explicit Container(Options options)
            : Widget(options.bounds, options.name, HitTestMode::ChildrenOnly, options.allowDirectDestruction),
              direction(options.direction),
              padding(options.padding), spacing(options.spacing) {}

        /// Axis along which children advance.
        Direction direction;
        /// Offset of the first child from the top-left corner on both axes.
        float padding;
        /// Extra distance along the layout axis between adjacent children.
        float spacing;

    private:
        /**
         * @brief Arrange live children in sibling order along the selected axis.
         * Slots replace requested offsets for this pass and preserve measured sizes. Pending children
         * occupy no space, even before the EndFrame sweep releases them.
         */
        void arrangeChildren() override
        {
            // Recompute positions each frame so changes to child sizes affect later siblings.
            float x = padding;
            float y = padding;

            for (const auto& child : childWidgets())
            {
                if (child->isPendingDestruction())
                    continue;
                const Size size = child->desiredSize();
                arrangeChild(*child, {x, y, size.width, size.height});

                if (direction == Direction::Vertical)
                    y += size.height + spacing;
                else
                    x += size.width + spacing;
            }
        }

        /// Leave the layout area transparent. Children draw in their own strata.
        void draw(SDL_Renderer*, const SDL_FRect&) const override {}
    };
}
