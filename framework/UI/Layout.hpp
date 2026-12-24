/**
 * @file
 * @brief Shared measurements and coordinate spaces used by widget layout.
 * @ingroup layout
 */
#pragma once

#include <SDL3/SDL.h>

/**
 * @defgroup layout Layout
 * @ingroup ui
 * @brief Measure live widgets from children to parents, then arrange from parents to children.
 *
 * @section layout_coordinates Coordinates and ownership
 * Positive X moves right and positive Y moves down. Widget::bounds is the caller's
 * request in canvas units. Layout never writes a calculated position back into it.
 * A free child starts at its requested offset from the parent's top left.
 * Containers replace both offsets with a slot determined by padding and spacing.
 *
 * @section layout_passes Pass order
 * Measurement reads requests and the current pass's child measurements. It must
 * not depend on a previous arrangement. Fixed widgets request their declared size.
 * Arrangement starts at the invisible canvas root at (0, 0). Parents resolve child
 * rectangles before those children arrange their own descendants. A parent can
 * allocate a different rectangle, for example to centre a button's caption.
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
