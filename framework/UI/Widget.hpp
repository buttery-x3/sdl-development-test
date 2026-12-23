#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <utility>
#include <vector>

namespace UI
{
    class Widget
    {
    public:
        virtual ~Widget() = default;

        // Coordinates are relative to the parent's top-left corner.
        SDL_FRect bounds;

        template<typename T>
        T& createChild(typename T::Options options)
        {
            auto child = std::make_unique<T>(options);
            child->parent = this;
            T& reference = *child;
            children.push_back(std::move(child));
            return reference;
        }

        SDL_FRect screenBounds() const
        {
            SDL_FRect result = bounds;
            if (parent)
            {
                const SDL_FRect parentBounds = parent->screenBounds();
                result.x += parentBounds.x;
                result.y += parentBounds.y;
            }
            return result;
        }

        void render(SDL_Renderer* renderer)
        {
            layoutChildren();
            draw(renderer, screenBounds());
            for (const auto& child : children)
                child->render(renderer);
        }

    protected:
        explicit Widget(SDL_FRect bounds) : bounds(bounds) {}

        // Derived widgets can position children while ownership stays private.
        const auto& childWidgets() const { return children; }

        virtual void layoutChildren() {}
        virtual void draw(SDL_Renderer* renderer, const SDL_FRect& area) const = 0;

    private:
        Widget* parent = nullptr;
        std::vector<std::unique_ptr<Widget>> children;
    };
}
 
