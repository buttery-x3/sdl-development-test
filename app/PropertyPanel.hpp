/**
 * @file
 * @brief Generate read-only rows and nested groups from reflected data.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyBinding.hpp"
#include "PropertyDisplay.hpp"
#include "PropertyRow.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/**
 * @brief Reuse one column of readouts while the reflected root type stays the same.
 * @ingroup sandbox
 * Supply a fresh view on each refresh. Only descriptors, widgets and display caches
 * survive the call. The replaceable column retires at EndFrame on a type change.
 */
class PropertyPanel : public UI::Container
{
public:
    /// Shared layout and application-specific text for the root and empty states.
    struct Options
    {
        UI::WidgetOptions widget = {}; ///< Shared widget policies.
        UI::LayoutOptions layout = {}; ///< Bounds of the persistent panel.
        std::string heading = {}; ///< Optional heading above the type row.
        std::string emptyText = {}; ///< Optional message when no root is supplied.
    };

    /**
     * @param selected Theme shared by the panel and generated controls.
     * @param options Panel geometry and headings, copied for subsequent rebuilds.
     */
    PropertyPanel(UI::ThemeHandle selected, const Options& options)
        : Container(selected, {.widget = options.widget, .layout = options.layout}),
          rootHeading(options.heading), emptyText(options.emptyText) {}

    /**
     * @brief Refresh readouts synchronously, building widgets only when the type changes.
     * @param root Current reflected data or an empty view to clear the column.
     * @return False on column retirement, read or text update failure.
     * @note Widget construction exceptions propagate to the caller.
     */
    bool refresh(const Reflection::Value& root)
    {
        if ((!column || root.type() != displayedType) && !rebuild(root.type()))
            return false;
        for (auto& field : fields)
            if (!field.refresh(field.binding.read(root)))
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
        PropertyBinding binding; ///< Complete path, independent of any inspected instance.
        std::vector<Field> children = {}; ///< Nested fields share one read of their owner per refresh.
        UI::Label* label = nullptr; ///< Column-owned value label for a leaf only.
        UI::Panel* swatch = nullptr; ///< Optional column-owned tint sample beside the RGBA value.
        std::string displayed; ///< Last text accepted by SDL_ttf.

        /**
         * @brief Traverse a fresh read, including getter snapshots, without retaining object pointers.
         * @param value This field's freshly resolved value, shared by all child reads.
         * @return Whether all affected labels are current.
         */
        bool refresh(const Reflection::Value& value)
        {
            if (!label)
            {
                if (!value)
                    return false;
                // Reuse this group, including getter snapshots, instead of replaying each full path.
                for (auto& child : children)
                    if (!child.refresh(child.binding.property().read(value)))
                        return false;
                return true;
            }

            auto text = PropertyDisplay::format(binding.property(), value);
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
     * @return False if retiring the old column or updating the type label failed.
     */
    bool rebuild(const Reflection::Type* type)
    {
        if (column && !column->destroy())
            return false;
        fields.clear();
        displayedType = nullptr;
        column = &createChild<UI::Container>({
            .widget = {
                .name = "Properties",
                .hitTestMode = UI::HitTestMode::Disabled,
                .allowDirectDestruction = true
            },
            .layout = {
                .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
            },
            .spacing = 6
        });

        if (!type)
        {
            if (!emptyText.empty())
                heading(emptyText, 0);
            return true;
        }
        if (!rootHeading.empty())
            heading(rootHeading, 0);
        if (!row("Type", 0).setText(type->name().data()))
            return false;
        std::vector<const Reflection::Type*> path;
        populate(*type, fields, path, nullptr);
        displayedType = type;
        return true;
    }

    /**
     * @brief Group inherited scalar fields by declaring class and expand nested descriptions.
     * @param type Description whose property list already includes all inherited fields.
     * @param output Bindings for this level of the property tree.
     * @param parent Path to the containing group, or nullptr at the root.
     * @param path Enclosing descriptions. Stop at a repeated type to avoid recursive getters.
     */
    void populate(const Reflection::Type& type, std::vector<Field>& output,
                  std::vector<const Reflection::Type*>& path, const PropertyBinding* parent)
    {
        const auto depth = static_cast<unsigned>(path.size());
        path.push_back(&type);
        const Reflection::Type* section = nullptr;
        const auto& properties = type.properties();
        for (std::size_t index = 0; index < properties.size(); ++index)
        {
            const auto& property = properties[index];
            auto& field = output.emplace_back(Field{.binding = PropertyBinding(property, parent), .displayed = {}});
            const auto caption = PropertyDisplay::caption(property);
            if (PropertyDisplay::grouped(property.type()) &&
                std::find(path.begin(), path.end(), &property.type()) == path.end())
            {
                heading(caption, depth);
                populate(property.type(), field.children, path, &field.binding);
                section = nullptr;
                continue;
            }

            // Each base contributes a prefix. Find the class that introduced this row.
            const auto* declaring = &type;
            while (declaring->base() && index < declaring->base()->properties().size())
                declaring = declaring->base();
            if (!depth && declaring->base() && section != declaring)
                heading(PropertyDisplay::caption(declaring->name()), 0);
            section = declaring;

            const bool colour = property.type().native() == typeid(SDL_Color);
            field.label = &row(caption, depth, colour ? &field.swatch : nullptr);
        }
        path.pop_back();
    }

    /**
     * @param text Section title or empty-selection message copied on creation.
     * @param depth Number of containing groups.
     */
    void heading(const std::string& text, unsigned depth)
    {
        column->createChild<UI::Label>({
            .widget = {.name = text},
            .layout = {
                .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                .padding = UI::Padding::edges({
                    .left = depth * 10.0f, .top = fields.empty() ? 0.0f : 6.0f, .bottom = 2
                })
            },
            .text = {.value = text, .style = AppStyles::section()}
        });
    }

    /**
     * @brief Add a passive value label to a protected property row.
     * @param caption Human-readable label copied during construction.
     * @param depth First-level rows align with the root. Further nesting indents the caption.
     * @param swatch Optional destination for the borrowed colour sample.
     * @return Borrowed label owned by the new row.
     */
    UI::Label& row(const std::string& caption, unsigned depth, UI::Panel** swatch = nullptr)
    {
        const float indent = depth > 1 ? (depth - 1) * 10.0f : 0;
        auto& property = column->createChild<PropertyRow>({
            .widget = {.name = caption},
            .layout = {
                .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                .padding = UI::Padding::edges({.left = indent})
            },
            .caption = caption.c_str()
        });
        auto& area = property.content();
        if (swatch)
            *swatch = &area.createChild<UI::Panel>({
                .widget = {.name = "Tint"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(14), .height = UI::Dimension::fixed(14)},
                    .position = UI::Position::aligned({.anchor = UI::Point::Left, .alignment = UI::Point::Left}),
                    .affectsParentSize = false
                }
            });
        return area.createChild<ValueLabel>({
            .widget = {.name = "Value"},
            .layout = {
                .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                .padding = UI::Padding::edges({.left = swatch ? 20.0f : 0.0f})
            }
        });
    }

    std::string rootHeading; ///< Application-supplied root caption.
    std::string emptyText; ///< Message used when the target is unavailable.
    UI::Container* column = nullptr; ///< Panel-owned branch replaced on type changes.
    const Reflection::Type* displayedType = nullptr; ///< Cached type only, never an object address.
    std::vector<Field> fields; ///< Bindings and display caches for this column.
};
