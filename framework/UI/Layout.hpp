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
#include <variant>

/**
 * @defgroup layout Layout
 * @ingroup ui
 * @brief Measure live widgets from children to parents, then arrange from parents to children.
 *
 * @section layout_coordinates Coordinates and ownership
 * Positive X moves right and positive Y moves down. Widget::size and Widget::position
 * are requests in canvas units. Layout writes results separately. A standalone
 * root uses its manual coordinates or alignment offset without a parent.
 *
 * @section layout_placement Manual coordinates and aligned offsets
 * relative(x, y) positions the child's top left from the full parent origin.
 * align(point) matches that anchor to the same point in the padded interior.
 * Omitted positioning means inside top left. An explicit outside() alignment
 * uses the full parent rectangle. Inside offsets point inward on edge axes,
 * outside offsets point outward. Centred axes always use right and down.
 * At zero offset the points coincide. The anchor determines which side the
 * child occupies. Neither mode clips. Canvas children use the invisible root.
 *
 * Containers stack every live direct child in sibling order. They retain but
 * ignore each child's position and affectsParentSize, even across the stack.
 * Use a sibling of the container for an independently positioned overlay.
 *
 * @section layout_sizing Independent axes and overflow
 * Fixed axes use the requested dimension. Dynamic axes measure content, including
 * participating children. Stretch axes request only their minimum during measurement,
 * then fill the parent's allocation during arrangement. Only dynamic and stretch accept limits.
 * A stretched child uses the same reference rectangle as its position (padded
 * for inside, full for manual or outside). Offsets never reduce the allocation.
 * A detached root has no allocation and remains at its minimum on stretched axes.
 *
 * Containers divide the space left after padding, gaps and non-stretch slots
 * equally among stretched slots along the stack, redistributing at limits.
 * Across the stack each stretched slot gets the whole padded extent before limits.
 * Minimums can overflow and maximums can leave unused space at the end.
 *
 * Empty dynamic widgets reserve their padding. Inside children require padding in addition to their extent.
 * Manual and outside children contribute their full-rectangle requirement
 * independently. The largest requirement wins on each axis.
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
 * and subtracted for hit testing. The canvas constrains only its direct children's
 * resolved positions. Descendants may overflow their parents, but drawing and
 * new hits stop at the canvas boundary. Pending branches are skipped.
 *
 * Results are snapshots, initially zero. Canvas::layout(), hit testing and rendering
 * refresh them synchronously. After editing layout requests, call layout() before reading
 * results immediately. No getter triggers a traversal or schedules work.
 */
namespace UI
{
    /**
     * @brief Numeric extents in canvas units. Use SizeRequest to configure a widget.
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

    /**
     * @brief Keep a top-level rectangle inside the canvas without changing its size.
     * @param area Requested rectangle in canvas coordinates.
     * @param extent Available canvas dimensions in layout units.
     * @return Closest fitting position, pinned to zero on each oversized axis.
     */
    constexpr SDL_FRect constrainToCanvas(SDL_FRect area, Size extent)
    {
        area.x = std::clamp(area.x, 0.0f, std::max(0.0f, extent.width - area.w));
        area.y = std::clamp(area.y, 0.0f, std::max(0.0f, extent.height - area.h));
        return area;
    }

    /// Bounds for a dynamic or stretched axis in canvas units. The minimum wins conflicting limits.
    struct DimensionLimits
    {
        float min = 0; ///< Lower bound. Negative values become zero.
        float max = std::numeric_limits<float>::infinity(); ///< Upper bound, unbounded by default.

        /// @return Effective upper bound after accounting for the minimum.
        constexpr float maximum() const { return std::max(std::max(0.0f, min), max); }

        /**
         * @param value Measured content or allocated space in canvas units.
         * @return Extent within the effective limits.
         */
        constexpr float constrain(float value) const
        {
            return std::clamp(value, std::max(0.0f, min), maximum());
        }
    };

    /// A single axis request. Each alternative carries only the data its layout rule uses.
    class Dimension
    {
        /// Exact extent independent of content and available space.
        struct Fixed
        {
            float value; ///< Nonnegative extent in canvas units.
        };

        /// Fit natural content.
        struct Dynamic
        {
            DimensionLimits limits; ///< Bounds on the measured extent.
        };

