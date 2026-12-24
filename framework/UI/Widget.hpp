/**
 * @file
 * @brief Base for UI elements that own and render a tree of children.
 * @ingroup ui
 */
#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <utility>
#include <vector>

/** @defgroup ui User interface
 *  @brief Widget ownership, layout and rendering.
 */

/**
 * @brief Retained widgets with parent-relative coordinates.
 * @ingroup ui
 */
namespace UI
{
    /**
     * @brief Base for UI elements that own and render a tree of children.
     * @ingroup ui
     */
    class Widget
    {
    public:
        /// Destroy the widget and its owned descendants.
        virtual ~Widget() = default;

        /// Position relative to the parent and size in canvas units.
        SDL_FRect bounds;

        /**
         * @brief Construct a child and append it to the drawing order.
         * @tparam T Widget subclass constructible from its nested Options type.
         * @param options Initial configuration passed to the child.
         * @return A borrowed reference to the child owned by this widget.
         * @warning Destroying an owning ancestor invalidates the reference.
         *
         * @code
         * UI::Panel parent({.bounds = {20, 20, 200, 100}});
         * auto& child = parent.createChild<UI::Panel>({.bounds = {8, 8, 60, 40}});
         * child.background = {80, 160, 220, 255};
         * @endcode
         */
        template<typename T>
        T& createChild(typename T::Options options)
        {
            auto child = std::make_unique<T>(options);
            child->parent = this;
            // Moving the unique_ptr transfers ownership while the widget stays at the same address.
            T& reference = *child;
            children.push_back(std::move(child));
            return reference;
        }

        /**
         * @brief Accumulate ancestor offsets using the current layout.
         * @return Rectangle relative to the canvas origin, before placement on the render target.
         */
        SDL_FRect canvasBounds() const
        {
            SDL_FRect result = bounds;
            if (parent)
            {
                const SDL_FRect parentBounds = parent->canvasBounds();
                result.x += parentBounds.x;
                result.y += parentBounds.y;
            }
            return result;
        }

        /**
         * @brief Arrange direct children, draw this widget, then render children in creation order.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param origin Canvas origin in renderer coordinates, shared by the whole tree.
         */
        void render(SDL_Renderer* renderer, SDL_FPoint origin = {})
        {
            layoutChildren();
            // Translate only the drawing rectangle. Ancestor offsets are already included.
            SDL_FRect area = canvasBounds();
            area.x += origin.x;
            area.y += origin.y;
            draw(renderer, area);
            for (const auto& child : children)
                child->render(renderer, origin);
        }

    protected:
        /**
         * @brief Initialise a widget's local rectangle.
         * @param bounds Initial position and dimensions in renderer units.
         */
        explicit Widget(SDL_FRect bounds) : bounds(bounds) {}

        /**
         * @brief Access direct children for layout.
         * @return A borrowed collection whose widgets can be repositioned by the derived class.
         */
        const auto& childWidgets() const { return children; }

        /// Override to position direct children before drawing. The default preserves their positions.
        virtual void layoutChildren() {}

        /**
         * @brief Draw this widget's own visuals.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param area Rectangle in renderer coordinates, including the canvas origin.
         */
        virtual void draw(SDL_Renderer* renderer, const SDL_FRect& area) const = 0;

    private:
        // The owning parent outlives its children. A root has no parent.
        Widget* parent = nullptr;
        std::vector<std::unique_ptr<Widget>> children;
    };
}
 
