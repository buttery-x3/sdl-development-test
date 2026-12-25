/**
 * @file
 * @brief Shared measurements and coordinate spaces used by widget layout.
 * @ingroup layout
 */
#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <limits>
#include <optional>

/**
 * @defgroup layout Layout
 * @ingroup ui
 * @brief Measure live widgets from children to parents, then arrange from parents to children.
 *
 * @section layout_coordinates Coordinates and ownership
 * Positive X moves right and positive Y moves down. Widget::bounds is the caller's
 * request in canvas units. Layout never writes a calculated position back into it.
 * A free child defaults to the parent's top left. Canvas children follow the
 * same rules against the invisible root. A standalone root has no parent and
 * uses its requested position directly.
 *
 * @section layout_placement Anchors and offset directions
 * The anchor selects a point on the child. Alignment selects a point on the
 * parent. At zero offset these points coincide, even for outside() alignment.
 * Inside directs positive offsets towards the centre on each edge axis.
 * Outside reverses those directions. Centred axes always use right and down.
 * Negative offsets reverse the chosen direction. Neither mode clips the child.
 *
 * Containers stack children in sibling order, ignoring placement and offsets
 * along the stacking axis. Across it, placement uses the padded content area.
 * Each omitted anchor or alignment independently follows the container default.
 * Children with affectsParentSize set to false use free placement against the
 * full container rectangle and consume no slot, padding or gap of their own.
 *
 * @section layout_sizing Independent axes and overflow
 * Fixed axes use the requested dimension. Dynamic axes ignore that dimension
 * and measure content, including participating children. Both apply minimum
 * and maximum limits before the parent's measurement. Empty panels start at
 * zero. Empty containers still include padding on both sides.
 *
 * Free placement solves for the smallest parent extent containing the child
 * on each axis. Overlapping children contribute the largest requirement, not
 * a sum. If no finite parent extent contains a child at the requested offset,
 * that axis contributes zero and debug builds warn. The other axis still counts.
 * Constraints limit the widget's rectangle without shrinking or clipping its
 * children. Text draws at its natural size even if its label is smaller.
 *
 * @section layout_passes Pass order
 * Measurement reads requests and the current pass's child measurements. It must
 * not depend on a previous arrangement. Fixed widgets request their declared size.
 * Arrangement starts at the invisible canvas root at (0, 0). Parents resolve child
 * rectangles before those children arrange their own descendants. A parent can
 * allocate a different rectangle, for example to fit a window's content panel.
 *
 * @section layout_cache Reading results
 * Widget::localBounds() is relative to the parent. Widget::canvasBounds() includes
 * ancestor positions. Neither includes Canvas::origin, which is added for drawing
 * and subtracted for hit testing. Canvas dimensions establish the root rectangle
 * without clipping descendants. Pending branches are skipped.
 *
 * Results are snapshots, initially zero. Canvas::layout(), hit testing and rendering
 * refresh them synchronously. After editing bounds, call layout() before reading
 * results immediately. No getter triggers a traversal or schedules work.
 */
namespace UI
{
    /**
     * @brief Width and height in canvas units, independent of position.
     * @ingroup layout
     */
    struct Size
    {
        float width = 0;  ///< Horizontal extent.
        float height = 0; ///< Vertical extent.
    };

    /** @addtogroup layout
     *  @{
     */

    /// Select the requested dimension or derive it from content.
    enum class SizeMode { Fixed, Dynamic };

    /**
     * @brief Choose an independent size policy and limits for each axis.
     * Negative limits become zero. A minimum larger than its maximum wins.
     * @code
     * panel.bounds = {16, 16, 300, 0};
     * panel.sizing = {.height = UI::SizeMode::Dynamic, .minHeight = 100, .maxHeight = 500};
     * @endcode
     */
    struct Sizing
    {
        SizeMode width = SizeMode::Fixed;  ///< Dynamic ignores bounds.w.
        SizeMode height = SizeMode::Fixed; ///< Dynamic ignores bounds.h.
        float minWidth = 0;  ///< Lower width limit in canvas units.
        float minHeight = 0; ///< Lower height limit in canvas units.
        float maxWidth = std::numeric_limits<float>::infinity();  ///< Unbounded by default.
        float maxHeight = std::numeric_limits<float>::infinity(); ///< Unbounded by default.

        /// @return True when measurement needs the widget's natural content size.
        constexpr bool needsContent() const
        {
            return width == SizeMode::Dynamic || height == SizeMode::Dynamic;
        }

        /**
         * @brief Select and constrain both dimensions before measuring the parent.
         * @param bounds Caller-supplied rectangle. Offsets are ignored here.
         * @param content Natural content dimensions for dynamic axes.
         * @return Nonnegative desired size with limits applied.
         */
        constexpr Size resolve(SDL_FRect bounds, Size content) const
        {
            const float w = std::max(0.0f, minWidth);
            const float h = std::max(0.0f, minHeight);
            return {
                std::clamp(width == SizeMode::Dynamic ? content.width : bounds.w, w, std::max(w, maxWidth)),
                std::clamp(height == SizeMode::Dynamic ? content.height : bounds.h, h, std::max(h, maxHeight))
            };
        }
    };

    /// Vertical stacks advance downwards. Horizontal stacks advance to the right.
    enum class Direction { Vertical, Horizontal };

    /// Reference points on a rectangle, in rows from top to bottom.
    enum class Point
    {
        TopLeft, Top, TopRight,
        Left, Middle, Right,
        BottomLeft, Bottom, BottomRight
    };

    /// Sign convention for offsets along an edge axis of the parent.
    enum class OffsetDirection { Inside, Outside };

