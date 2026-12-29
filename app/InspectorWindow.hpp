/**
 * @file
 * @brief Read-only inspection of the selected object's reflected properties.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyDisplay.hpp"
#include "PropertyRow.hpp"
#include "Selection.hpp"
#include "../framework/UI/Window.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/**
 * @brief Build rows from type descriptions and sample live values after animation.
 * @ingroup sandbox
 * The window retains descriptors and its own widgets. It borrows the selected object only
 * during refresh(), so a different object of the same type can reuse the entire column.
 */
class InspectorWindow : public UI::Window
{
public:
    /**
     * @brief Create the frame. App calls refresh() after attachment to the canvas.
     * @param selected Effective canvas theme.
     * @param options Initial placement, title and window behaviour.
     */
    InspectorWindow(UI::ThemeHandle selected, const Options& options) : Window(selected, options) {}

    /**
     * @brief Resolve the current handle and refresh the readouts through a const view.
     * @param selection Shared selection after this frame's object updates.
     * @return False when the column or a label could not be created or updated.
     */
    bool refresh(const Selection& selection)
    {
        const auto* selected = selection.get();
        const auto object = selected ? Reflection::view(*selected) : Reflection::Value{};
        if ((!column || object.type() != displayedType) && !rebuild(object.type()))
            return false;
        for (auto& field : fields)
            if (!field.refresh(object))
                return false;
        return true;
    }

private:
    /// Confine long readouts to their allocated slot, including the first frame after rebinding.
    class ValueLabel : public UI::Label
    {
    public:
        using UI::Label::Label;

    private:
        /**
         * @brief Clip horizontally to the value column and preserve the canvas clip.
         * @param renderer Active canvas renderer.
         * @param area Allocated rectangle in renderer coordinates.
         */
        void draw(SDL_Renderer* renderer, const SDL_FRect& area) const override
        {
            if (textSize().x + resolvedInsets().extent().width <= area.w)
            {
                UI::Label::draw(renderer, area);
                return;
            }

            const bool clipped = SDL_RenderClipEnabled(renderer);
            SDL_Rect previous{};
            const SDL_Rect slot = {static_cast<int>(std::ceil(area.x)), static_cast<int>(std::floor(area.y)),
                    static_cast<int>(std::floor(area.w)), static_cast<int>(std::ceil(area.h))};
            SDL_Rect visible = slot;
            if (clipped && (!SDL_GetRenderClipRect(renderer, &previous) ||
                            !SDL_GetRectIntersection(&slot, &previous, &visible)))
                return;
            if (visible.w <= 0 || !SDL_SetRenderClipRect(renderer, &visible))
                return;
            UI::Label::draw(renderer, area);
            SDL_SetRenderClipRect(renderer, clipped ? &previous : nullptr);
        }
    };

    /// One reflected property, represented by either a value label or a group of child fields.
    struct Field
    {
        const Reflection::Property& property; ///< Cached descriptor, independent of the selected instance.
        std::vector<Field> children = {}; ///< Nested fields share one read of their owner per refresh.
        UI::Label* label = nullptr; ///< Column-owned value label for a leaf only.
        UI::Panel* swatch = nullptr; ///< Optional column-owned tint sample beside the RGBA value.
        std::string displayed; ///< Last text accepted by SDL_ttf.

        /**
         * @brief Traverse a fresh read, including getter snapshots, without retaining object pointers.
         * @param owner Current containing object or nested structure.
         * @return Whether all affected labels are current.
         */
        bool refresh(const Reflection::Value& owner)
        {
            const auto value = property.read(owner);
            if (!label)
            {
                if (!value)
                    return false;
                for (auto& child : children)
                    if (!child.refresh(value))
                        return false;
                return true;
            }

            auto text = PropertyDisplay::format(*owner.type(), property, value);
            if (text == displayed)
                return true;
            if (!label->setText(text.c_str()))
                return false;
            if (auto* colour = value.get<SDL_Color>(); swatch && colour)
                swatch->background = *colour;
            displayed = std::move(text);
            return true;
        }
    };

    /**
     * @brief Retire the old column at EndFrame and build the new type's rows once.
     * @param type Runtime description or nullptr for the empty-selection message.
     * @return Whether the entire replacement column was created.
     */
    bool rebuild(const Reflection::Type* type)
    {
        if (column && !column->destroy())
            return false;
        fields.clear();
        displayedType = nullptr;
        column = &content().createChild<UI::Container>({
            .widget = {
                .name = "Properties",
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                },
                .hitTestMode = UI::HitTestMode::Disabled
            },
            .spacing = 6
        });

