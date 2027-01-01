/**
 * @file
 * @brief An invisible widget that arranges its direct children in creation order.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include <algorithm>
#include <vector>

// The container positions direct children along its chosen axis and applies padding and spacing once.
namespace UI
{
    /**
     * @brief An invisible widget that arranges its direct children in creation order.
     * @ingroup ui
     * Hidden children keep their slot. Collapsed children consume no size, spacing or stretch share.
     * Slots ignore the child's position and affectsParentSize.
     * Put independent overlays alongside this container in its parent.
     */
    class Container : public Widget
    {
    public:
        /// Initial settings for a single row or column.
        struct Options
        {
            /// Shared settings. Only children receive hits unless click focus or direct hits are requested.
            WidgetOptions widget = {};
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            /// Stack vertically by default.
            Direction direction = Direction::Vertical;
            /// Gap between consecutive children in renderer units.
            float spacing = 0;
            /// Alignment across the stack. Start is left for a column and top for a row.
            CrossAlignment childAlignment = CrossAlignment::Start;
        };

        /**
         * @brief Position children before drawing or hit testing. Only children receive hits by default.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Initial geometry, stack direction, gaps and cross-axis default.
         */
        Container(const WidgetContext& context, const Options& options)
            : Widget(context, options.widget, options.layout, WidgetDefaults::forPassiveWidget(options.widget)),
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
         * @brief Sum participating slots and gaps, and fit the widest cross-axis requirement.
         * @return Natural stack size including padding on both sides of each axis.
         */
        Size measure() const override
        {
            Size content;
            bool hasSlot = false;
            for (const auto& child : childWidgets())
            {
                if (!child->participatesInLayout())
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
            const auto insets = resolvedInsets().extent();
            return {content.width + insets.width, content.height + insets.height};
        }

        /// Permitted extent of a stretched slot along the stacking axis.
        struct SlotLimits
        {
            float minimum; ///< Measured minimum, even if the stack overflows.
            float maximum; ///< Upper limit raised to the minimum if necessary.
        };

        std::vector<SlotLimits> flexible; ///< Scratch storage reused during arrangement, with no child references.

        /**
         * @brief Find the equal share for slots that can still grow or shrink.
         * @param available Padded length of the stack before gaps and children.
         * @return Common allocation before each child applies its limits. Zero offers only minimums.
         */
        float stretchShare(float available)
        {
            const bool vertical = direction == Direction::Vertical;
            double remaining = available;
            bool first = true;
            flexible.clear();
            for (const auto& child : childWidgets())
            {
                if (!child->participatesInLayout())
                    continue;
                if (!first)
                    remaining -= spacing;
                first = false;

                const auto policy = child->layoutSize();
                const auto desired = child->desiredSize();
                const float extent = vertical ? desired.height : desired.width;
                const auto& axis = vertical ? policy.height : policy.width;
                if (const auto limits = axis.stretchLimits())
                    flexible.push_back({extent, limits->maximum()});
                else
                    remaining -= extent;
            }

            while (!flexible.empty() && remaining > 0)
            {
                const double share = remaining / flexible.size();
                double total = 0;
                for (const auto& slot : flexible)
                    total += std::clamp(share, double(slot.minimum), double(slot.maximum));

                // If the clamped total is too large, the share must shrink, so only
                // minimums are final. If too small, only maximums are final.
                if (total == remaining)
                    return static_cast<float>(share);
                const bool shrink = total > remaining;
                const auto settled = std::erase_if(flexible, [&](const SlotLimits& slot) {
                    if (shrink ? slot.minimum <= share : slot.maximum >= share)
                        return false;
                    remaining -= shrink ? slot.minimum : slot.maximum;
                    return true;
                });
                if (!settled || flexible.empty())
                    return static_cast<float>(share);
            }
            return 0;
        }

        /**
         * @brief Arrange participating children in sibling order along the selected axis.
         * Align all children across the padded interior, preserving their requested
         * positions for use outside the stack. Oversized children can overflow.
         */
        void arrangeChildren() override
        {
            const auto area = localBounds();
            const auto inner = resolvedInsets().inset({0, 0, area.w, area.h});
            const float factor = childAlignment == CrossAlignment::Start ? 0.0f :
                                 childAlignment == CrossAlignment::Middle ? 0.5f : 1.0f;
            const bool vertical = direction == Direction::Vertical;
            const float share = stretchShare(vertical ? inner.h : inner.w);
            const Size available = vertical ? Size{inner.w, share} : Size{share, inner.h};
            float cursor = vertical ? inner.y : inner.x;
            for (const auto& child : childWidgets())
            {
                if (!child->participatesInLayout())
                    continue;
                const auto slot = child->layoutSize().allocate(child->desiredSize(), available);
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