        /// Fill the parent allocation.
        struct Stretch
        {
            DimensionLimits limits; ///< Bounds on the assigned extent.
        };

        /// Exactly one rule is active for each axis.
        using Request = std::variant<Fixed, Dynamic, Stretch>;
        Request request = Fixed{0}; ///< Active sizing rule and its parameters.

        /**
         * @brief Construct through the named factories.
         * @param rule Selected rule and its parameters.
         */
        constexpr explicit Dimension(Request rule) : request(rule) {}

    public:
        /// Default to a fixed extent of zero.
        constexpr Dimension() = default;

        /**
         * @param value Exact extent in canvas units. Negative values become zero.
         * @return A fixed request independent of content and available space.
         */
        static constexpr Dimension fixed(float value) { return Dimension(Fixed{std::max(0.0f, value)}); }

        /**
         * @param limits Optional bounds on the natural content size, including padding.
         * @return An axis measured from content.
         */
        static constexpr Dimension dynamic(DimensionLimits limits = {}) { return Dimension(Dynamic{limits}); }

        /**
         * @param limits Optional bounds on the space assigned by the parent.
         * @return An axis that reserves its minimum, then fills its allocated space.
         */
        static constexpr Dimension stretch(DimensionLimits limits = {}) { return Dimension(Stretch{limits}); }

        /// @return True when this axis has an exact extent.
        constexpr bool isFixed() const { return std::holds_alternative<Fixed>(request); }

        /// @return True when this axis needs a content measurement.
        constexpr bool isDynamic() const { return std::holds_alternative<Dynamic>(request); }

        /// @return True when the parent supplies space for this axis during arrangement.
        constexpr bool isStretch() const { return std::holds_alternative<Stretch>(request); }

        /// @return Limits for sharing space in a container, or no value for a non-stretch axis.
        constexpr std::optional<DimensionLimits> stretchLimits() const
        {
            if (const auto* stretch = std::get_if<Stretch>(&request))
                return stretch->limits;
            return std::nullopt;
        }

        /**
         * @param content Natural extent in canvas units, used only for dynamic sizing.
         * @return Exact extent, constrained content or stretch minimum for the parent to reserve.
         */
        constexpr float measure(float content) const
        {
            if (const auto* fixed = std::get_if<Fixed>(&request))
                return fixed->value;
            if (const auto* dynamic = std::get_if<Dynamic>(&request))
                return dynamic->limits.constrain(content);
            return std::get<Stretch>(request).limits.constrain(0);
        }

        /**
         * @param desired Result of measure() for this axis.
         * @param available Space offered by the parent in canvas units.
         * @return Constrained available space for stretch, otherwise the measured extent.
         */
        constexpr float allocate(float desired, float available) const
        {
            if (const auto* stretch = std::get_if<Stretch>(&request))
                return stretch->limits.constrain(available);
            return desired;
        }
    };

    /**
     * @brief Independent width and height requests. Layout produces numeric Size results.
     * @code
     * panel.size = {
     *     .width = UI::Dimension::fixed(300),
     *     .height = UI::Dimension::dynamic({.min = 100, .max = 500})
     * };
     * @endcode
     */
    struct SizeRequest
    {
        Dimension width = {};  ///< Horizontal rule, fixed at zero by default.
        Dimension height = {}; ///< Vertical rule, fixed at zero by default.

        /// @return True when either axis needs the widget's natural content size.
        constexpr bool needsContent() const { return width.isDynamic() || height.isDynamic(); }

        /**
         * @param content Natural content dimensions for dynamic axes.
         * @return Desired size before the parent distributes available space.
         */
        constexpr Size measure(Size content) const
        {
            return {width.measure(content.width), height.measure(content.height)};
        }

