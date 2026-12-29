/**
 * @file
 * @brief Build stroke triangles independently of SDL rendering.
 * @ingroup graphics
 */
#pragma once

#include "Geometry.hpp"
#include "Stroke.hpp"
#include "../Math/Vector2.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>

// Build indexed triangles in renderer coordinates before submitting the stroke to the renderer.
namespace Graphics
{
    // StrokeMesh appends connected sections to the output geometry, sharing vertices at joins.
    namespace Internal
    {
        /**
         * @brief Append cross-sections to a single indexed stroke mesh.
         * @ingroup graphics
         * Each section runs from transparent edge to core, across the core, then
         * back to transparent. Its first vertex index identifies the whole section.
         */
        struct StrokeMesh
        {
            Geometry& mesh; ///< Borrowed output for this build.
            SDL_FColor colour; ///< Core colour with fractional width coverage applied.
            float inner; ///< Half-width of the solid core in renderer units.
            float outer; ///< Distance to the transparent edge, one unit beyond the core.
            static constexpr int maxArcSteps = 128; ///< Upper bound on subdivisions per cap or join.

            /// Vertex pair along one radius of a rounded edge.
            struct Rim
            {
                int core; ///< Index at full stroke opacity.
                int fade; ///< Index at zero opacity.
            };

            /**
             * @brief Fill a curved edge with a triangle fan and a matching alpha fringe.
             * @param centre Centre of the arc in renderer coordinates.
             * @param radial Initial outward unit vector.
             * @param sweep Signed angle in radians, positive clockwise.
             * @param pivot Core vertex from which the fan spreads.
             * @param first Existing rim of the incoming section.
             * @param last Existing rim of the outgoing section.
             */
            void arc(SDL_FPoint centre, SDL_FPoint radial, float sweep, int pivot, Rim first, Rim last)
            {
                using namespace Math;
                // A step near 1/sqrt(radius) radians keeps chord error near 1/8 unit
                // until the subdivision limit. Reuse exact endpoints to avoid seams.
                const float estimate = std::abs(sweep) * std::sqrt(outer);
                int steps = static_cast<int>(std::clamp(std::ceil(estimate), 1.f, float(maxArcSteps)));
                // A semicircle needs a vertex at its tip to reach its full length.
                if (std::abs(sweep) == std::numbers::pi_v<float> && steps % 2)
                    ++steps;
                const auto tangent = Math::perpendicular(radial);
                const SDL_FColor fade{colour.r, colour.g, colour.b, 0};
                auto previous = first;
                for (int i = 1; i <= steps; ++i)
                {
                    auto next = last;
                    if (i < steps)
                    {
                        const float angle = sweep * i / steps;
                        const auto unit = radial * std::cos(angle) + tangent * std::sin(angle);
                        const int index = static_cast<int>(mesh.vertices.size());
                        mesh.vertices.push_back({centre + unit * inner, colour, {}});
                        mesh.vertices.push_back({centre + unit * outer, fade, {}});
                        next = {index, index + 1};
                    }
                    mesh.indices.insert(mesh.indices.end(), {
                        pivot, previous.core, next.core,
                        previous.core, previous.fade, next.fade,
                        previous.core, next.fade, next.core
                    });
                    previous = next;
                }
            }

            /**
             * @brief Add two core vertices and their transparent neighbours.
             * @param a Transparent edge on the negative normal side.
             * @param b Start of the core.
             * @param c End of the core.
             * @param d Transparent edge on the positive normal side.
             * @return Index of the first vertex.
             */
            int section(SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FPoint d)
            {
                const int index = static_cast<int>(mesh.vertices.size());
                const SDL_FColor fade{colour.r, colour.g, colour.b, 0};
                mesh.vertices.insert(mesh.vertices.end(), {
                    {a, fade, {}}, {b, colour, {}}, {c, colour, {}}, {d, fade, {}}
                });
                return index;
            }

