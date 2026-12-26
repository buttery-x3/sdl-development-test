/**
 * @file
 * @brief Arithmetic and geometric operations on SDL_FPoint values.
 * @ingroup math
 */
#pragma once

#include <SDL3/SDL_rect.h>
#include <cmath>

/** @defgroup math Mathematics
 *  @brief Vector operations in 2D coordinates with X right and Y down.
 */

/**
 * @brief Use SDL_FPoint for both positions and displacement vectors.
 * @ingroup math
 * Import the operators locally in functions that need arithmetic on SDL points.
 * Named helpers can always be called directly with the Math:: prefix.
 * @code
 * using namespace Math;
 * const SDL_FPoint start{10, 20}, end{13, 24};
 * const auto direction = Math::normalise(end - start);
 * const auto edge = start + Math::perpendicular(direction) * 2.f;
 * @endcode
 */
namespace Math
{
    /** @addtogroup math
     *  @{
     */

    /**
     * @brief Add two vectors.
     * @param a First vector.
     * @param b Second vector.
     * @return Component-wise sum.
     */
    constexpr SDL_FPoint operator+(SDL_FPoint a, SDL_FPoint b)
    {
        return {a.x + b.x, a.y + b.y};
    }

    /**
     * @brief Subtract two vectors.
     * @param a First vector.
     * @param b Second vector.
     * @return Displacement from b to a.
     */
    constexpr SDL_FPoint operator-(SDL_FPoint a, SDL_FPoint b)
    {
        return {a.x - b.x, a.y - b.y};
    }

    /**
     * @brief Reverse a vector.
     * @param v Input vector.
     * @return Both components negated.
     */
    constexpr SDL_FPoint operator-(SDL_FPoint v)
    {
        return {-v.x, -v.y};
    }

    /**
     * @brief Scale a vector.
     * @param v Input vector.
     * @param scalar Scale factor.
     * @return Both components multiplied by the scalar.
     */
    constexpr SDL_FPoint operator*(SDL_FPoint v, float scalar)
    {
        return {v.x * scalar, v.y * scalar};
    }

    /**
     * @brief Scale a vector with the factor on the left.
     * @param scalar Scale factor.
     * @param v Input vector.
     * @return Scaled vector.
     */
    constexpr SDL_FPoint operator*(float scalar, SDL_FPoint v)
    {
        return v * scalar;
    }

    /**
     * @brief Divide a vector by a scalar.
     * @param v Input vector.
     * @param scalar Nonzero divisor.
     * @return Both components divided by the scalar.
     */
    constexpr SDL_FPoint operator/(SDL_FPoint v, float scalar)
    {
        return {v.x / scalar, v.y / scalar};
    }

    /**
     * @brief Add a vector in place.
     * @param a Vector to update.
     * @param b Second vector.
     * @return Reference to the updated vector.
     */
    constexpr SDL_FPoint& operator+=(SDL_FPoint& a, SDL_FPoint b)
    {
        a = a + b;
        return a;
    }

    /**
     * @brief Subtract a vector in place.
     * @param a Vector to update.
     * @param b Second vector.
     * @return Reference to the updated vector.
     */
    constexpr SDL_FPoint& operator-=(SDL_FPoint& a, SDL_FPoint b)
    {
        a = a - b;
        return a;
    }

    /**
     * @brief Scale a vector in place.
     * @param a Vector to update.
     * @param scalar Scale factor.
     * @return Reference to the updated vector.
     */
    constexpr SDL_FPoint& operator*=(SDL_FPoint& a, float scalar)
    {
        a = a * scalar;
        return a;
    }

    /**
     * @brief Divide a vector by a scalar in place.
     * @param a Vector to update.
     * @param scalar Nonzero divisor.
     * @return Reference to the updated vector.
     */
    constexpr SDL_FPoint& operator/=(SDL_FPoint& a, float scalar)
    {
        a = a / scalar;
        return a;
    }

    /**
     * @brief Measure alignment by the dot product.
     * @param a First vector.
     * @param b Second vector.
     * @return For unit vectors, the cosine of the angle between them.
     */
    constexpr float dot(SDL_FPoint a, SDL_FPoint b)
    {
        return a.x * b.x + a.y * b.y;
    }

    /**
     * @brief Compute the signed 2D cross product.
     * @param a First vector.
     * @param b Second vector.
     * @return Positive for a clockwise turn from a to b in Y-down coordinates, negative for counterclockwise and zero for collinear vectors.
     */
    constexpr float cross(SDL_FPoint a, SDL_FPoint b)
    {
        return a.x * b.y - a.y * b.x;
    }

    /**
     * @brief Compare magnitudes without taking a square root.
     * @param v Input vector.
     * @return Squared length in squared coordinate units.
     */
    constexpr float lengthSquared(SDL_FPoint v)
    {
        return dot(v, v);
    }

    /**
     * @brief Measure vector magnitude.
     * @param v Input vector.
     * @return Length in coordinate units.
     */
    inline float length(SDL_FPoint v)
    {
        return std::hypot(v.x, v.y);
    }

    /**
     * @brief Compare separations without taking a square root.
     * @param a First position.
     * @param b Second position.
     * @return Squared distance between the positions.
     */
    constexpr float distanceSquared(SDL_FPoint a, SDL_FPoint b)
    {
        return lengthSquared(b - a);
    }

    /**
     * @brief Measure straight-line separation.
     * @param a First position.
     * @param b Second position.
     * @return Distance between the positions in coordinate units.
     */
    inline float distance(SDL_FPoint a, SDL_FPoint b)
    {
        return length(b - a);
    }

    /**
     * @brief Extract a direction from a vector.
     * @param v Input vector.
     * @return Unit vector in the same direction, or (0, 0) for a zero vector.
     */
    inline SDL_FPoint normalise(SDL_FPoint v)
    {
        const float magnitude = length(v);
        return magnitude == 0 ? SDL_FPoint{} : v / magnitude;
    }

    /**
     * @brief Rotate 90 degrees clockwise in Y-down coordinates.
     * @param v Input vector.
     * @return Perpendicular vector of the same length.
     */
    constexpr SDL_FPoint perpendicular(SDL_FPoint v)
    {
        return {-v.y, v.x};
    }

    /** @} */
}