        /**
         * @param desired Current measurement including stretch minimums.
         * @param available Parent allocation before positioning, in canvas units.
         * @return Final dimensions after allocating stretched axes.
         */
        constexpr Size allocate(Size desired, Size available) const
        {
            return {width.allocate(desired.width, available.width), height.allocate(desired.height, available.height)};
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

    /// Child alignment across a container's stacking direction.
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

    /// Insets in canvas units. Use nonnegative values. Excess padding leaves zero inner extent.
    struct Padding
    {
        float left = 0;   ///< Space before the inner left edge.
        float top = 0;    ///< Space above the inner top edge.
        float right = 0;  ///< Space after the inner right edge.
        float bottom = 0; ///< Space below the inner bottom edge.

        /// @return Combined insets on each axis.
        constexpr Size extent() const { return {left + right, top + bottom}; }

        /**
         * @brief Inset a rectangle without producing negative dimensions.
         * @param outer Full rectangle in the caller's coordinate space.
         * @return Interior in the same space, starting at the left and top insets.
         */
        constexpr SDL_FRect inset(SDL_FRect outer) const
        {
            return {outer.x + left, outer.y + top, std::max(0.0f, outer.w - extent().width),
                    std::max(0.0f, outer.h - extent().height)};
        }
    };

    /**
     * @param horizontal Left and right inset.
     * @param vertical Top and bottom inset.
     * @return Symmetric padding in canvas units.
     */
    constexpr Padding padding(float horizontal, float vertical)
    {
        return {horizontal, vertical, horizontal, vertical};
    }

    /**
     * @param all Inset on every side.
     * @return Uniform padding in canvas units.
     */
    constexpr Padding padding(float all) { return padding(all, all); }

    /// Manual coordinates measured from the full parent origin.
    struct Position
    {
        float x = 0; ///< Distance right.
        float y = 0; ///< Distance down.
    };

    /**
     * @param x Distance right of the parent's left edge.
     * @param y Distance below the parent's top edge.
     * @return Manual top-left position ignoring parent padding.
     */
    constexpr Position relative(float x, float y) { return {x, y}; }

    /// Place an anchor on the child relative to an alignment point on the parent.
    struct Placement
    {
        Point anchor = Point::TopLeft; ///< Child point placed at the reference plus offset.
        Alignment alignment = inside(Point::TopLeft); ///< Parent point and offset convention.
        SDL_FPoint offset = {}; ///< Additional displacement in alignment coordinates.

        /**
         * @brief Convert between signed placement offsets and canvas movement.
         * @param delta Displacement in either coordinate system.
         * @return Displacement with reversed axes flipped. Applying twice restores the input.
         */
        constexpr SDL_FPoint orientDelta(SDL_FPoint delta) const
        {
            const auto p = pointFactors(alignment.point);
            // At the near edge, inside is positive. At the far edge it is negative.
            // A centred axis has no edge, so outside never reverses it.
            const float nearSign = alignment.direction == OffsetDirection::Inside ? 1.0f : -1.0f;
            const auto sign = [nearSign](float factor) {
                if (factor == 0.5f)
                    return 1.0f;
                return factor == 0 ? nearSign : -nearSign;
            };
            return {delta.x * sign(p.x), delta.y * sign(p.y)};
        }

        /**
         * @brief Resolve against a reference rectangle already selected by the parent.
         * @param area Padded interior for inside alignment, full rectangle for outside.
         * @param child Dimensions after applying stretch and limits.
         * @return Rectangle in the same space as area.
         */
        constexpr SDL_FRect resolve(SDL_FRect area, Size child) const
        {
            const auto p = pointFactors(alignment.point);
            const auto a = pointFactors(anchor);
            const auto delta = orientDelta(offset);
            return {area.x + area.w * p.x - child.width * a.x + delta.x,
                    area.y + area.h * p.y - child.height * a.y + delta.y,
                    child.width, child.height};
        }
    };

    /// A single request is either aligned (default inside top left) or manual.
    using Positioning = std::variant<Placement, Position>;

    /**
     * @param anchor Point on the child.
     * @param alignment Parent point, reference rectangle and offset direction.
     * @param offset Additional distance in alignment coordinates.
     * @return Aligned request. For example, align(Point::TopRight, outside(Point::BottomLeft), {20, 10}).
     */
    constexpr Placement align(Point anchor, Alignment alignment, SDL_FPoint offset = {})
    {
        return {anchor, alignment, offset};
    }

    /**
     * @param point Shared anchor and inside alignment point.
     * @return Aligned request relative to the parent's padded interior.
     */
    constexpr Placement align(Point point) { return align(point, inside(point)); }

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