        if (!type)
            return heading("No object selected", 0);
        if (!heading("Object", 0))
            return false;
        auto* typeLabel = row("Type", 0);
        if (!typeLabel || !typeLabel->setText(type->name().data()))
            return false;
        std::vector<const Reflection::Type*> path;
        if (!populate(*type, fields, path))
            return false;
        displayedType = type;
        return true;
    }

    /**
     * @brief Group inherited scalar fields by declaring class and expand nested descriptions.
     * @param type Description whose property list already includes all inherited fields.
     * @param output Bindings for this level of the property tree.
     * @param path Enclosing descriptions. Stop at a repeated type to avoid recursive getters.
     * @return True if all groups and leaf controls were constructed.
     */
    bool populate(const Reflection::Type& type, std::vector<Field>& output,
                  std::vector<const Reflection::Type*>& path)
    {
        const auto depth = static_cast<unsigned>(path.size());
        path.push_back(&type);
        const Reflection::Type* section = nullptr;
        const auto& properties = type.properties();
        for (std::size_t index = 0; index < properties.size(); ++index)
        {
            const auto& property = properties[index];
            auto& field = output.emplace_back(Field{.property = property, .displayed = {}});
            const auto caption = PropertyDisplay::caption(property.name());
            if (PropertyDisplay::grouped(property.type()) &&
                std::find(path.begin(), path.end(), &property.type()) == path.end())
            {
                if (!heading(caption, depth) || !populate(property.type(), field.children, path))
                    return false;
                section = nullptr;
                continue;
            }

            // Each base contributes a prefix. Find the class that introduced this row.
            const auto* declaring = &type;
            while (declaring->base() && index < declaring->base()->properties().size())
                declaring = declaring->base();
            if (!depth && declaring->base() && section != declaring &&
                !heading(PropertyDisplay::caption(declaring->name()), 0))
                return false;
            section = declaring;

            const bool colour = property.type().native() == typeid(SDL_Color);
            field.label = row(caption, depth, colour ? &field.swatch : nullptr);
            if (!field.label)
                return false;
        }
        path.pop_back();
        return true;
    }

    /**
     * @param text Section title or empty-selection message copied on creation.
     * @param depth Number of containing groups.
     * @return Whether the heading was created.
     */
    bool heading(const std::string& text, unsigned depth)
    {
        return column->createChild<UI::Label>({
            .widget = {
                .name = text,
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                    .padding = UI::Padding::edges({
                        .left = depth * 10.0f, .top = fields.empty() ? 0.0f : 6.0f, .bottom = 2
                    })
                },
                .allowDirectDestruction = false
            },
            .text = {.value = text, .style = AppStyles::section()}
        }).valid();
    }

    /**
     * @brief Add a passive value label to a protected property row.
     * @param caption Human-readable label copied during construction.
     * @param depth First-level rows align with the root. Further nesting indents the caption.
     * @param swatch Optional destination for the borrowed colour sample.
     * @return Column-owned label, or nullptr if either text object failed.
     */
    UI::Label* row(const std::string& caption, unsigned depth, UI::Panel** swatch = nullptr)
    {
        const float indent = depth > 1 ? (depth - 1) * 10.0f : 0;
        auto& property = column->createChild<PropertyRow>({
            .widget = {
                .name = caption,
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                    .padding = UI::Padding::edges({.left = indent})
                },
                .allowDirectDestruction = false
            },
            .caption = caption.c_str()
        });
        auto& area = property.content();
        if (swatch)
            *swatch = &area.createChild<UI::Panel>({
                .widget = {
                    .name = "Tint",
                    .layout = {
                        .size = {.width = UI::Dimension::fixed(14), .height = UI::Dimension::fixed(14)},
                        .position = UI::Position::aligned({.anchor = UI::Point::Left, .alignment = UI::Point::Left}),
                        .affectsParentSize = false
                    },
                    .allowDirectDestruction = false
                }
            });
        auto& value = area.createChild<ValueLabel>({
            .widget = {
                .name = "Value",
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                    .padding = UI::Padding::edges({.left = swatch ? 20.0f : 0.0f})
                },
                .allowDirectDestruction = false
            }
        });
        return property.valid() && value.valid() ? &value : nullptr;
    }

    UI::Container* column = nullptr; ///< Content-owned branch replaced on type changes.
    const Reflection::Type* displayedType = nullptr; ///< Cached type only, never an object address.
    std::vector<Field> fields; ///< Bindings and display caches for this column.
};
