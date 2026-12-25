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
     * Every live direct child occupies a slot, regardless of position or affectsParentSize.
     * Put independent overlays alongside this container in its parent.
     */
    class Container : public Widget
    {
    public:
        /// Initial settings for a single row or column.
        struct Options
        {
            /// Optional diagnostic name copied into the widget.
            std::string_view name = {};
            /// Requested dimensions in canvas units. Dynamic axes ignore the corresponding value.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// Replace the inherited theme for this widget and its descendants.
            std::optional<Theme> theme = {};
            /// Inset all slots, even when children supply their own positioning.
            Padding padding = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Stack vertically by default.
            Direction direction = Direction::Vertical;
            /// Gap between consecutive children in renderer units.
            float spacing = 0;
            /// Alignment across the stack. Start is left for a column and top for a row.
            CrossAlignment childAlignment = CrossAlignment::Start;
        };

        /**
         * @brief Position children before drawing or hit testing. Only children receive hits by default.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial geometry, stack direction, gaps and cross-axis default.
         */
        Container(ThemeHandle selected, const Options& options)
            : Widget(selected, options.size, options.name, HitTestMode::ChildrenOnly,
                     options.allowDirectDestruction, options.position, options.sizing, options.padding, options.affectsParentSize),
              direction(options.direction),
              spacing(options.spacing), childAlignment(options.childAlignment) {}

        /// Axis along which children advance.
        Direction direction;
        /// Extra distance along the layout axis between adjacent children.
        float spacing;
        /// Alignment of every slot across the padded area.
        CrossAlignment childAlignment;

    private:
        /**
         * @brief Sum live slots and intervening gaps, and fit the widest cross-axis requirement.
         * @return Natural stack size including padding on both sides of each axis.
         */
        Size measure() const override
        {
            Size content;
            bool hasSlot = false;
            for (const auto& child : childWidgets())
            {
                if (child->isPendingDestruction())
                    continue;
                const Size slot = child->desiredSize();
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
            const auto insets = padding.extent();
            return {content.width + insets.width, content.height + insets.height};
        }

        /**
         * @brief Arrange live children in sibling order along the selected axis.
         * Align all children across the padded interior, preserving their requested
         * positions for use outside the stack. Oversized children can overflow.
         */
        void arrangeChildren() override
        {
            const auto area = localBounds();
            const auto inner = padding.inset({0, 0, area.w, area.h});
            const float factor = childAlignment == CrossAlignment::Start ? 0.0f :
                                 childAlignment == CrossAlignment::Middle ? 0.5f : 1.0f;
            const bool vertical = direction == Direction::Vertical;
            float cursor = vertical ? inner.y : inner.x;
            for (const auto& child : childWidgets())
            {
                if (child->isPendingDestruction())
                    continue;
                const auto slot = child->desiredSize();
                const float x = vertical ? inner.x + (inner.w - slot.width) * factor : cursor;
                const float y = vertical ? cursor : inner.y + (inner.h - slot.height) * factor;
                arrangeChild(*child, {x, y, slot.width, slot.height});
                cursor += (vertical ? slot.height : slot.width) + spacing;
            }
        }

        /// Leave the layout area transparent. Children draw in their own strata.
        void draw(SDL_Renderer*, const SDL_FRect&) const override {}
    };
}