            /**
             * @brief Bridge two sections with a central strip and two fading strips.
             * @param a Earlier section index.
             * @param b Later section index.
             */
            void connect(int a, int b)
            {
                mesh.indices.insert(mesh.indices.end(), {
                    a + 1, b + 1, b + 2, a + 1, b + 2, a + 2,
                    a, b, b + 1, a, b + 1, a + 1,
                    b + 3, a + 3, a + 2, b + 3, a + 2, b + 2
                });
            }

            /**
             * @brief Finish a flat endpoint with a fading strip.
             * @param point Reference position on the segment.
             * @param direction Unit direction along the path.
             * @param inset Signed distance towards the segment interior, negative at the end.
             * @param distance Distance along the segment from point to the endpoint.
             * @return Section index for the adjoining segment.
             */
            int flatCap(SDL_FPoint point, SDL_FPoint direction, float inset, float distance = 0)
            {
                using namespace Math;
                const auto normal = Math::perpendicular(direction);
                const auto core = point + direction * (distance + inset);
                const auto edge = point + direction * (distance + inset - std::copysign(1.f, inset));
                const int i = section(edge - normal * outer, core - normal * inner,
                                      core + normal * inner, edge + normal * outer);
                // Mirror the diagonal at opposite ends to keep their coverage symmetric.
                if (inset > 0)
                    mesh.indices.insert(mesh.indices.end(), {i + 3, i, i + 1, i + 3, i + 1, i + 2});
                else
                    mesh.indices.insert(mesh.indices.end(), {i, i + 3, i + 2, i, i + 2, i + 1});
                return i;
            }

            /**
             * @brief Build a semicircle facing away from the open path.
             * @param point Exact endpoint.
             * @param direction Unit vector along the path.
             * @param start True at the first endpoint, false at the last.
             * @return Section index for the adjoining segment.
             */
            int roundCap(SDL_FPoint point, SDL_FPoint direction, bool start)
            {
                using namespace Math;
                const auto normal = Math::perpendicular(direction);
                const int i = section(point - normal * outer, point - normal * inner,
                                      point + normal * inner, point + normal * outer);
                const int pivot = static_cast<int>(mesh.vertices.size());
                mesh.vertices.push_back({point, colour, {}});
                const float sweep = std::numbers::pi_v<float>;
                arc(point, -normal, start ? -sweep : sweep, pivot, {i + 1, i}, {i + 2, i + 3});
                return i;
            }

            /**
             * @brief Apply the requested cap to an open segment endpoint.
             * @param point Exact endpoint.
             * @param origin First point of the segment, used for flat cap placement.
             * @param direction Unit vector along the path.
             * @param length Length of this segment.
             * @param start True for the first endpoint.
             * @param stroke Cap type and full width.
             * @return Section index for the adjoining segment.
             */
            int cap(SDL_FPoint point, SDL_FPoint origin, SDL_FPoint direction, float length,
                    bool start, const Stroke& stroke)
            {
                if (stroke.cap == LineCap::Round)
                    return roundCap(point, direction, start);

                const bool square = stroke.cap == LineCap::Square;
                const float extension = square ? stroke.thickness * 0.5f : 0;
                const float inset = square ? 0.5f : std::min(0.5f, length * 0.5f);
                return start ? flatCap(origin, direction, inset, -extension)
                             : flatCap(origin, direction, -inset, length + extension);
            }

