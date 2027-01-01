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
 * Position::manual() places the child's top left from the full parent origin.
 * Position::aligned() matches a child anchor to a parent alignment point.
 * Omitted positioning matches both top left corners using the padded interior.
 * OffsetDirection::Inside uses that interior and directs positive edge offsets inward.
 * OffsetDirection::Outside uses the full rectangle even at zero offset and directs
 * positive edge offsets outward. Centred axes always use right and down.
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
 * Padding defaults to the widget's own style insets, or zero if it has none.
 * A parent's padding affects placement but never becomes the child's padding.
 * Explicit padding replaces all four style edges. Padding::none() clears them.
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
 * and subtracted for hit testing. The canvas constrains its direct children and
 * window hosts constrain their direct windows. Only resolved positions change.
 * Ordinary children and oversized windows can overflow their parents. Drawing
 * and new hits stop at the canvas boundary. Pending branches are skipped.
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
     * @brief Keep a rectangle inside a canvas or window host without changing its size.
     * @param area Requested rectangle relative to the enclosing top-left corner.
     * @param extent Available dimensions in layout units.
     * @return Closest fitting position, pinned to zero on each oversized axis.
     */
    constexpr SDL_FRect constrainToBounds(SDL_FRect area, Size extent)
    {
        area.x = std::clamp(area.x, 0.0f, std::max(0.0f, extent.width - area.w));
        area.y = std::clamp(area.y, 0.0f, std::max(0.0f, extent.height - area.h));
        return area;
    }

    /** @} */

    /**
     * @brief Bounds for a dynamic or stretched axis in canvas units. The minimum wins conflicting limits.
     * @ingroup layout
     */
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

    /**
     * @brief A single axis request. Each alternative carries only the data its layout rule uses.
     * @ingroup layout
     */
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
     * @ingroup layout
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

    /**
     * @brief Vertical stacks advance downwards. Horizontal stacks advance to the right.
     * @ingroup layout
     */
    enum class Direction { Vertical, Horizontal };

    /**
     * @brief Reference points on a rectangle, in rows from top to bottom.
     * @ingroup layout
     */
    enum class Point
    {
        TopLeft, Top, TopRight,
        Left, Middle, Right,
        BottomLeft, Bottom, BottomRight
    };

    /**
     * @brief Select the parent reference rectangle even at zero displacement, and orient positive edge offsets.
     * @ingroup layout
     */
    enum class OffsetDirection
    {
        Inside, ///< Use the padded interior and move towards the centre.
        Outside ///< Use the full parent rectangle and move away from the centre.
    };

    /**
     * @brief Displacement in canvas units. Centred axes always increase rightwards or downwards.
     * @ingroup layout
     */
    struct Offset
    {
        OffsetDirection direction = OffsetDirection::Inside; ///< Selects padding and edge signs even when x and y are zero.
        float x = 0; ///< Horizontal displacement from the parent alignment point.
        float y = 0; ///< Vertical displacement from the parent alignment point.
    };

    /**
     * @brief Child alignment across a container's stacking direction.
     * @ingroup layout
     */
    enum class CrossAlignment { Start, Middle, End };

    /** @addtogroup layout
     *  @{
     */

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

    /** @} */

    /**
     * @brief Nonnegative distances per axis in canvas units.
     * @ingroup layout
     */
    struct SymmetricPadding
    {
        float horizontal = 0; ///< Amount on each of the left and right edges.
        float vertical = 0;   ///< Amount on each of the top and bottom edges.
    };

    /**
     * @brief Concrete style and layout margins in canvas units. Excess padding leaves zero inner extent.
     * @ingroup layout
     */
    struct Insets
    {
        float left = 0;   ///< Space before the inner left edge.
        float top = 0;    ///< Space above the inner top edge.
        float right = 0;  ///< Space after the inner right edge.
        float bottom = 0; ///< Space below the inner bottom edge.

        /**
         * @param amount Nonnegative distance on each edge in canvas units.
         * @return Four equal insets.
         */
        static constexpr Insets uniform(float amount) { return {amount, amount, amount, amount}; }

        /**
         * @param values Distances on each opposing pair of edges.
         * @return Four concrete insets for a style or layout calculation.
         */
        static constexpr Insets symmetric(SymmetricPadding values)
        {
            return {values.horizontal, values.vertical, values.horizontal, values.vertical};
        }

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
     * @ingroup layout
     * @brief Widget padding request. Explicit modes replace all style edges in canvas units.
     * Supply nonnegative distances. Resolving preserves the original mode for inspection.
     * @code
     * button.padding = UI::Padding::inherit();
     * button.padding = UI::Padding::none();
     * button.padding = UI::Padding::uniform(12);
     * button.padding = UI::Padding::symmetric({.horizontal = 12, .vertical = 8});
     * button.padding = UI::Padding::edges({.top = 6, .bottom = 2});
     * @endcode
     */
    class Padding
    {
    public:
        /// Select the widget's own style insets.
        struct Inherit {};
        /// Suppress all style insets.
        struct None {};
        /// One distance shared by all edges.
        struct Uniform
        {
            float amount; ///< Distance on each edge in canvas units.
        };

        /// Inspect the original choice, including distinct requests with identical numeric results.
        using Request = std::variant<Inherit, None, Uniform, SymmetricPadding, Insets>;

        /// Omitted padding inherits the effective style, or zero on widgets without style insets.
        constexpr Padding() = default;

        /// @return A request for this widget's style insets, independent of its parent's padding.
        static constexpr Padding inherit() { return {}; }

        /// @return Explicit zero insets even when the style supplies nonzero values.
        static constexpr Padding none() { return Padding(None{}); }

        /**
         * @param amount Distance on every edge in canvas units.
         * @return A single-value override.
         */
        static constexpr Padding uniform(float amount) { return Padding(Uniform{amount}); }

        /**
         * @param values Horizontal and vertical distances in canvas units.
         * @return A paired-edge override. Omitted axes receive zero.
         */
        static constexpr Padding symmetric(SymmetricPadding values) { return Padding(values); }

        /**
         * @param values Individual edge distances in canvas units.
         * @return A four-edge override. Omitted edges receive zero.
         */
        static constexpr Padding edges(Insets values) { return Padding(values); }

        /// @return True only when the style supplies the insets.
        constexpr bool isInherited() const { return std::holds_alternative<Inherit>(rule); }

        /// @return Borrowed request. Reinspect after replacing this padding.
        constexpr const Request& request() const { return rule; }

        /**
         * @param styleInsets Concrete margins from the effective style, zero by default.
         * @return Margins for layout without changing the stored request.
         */
        constexpr Insets resolve(Insets styleInsets = {}) const
        {
            if (isInherited())
                return styleInsets;
            if (std::holds_alternative<None>(rule))
                return {};
            if (const auto* uniform = std::get_if<Uniform>(&rule))
                return Insets::uniform(uniform->amount);
            if (const auto* symmetric = std::get_if<SymmetricPadding>(&rule))
                return Insets::symmetric(*symmetric);
            return std::get<Insets>(rule);
        }

    private:
        /**
         * @brief Construct through a named factory.
         * @param value Explicit spacing rule and its parameters.
         */
        constexpr explicit Padding(Request value) : rule(value) {}

        Request rule = Inherit{}; ///< Original request retained independently of style resolution.
    };

    /**
     * @brief Manual coordinates measured from the full parent origin.
     * @ingroup layout
     */
    struct ManualPosition
    {
        float x = 0; ///< Distance right.
        float y = 0; ///< Distance down.
    };

    /**
     * @brief Place a point on the child relative to a point on the parent.
     * @ingroup layout
     */
    struct AlignedPosition
    {
        Point anchor = Point::TopLeft; ///< Child point placed at the reference plus offset.
        Point alignment = Point::TopLeft; ///< Parent point on the rectangle chosen by offset.direction.
        Offset offset = {}; ///< Defaults to the padded interior with zero displacement.

        /// @return Offset converted to signed canvas displacement using the parent alignment.
        constexpr SDL_FPoint displacement() const
        {
            const auto p = pointFactors(alignment);
            // At the near edge, inside is positive. At the far edge it is negative.
            // A centred axis has no edge, so outside never reverses it.
            const float nearSign = offset.direction == OffsetDirection::Inside ? 1.0f : -1.0f;
            const auto sign = [nearSign](float factor) {
                if (factor == 0.5f)
                    return 1.0f;
                return factor == 0 ? nearSign : -nearSign;
            };
            return {offset.x * sign(p.x), offset.y * sign(p.y)};
        }

        /**
         * @brief Resolve against a reference rectangle already selected by the parent.
         * @param area Padded interior for inside alignment, full rectangle for outside.
         * @param child Dimensions after applying stretch and limits.
         * @return Rectangle in the same space as area.
         */
        constexpr SDL_FRect resolve(SDL_FRect area, Size child) const
        {
            const auto p = pointFactors(alignment);
            const auto a = pointFactors(anchor);
            const auto delta = displacement();
            return {area.x + area.w * p.x - child.width * a.x + delta.x,
                    area.y + area.h * p.y - child.height * a.y + delta.y,
                    child.width, child.height};
        }
    };

    /**
     * @ingroup layout
     * @brief Request either manual coordinates or aligned placement. Containers override both.
     * @code
     * panel.position = UI::Position::manual({.x = 100, .y = 50});
     * badge.position = UI::Position::aligned({
     *     .anchor = UI::Point::TopRight,
     *     .alignment = UI::Point::BottomLeft,
     *     .offset = {.direction = UI::OffsetDirection::Outside, .x = 20, .y = 10}
     * });
     * @endcode
     */
    class Position
    {
        /// Mutually exclusive descriptions of a child's position.
        using Request = std::variant<ManualPosition, AlignedPosition>;
        Request request = AlignedPosition{}; ///< Stored independently of the arranged rectangle.

        /**
         * @brief Construct through the named factories.
         * @param value Coordinates or alignment rules to retain.
         */
        constexpr explicit Position(Request value) : request(value) {}

    public:
        /// Match the child's top left to the parent's padded top left.
        constexpr Position() = default;

        /**
         * @param coordinates Child's top left from the full parent origin, in canvas units.
         * @return A manual request that ignores parent padding.
         */
        static constexpr Position manual(ManualPosition coordinates) { return Position(coordinates); }

        /**
         * @param placement Child anchor, parent alignment and optional directed offset.
         * @return An aligned request that follows changes to the parent rectangle.
         */
        static constexpr Position aligned(AlignedPosition placement) { return Position(placement); }

        /// @return True for explicit coordinates relative to the full parent origin.
        constexpr bool isManual() const { return std::holds_alternative<ManualPosition>(request); }

        /// @return True for placement using an anchor and alignment.
        constexpr bool isAligned() const { return std::holds_alternative<AlignedPosition>(request); }

        /// @return True only for inside offsets. Measurement and arrangement use the same padding rule.
        constexpr bool usesParentPadding() const
        {
            const auto* placement = std::get_if<AlignedPosition>(&request);
            return placement && placement->offset.direction == OffsetDirection::Inside;
        }

        /// @return Parent alignment fractions for dynamic measurement, both zero for manual coordinates.
        constexpr SDL_FPoint alignmentFactors() const
        {
            if (const auto* placement = std::get_if<AlignedPosition>(&request))
                return pointFactors(placement->alignment);
            return {};
        }

        /**
         * @param full Full parent rectangle in local coordinates.
         * @param inner Padded interior in the same space.
         * @return Reference rectangle for both stretch allocation and placement.
         */
        constexpr SDL_FRect referenceArea(SDL_FRect full, SDL_FRect inner) const
        {
            return usesParentPadding() ? inner : full;
        }

        /**
         * @param area Rectangle selected by referenceArea().
         * @param child Allocated child size in canvas units.
         * @return Child rectangle in the same space as area.
         */
        constexpr SDL_FRect resolve(SDL_FRect area, Size child) const
        {
            if (const auto* coordinates = std::get_if<ManualPosition>(&request))
                return {area.x + coordinates->x, area.y + coordinates->y, child.width, child.height};
            return std::get<AlignedPosition>(request).resolve(area, child);
        }
    };

    /**
     * @brief Shared layout requests. Omitted fields keep their own defaults during partial initialization.
     * @ingroup layout
     */
    struct LayoutOptions
    {
        SizeRequest size = {}; ///< Independent width and height requests. Omitted axes are fixed at zero.
        Position position = {}; ///< Inside top left by default. Containers override child positions.
        Padding padding = {}; ///< Inherit style insets, or zero when absent. Padding::none() clears them.
        /// Override participation in dynamic parent measurement. Defaults to true for ordinary widgets.
        /// Containers always measure their participating children regardless of this flag.
        std::optional<bool> affectsParentSize = {};
    };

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
