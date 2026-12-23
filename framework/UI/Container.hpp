#pragma once

#include "Widget.hpp"

namespace UI
{
    enum class Direction { Vertical, Horizontal };

    class Container : public Widget
    {
    public:
        struct Options
        {
            SDL_FRect bounds;
            Direction direction = Direction::Vertical;
            float padding = 0;
            float spacing = 0;
        };

        explicit Container(Options options)
            : Widget(options.bounds), direction(options.direction),
              padding(options.padding), spacing(options.spacing) {}

        Direction direction;
        float padding;
        float spacing;

    private:
        void layoutChildren() override
        {
            float x = padding;
            float y = padding;

            for (const auto& child : childWidgets())
            {
                child->bounds.x = x;
                child->bounds.y = y;

                if (direction == Direction::Vertical)
                    y += child->bounds.h + spacing;
                else
                    x += child->bounds.w + spacing;
            }
        }

        // A container only arranges its children.
        void draw(SDL_Renderer*, const SDL_FRect&) const override {}
    };
}
