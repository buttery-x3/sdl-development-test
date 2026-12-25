/**
 * @file
 * @brief An invisible widget that arranges its direct children in creation order.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include <algorithm>

namespace UI
{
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
            /// Anchor on this widget and alignment on its parent. Omitted fields follow parent defaults.
            Placement placement = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// False excludes this widget from parent sizing and container slots.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Stack vertically by default.
            Direction direction = Direction::Vertical;
            /// Inset on all four sides in canvas units.
            float padding = 0;
            /// Gap between consecutive children in renderer units.
            float spacing = 0;
            /// Default across the stack. Start is left for a column and top for a row.
            CrossAlignment childAlignment = CrossAlignment::Start;
        };

        /**
         * @brief Position children before drawing or hit testing. Only children receive hits by default.
         * @param options Initial geometry, stack direction, gaps and cross-axis default.
         */
        explicit Container(Options options)
            : Widget(options.bounds, options.name, HitTestMode::ChildrenOnly,
                     options.allowDirectDestruction, options.placement, options.sizing, options.affectsParentSize),
              direction(options.direction),
              padding(options.padding), spacing(options.spacing), childAlignment(options.childAlignment) {}

        /// Axis along which children advance.
        Direction direction;
        /// Space reserved on each side, even with no participating children.
        float padding;
        /// Extra distance along the layout axis between adjacent children.
        float spacing;
        /// Fallback for each omitted child placement field across the padded area.
        CrossAlignment childAlignment;

    private:
        /// @return Default reference point shared by measurement and arrangement on the cross-axis.
        Point fallbackPoint() const
        {
            if (childAlignment == CrossAlignment::Middle)
                return Point::Middle;
            if (childAlignment == CrossAlignment::End)
                return Point::BottomRight;
            return Point::TopLeft;
        }

        /**
         * @brief Sum live slots and intervening gaps, and fit the widest cross-axis requirement.
         * @return Natural stack size including padding on both sides of each axis.
         */
        Size measure() const override
        {
            Size content;
            bool hasSlot = false;
            const auto fallback = fallbackPoint();
            for (const auto& child : childWidgets())
            {
                if (!child->affectsParentSize || child->isPendingDestruction())
                    continue;
                const Size slot = measureChild(*child, fallback, direction);
                const float gap = hasSlot ? spacing : 0;
                if (direction == Direction::Vertical)
                {
                    content.width = std::max(content.width, slot.width);
                    content.height += gap + slot.height;
                }
                else
                {
                    content.width += gap + slot.width;
                    content.height = std::max(content.height, slot.height);
                }
                hasSlot = true;
            }
            return {content.width + 2 * padding, content.height + 2 * padding};
        }

        /**
         * @brief Arrange live children in sibling order along the selected axis.
         * A column controls Y and uses placement for X. A row controls X and uses
         * placement for Y. Both use the padded area's edges for inside and outside.
         * Excess padding leaves zero available extent. Children keep their sizes
         * and may overflow. Excluded children keep their free placement against
         * the full container. Pending and excluded children consume no slots or gaps.
         */
        void arrangeChildren() override
        {
            const auto area = localBounds();
            const Size available = {std::max(0.0f, area.w - 2 * padding),
                                    std::max(0.0f, area.h - 2 * padding)};
            const auto fallback = fallbackPoint();

            float cursor = padding;
            for (const auto& child : childWidgets())
            {
                if (!child->affectsParentSize || child->isPendingDestruction())
                    continue;
                auto slot = child->placement.resolve(available, child->desiredSize(),
                                                     {child->bounds.x, child->bounds.y}, fallback);
                if (direction == Direction::Vertical)
                {
                    slot.x += padding;
                    slot.y = cursor;
                    cursor += slot.h + spacing;
                }
                else
                {
                    slot.x = cursor;
                    slot.y += padding;
                    cursor += slot.w + spacing;
                }
                arrangeChild(*child, slot);
            }
        }

        /// Leave the layout area transparent. Children draw in their own strata.
        void draw(SDL_Renderer*, const SDL_FRect&) const override {}
    };
}