    /// Default child placement across a container's stacking direction.
    enum class CrossAlignment { Start, Middle, End };

    /// Parent reference point and offset convention, independent of the child anchor.
    struct Alignment
    {
        Point point = Point::TopLeft; ///< Reference on the parent rectangle.
        OffsetDirection direction = OffsetDirection::Inside; ///< Direction of positive edge offsets.
    };

    /**
     * @brief Direct positive edge offsets towards the parent's centre.
     * @param point Parent reference point.
     * @return Alignment that preserves screen direction on centred axes.
     */
    constexpr Alignment inside(Point point) { return {point, OffsetDirection::Inside}; }

    /**
     * @brief Direct positive edge offsets away from the parent's centre.
     * @param point Parent reference point.
     * @return Alignment that preserves screen direction on centred axes.
     */
    constexpr Alignment outside(Point point) { return {point, OffsetDirection::Outside}; }

    /**
     * @brief Convert a rectangle point into horizontal and vertical fractions.
     * @param point Anchor or alignment point.
     * @return Factors of 0, 0.5 or 1, measured from the top left.
     */
    constexpr SDL_FPoint pointFactors(Point point)
    {
        switch (point)
        {
            case Point::TopLeft:     return {0, 0};
            case Point::Top:         return {0.5f, 0};
            case Point::TopRight:    return {1, 0};
            case Point::Left:        return {0, 0.5f};
            case Point::Middle:      return {0.5f, 0.5f};
            case Point::Right:       return {1, 0.5f};
            case Point::BottomLeft:  return {0, 1};
            case Point::Bottom:      return {0.5f, 1};
            case Point::BottomRight: return {1, 1};
        }
        return {};
    }

    /**
     * @brief Solve containment on one axis without feeding arrangement back into measurement.
     * @param start Child's near edge when the parent extent is zero, including anchor and offset.
     * @param extent Child's measured width or height.
     * @param factor Parent alignment fraction (0, 0.5 or 1).
     * @return Minimum parent extent, or no value if an edge can never fit.
     *
     * For parent extent P the child spans [factor * P + start, factor * P + end].
     * At the near edge, increasing P cannot fix a negative start. At the far edge,
     * it cannot fix a positive end. At the centre, reserve the larger reach on
     * both sides. A centred 100-unit child shifted 20 units needs 140 units.
     */
    constexpr std::optional<float> requiredExtent(float start, float extent, float factor)
    {
        const float end = start + extent;
        if (factor == 0.5f)
            return 2 * std::max(-start, end);
        if (factor == 0 && start >= 0)
            return end;
        if (factor == 1 && end <= 0)
            return -start;
        return std::nullopt;
    }

    /**
     * @brief Position a child's anchor relative to its parent's alignment point.
     * An omitted field uses the parent's default. Explicit TopLeft overrides that
     * default even in a centred container. Assign {} to restore both defaults.
     * @code
     * panel.bounds = {20, 10, 100, 40};
     * panel.placement = {
     *     .anchor = UI::Point::TopRight,
     *     .alignment = UI::outside(UI::Point::BottomLeft)
     * };
     * // A 300 by 200 parent places the child's top left at (-120, 210).
     * @endcode
     */
    struct Placement
    {
        std::optional<Point> anchor = {}; ///< Point on the child to place.
        std::optional<Alignment> alignment = {}; ///< Reference point and direction on the parent.

        /**
         * @brief Convert between signed placement offsets and canvas movement.
         * @param delta Displacement in either coordinate system.
         * @param fallback Default anchor and inside alignment for omitted fields.
         * @return Displacement with reversed axes flipped. Applying twice restores the input.
         */
        constexpr SDL_FPoint orientDelta(SDL_FPoint delta, Point fallback = Point::TopLeft) const
        {
            const auto reference = alignment.value_or(inside(fallback));
            const auto p = pointFactors(reference.point);
            // At the near edge, inside is positive. At the far edge it is negative.
            // A centred axis has no edge, so outside never reverses it.
            const float nearSign = reference.direction == OffsetDirection::Inside ? 1.0f : -1.0f;
            const auto sign = [nearSign](float factor) {
                if (factor == 0.5f)
                    return 1.0f;
                return factor == 0 ? nearSign : -nearSign;
            };
            return {delta.x * sign(p.x), delta.y * sign(p.y)};
        }

        /**
         * @brief Resolve both axes using the parent's allocated size and the child's measured size.
         * @param parent Available size, excluding any container padding.
         * @param child Size to allocate to this widget.
         * @param offset Requested X and Y offsets in canvas units.
         * @param fallback Default anchor and inside alignment for omitted fields.
         * @return Child rectangle relative to the available area's top left.
         */
        constexpr SDL_FRect resolve(Size parent, Size child, SDL_FPoint offset,
                                    Point fallback = Point::TopLeft) const
        {
            const auto p = pointFactors(alignment.value_or(inside(fallback)).point);
            const auto a = pointFactors(anchor.value_or(fallback));
            const auto delta = orientDelta(offset, fallback);
            return {
                parent.width * p.x - child.width * a.x + delta.x,
                parent.height * p.y - child.height * a.y + delta.y,
                child.width, child.height
            };
        }
    };

    /** @} */

    /**
     * @brief Per-widget results owned and updated by the layout traversal.
     * @ingroup layout
     */
    struct LayoutResult
    {
        Size desired;         ///< Size requested during bottom-up measurement.
        SDL_FRect local = {}; ///< Rectangle allocated by the parent.
        SDL_FRect canvas = {}; ///< Same rectangle translated into canvas space.
    };
}