            /**
             * @brief Intersect adjacent edges or bridge the outside of a bevel or round join.
             * @param point Corner position.
             * @param incoming Unit direction arriving at the corner.
             * @param outgoing Unit direction leaving the corner.
             * @param room Half the shorter neighbouring length, limiting inside folds.
             * @param stroke Join choice and miter limit.
             * @return Section indices facing the previous and next segments respectively.
             */
            std::array<int, 2> join(SDL_FPoint point, SDL_FPoint incoming, SDL_FPoint outgoing,
                                    float room, const Stroke& stroke)
            {
                using namespace Math;
                const auto a = Math::perpendicular(incoming);
                const auto b = Math::perpendicular(outgoing);
                const auto sum = a + b;
                // At a reversal there is no bisector. Finish and restart at the same point.
                if (Math::lengthSquared(sum) < 1e-10f)
                {
                    if (stroke.join == LineJoin::Round)
                    {
                        // Both legs retrace the same section. Draw the semicircle only once.
                        const int end = roundCap(point, incoming, false);
                        return {end, section(point - b * outer, point - b * inner,
                                             point + b * inner, point + b * outer)};
                    }
                    const float inset = std::min(0.5f, room);
                    return {flatCap(point, incoming, -inset), flatCap(point, outgoing, inset)};
                }

                const auto bisector = Math::normalise(sum);
                const float cosine = std::clamp(Math::dot(bisector, a), 0.f, 1.f);
                const float sine = std::abs(Math::dot(bisector, incoming));
                const float turn = Math::cross(incoming, outgoing);
                if (turn == 0 || (stroke.join == LineJoin::Miter && cosine * stroke.miterLimit >= 1 &&
                                  outer * sine <= room * cosine))
                {
                    // Projecting the miter onto either normal must recover the stroke width.
                    const auto miter = bisector / cosine;
                    const int i = section(point - miter * outer, point - miter * inner,
                                          point + miter * inner, point + miter * outer);
                    return {i, i};
                }

                // The inside intersection is shared. Limit its reach on short segments
                // so neighbouring corners cannot pass one another along the same edge.
                const float side = turn > 0 ? 1.f : -1.f;
                const auto inside = bisector * (side / std::max(cosine, outer * sine / room));
                const auto insideCore = point + inside * inner;
                const auto insideFade = point + inside * outer;

                // Extend the fringe along each segment so the cut also fades over one unit.
                const bool round = stroke.join == LineJoin::Round;
                const float extension = round ? 0.f : sine / (1 + cosine);
                const auto corner = [&](SDL_FPoint normal, SDL_FPoint forward) {
                    const auto core = point - normal * (side * inner);
                    const auto fade = point - normal * (side * outer) + forward * extension;
                    return turn > 0 ? section(fade, core, insideCore, insideFade)
                                    : section(insideFade, insideCore, core, fade);
                };
                const int first = corner(a, incoming);
                const int last = corner(b, -outgoing);
                if (round)
                {
                    // Fan from the common inside corner, covering only the gap between legs.
                    const int core = turn > 0 ? 1 : 2;
                    const int fade = turn > 0 ? 0 : 3;
                    const float sweep = std::atan2(turn, Math::dot(incoming, outgoing));
                    arc(point, a * -side, sweep, first + (3 - core),
                        {first + core, first + fade}, {last + core, last + fade});
                }
                else
                    connect(first, last);
                return {first, last};
            }
        };
    }

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Replace a mesh with one continuous anti-aliased stroke without a renderer.
     * @param geometry Caller-owned output. Cleared on empty input or failure.
     * @param points Borrowed finite renderer positions. Consecutive duplicates are skipped.
     * @param stroke Appearance, nonnegative width and miter limit of at least one.
     * @param closed Connect last to first. Two distinct consecutive points always draw one segment.
     * @return False on invalid dimensions or excessive input. Invisible paths succeed with an empty mesh.
     * @note Tight corners also bevel if a miter would extend past half an adjacent segment.
     * At reversals a round join forms one semicircle, other joins get flat ends.
     * Retraced or self-crossing portions can blend more than once.
     * @code
     * Graphics::Geometry mesh;
     * const SDL_FPoint points[] = {{10, 20}, {80, 40}, {100, 10}};
     * if (Graphics::buildStroke(mesh, points, {.thickness = 3}))
     *     Graphics::draw(mesh);
     * @endcode
     */
    inline bool buildStroke(Geometry& geometry, std::span<const SDL_FPoint> points,
                            const Stroke& stroke, bool closed = false)
    {
        using namespace Math;
        geometry.clear();
        if (!std::isfinite(stroke.thickness) || stroke.thickness < 0 ||
            !std::isfinite(stroke.miterLimit) || stroke.miterLimit < 1)
            return SDL_SetError("Stroke requires finite nonnegative thickness and miter limit >= 1");
        // One bridge per point plus either another bridge or nine indices per arc step.
        const std::size_t maxIndices = (stroke.join == LineJoin::Round || stroke.cap == LineCap::Round)
                                     ? 18 + 9 * Internal::StrokeMesh::maxArcSteps : 36;
        if (points.size() > std::numeric_limits<int>::max() / maxIndices)
            return SDL_SetError("Stroke exceeds SDL geometry limits");

        const auto same = [](SDL_FPoint a, SDL_FPoint b) { return a.x == b.x && a.y == b.y; };
        while (closed && points.size() > 1 && same(points.front(), points.back()))
            points = points.first(points.size() - 1);

        // Count distinct consecutive points without allocating a filtered copy.
        std::size_t count = 0;
        SDL_FPoint previous{};
        for (const auto point : points)
        {
            if (!std::isfinite(point.x) || !std::isfinite(point.y))
                return SDL_SetError("Stroke requires finite positions");
            if (!count || !same(previous, point))
                ++count;
            previous = point;
        }
        if (count < 2 || !stroke.thickness || !stroke.colour.a)
            return true;
        closed = closed && count > 2;

        const auto colour = stroke.colour;
        const float inner = std::max(0.f, (stroke.thickness - 1) * 0.5f);
        Internal::StrokeMesh builder{geometry,
            {colour.r / 255.f, colour.g / 255.f, colour.b / 255.f,
             (colour.a / 255.f) * std::min(1.f, stroke.thickness)}, inner, inner + 1};

        // On closed paths, arrive at the first corner from the final point.
        SDL_FPoint incoming{};
        float previousLength = 0;
        if (closed)
        {
            const auto delta = points.front() - points.back();
            previousLength = Math::length(delta);
            if (!std::isfinite(previousLength))
                return SDL_SetError("Stroke requires finite segment lengths");
            incoming = delta / previousLength;
        }

        int first = -1, last = -1;
        for (std::size_t i = 0; i < points.size();)
        {
            const auto point = points[i];
            do { ++i; } while (i < points.size() && same(point, points[i]));
            if (i == points.size() && !closed)
            {
                const int end = builder.cap(point, previous, incoming, previousLength, false, stroke);
                builder.connect(last, end);
                break;
            }

            const auto delta = (i < points.size() ? points[i] : points.front()) - point;
            const float length = Math::length(delta);
            if (!std::isfinite(length))
            {
                geometry.clear();
                return SDL_SetError("Stroke requires finite segment lengths");
            }
            const auto outgoing = delta / length;
            if (last < 0 && !closed)
            {
                if (count == 2 && stroke.cap == LineCap::Butt)
                    builder.colour.a *= std::min(1.f, length);
                last = builder.cap(point, point, outgoing, length, true, stroke);
            }
            else
            {
                const float room = 0.5f * std::min(length, previousLength);
                const auto [entry, exit] = builder.join(point, incoming, outgoing, room, stroke);
                if (last < 0)
                    first = entry;
                else
                    builder.connect(last, entry);
                last = exit;
            }
            previousLength = length;
            previous = point;
            incoming = outgoing;
        }
        if (closed)
            builder.connect(last, first);
        return true;
    }

    /**
     * @brief Build a two-point stroke with the selected cap at both ends.
     * @param geometry Caller-owned output, replaced on each build.
     * @param start First endpoint in renderer coordinates.
     * @param end Last endpoint in renderer coordinates.
     * @param stroke Appearance and width of the line.
     * @return True on success, including an empty mesh for zero length.
     */
    inline bool buildStroke(Geometry& geometry, SDL_FPoint start, SDL_FPoint end, const Stroke& stroke)
    {
        const std::array points{start, end};
        return buildStroke(geometry, points, stroke);
    }

    /** @} */
}
