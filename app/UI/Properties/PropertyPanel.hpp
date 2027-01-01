/**
 * @file
 * @brief Generate readouts or editors and nested groups from reflected data.
 * @ingroup app_properties
 */
#pragma once

#include "PropertyEditors.hpp"
#include "../../Reflection/PropertyFormatting.hpp"
#include "PropertyRow.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/**
 * @defgroup app_properties Property controls
 * @ingroup app_ui
 * @brief Build rows from metadata and route edits through framework bindings.
 */

// Generate readouts or editors and nested groups from reflected data.
namespace Editor
{
    /**
     * @brief Reuse readouts by type and regenerate editable columns on target changes.
     * @ingroup app_properties
     * refresh(view) displays borrowed data. edit(target) starts a new session and refresh()
     * follows that target. The old column becomes inactive immediately and retires at EndFrame.
     */
    class PropertyPanel : public UI::Container
    {
    public:
        /// Editing requires an explicit target. Read-only panels never generate input controls.
        enum class Mode { ReadOnly, Editable };

        /// Shared layout and application-specific text for the root and empty states.
        struct Options
        {
            UI::WidgetOptions widget = {}; ///< Shared widget policies.
            UI::LayoutOptions layout = {}; ///< Bounds of the persistent panel.
            Mode mode = Mode::ReadOnly; ///< Fixed for this panel.
            bool showType = true; ///< Omit the type row when a separate chooser identifies the type.
            std::string heading = {}; ///< Optional heading above the type row.
            std::string emptyText = {}; ///< Optional message when no root is supplied.
        };

        /**
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Panel geometry and headings, copied for subsequent rebuilds.
         */
        PropertyPanel(const UI::WidgetContext& context, const Options& options)
            : Container(context, {.widget = options.widget, .layout = options.layout}),
              mode(options.mode), showType(options.showType), rootHeading(options.heading), emptyText(options.emptyText) {}

        /**
         * @brief Refresh readouts synchronously, building widgets only when the type changes.
         * @param root Current reflected data or an empty view to clear the column.
         * @return False on column retirement, read or text update failure.
         * @note Widget construction exceptions propagate to the caller.
         */
        bool refresh(const Reflection::Value& root)
        {
            if (mode != Mode::ReadOnly)
                return false;
            return updateFields(root);
        }

        /**
         * @brief Retire the previous editors even when the new target has the same type.
         * @param next Original object or draft for every editor on the new column.
         * @return Whether the editable column or empty state could be displayed.
         */
        bool edit(PropertyTarget next)
        {
            if (mode != Mode::Editable)
                return false;
            target = next;
            return target.withRoot([this](const Reflection::Value& root) { return updateFields(root, true); });
        }

        /// @return Whether the current editable target or expired-target message is up to date.
        bool refresh()
        {
            return mode == Mode::Editable &&
                   target.withRoot([this](const Reflection::Value& root) { return updateFields(root); });
        }

    private:
        /**
         * @param root Fresh data for this traversal only.
         * @param replace Rebuild even if the previous column described the same type.
         * @return Whether construction and every field update succeeded.
         */
        bool updateFields(const Reflection::Value& root, bool replace = false)
        {
            if ((replace || !column || root.type() != displayedType) && !rebuild(root))
                return false;
            for (auto& field : fields)
                if (!field.refresh(field.binding.read(root)))
                    return false;
            return true;
        }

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
            Reflection::PropertyBinding binding; ///< Complete path, independent of any inspected instance.
            std::vector<Field> children = {}; ///< Nested fields share one read of their owner per refresh.
            PropertyEditor* editor = nullptr; ///< Row-owned only for editable, supported leaves.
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
                if (editor)
                    return editor->refresh(value);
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

                auto text = PropertyFormatting::format(binding.property(), value);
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
         * @param root Current root view or an empty view for the empty-selection message.
         * @return False if retiring the old column or updating the type label failed.
         */
        bool rebuild(const Reflection::Value& root)
        {
            const auto* type = root.type();
            if (column && !column->destroy())
                return false;
            fields.clear();
            displayedType = nullptr;
            column = &createChild<UI::Container>({
                .widget = {
                    .name = "Properties",
                    .hitTestMode = mode == Mode::Editable ? UI::HitTestMode::ChildrenOnly : UI::HitTestMode::Disabled,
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
            if (showType && !readout(row("Type", 0)).setText(type->name().data()))
                return false;
            std::vector<const Reflection::Type*> path;
            populate(*type, fields, path, nullptr, root);
            displayedType = type;
            return true;
        }

        /**
         * @brief Group inherited scalar fields by declaring class and expand nested descriptions.
         * @param type Description whose property list already includes all inherited fields.
         * @param output Bindings for this level of the property tree.
         * @param owner Current containing view, used to check writable access on editable panels.
         * @param parent Path to the containing group, or nullptr at the root.
         * @param path Enclosing descriptions. Stop at a repeated type to avoid recursive getters.
         */
        void populate(const Reflection::Type& type, std::vector<Field>& output,
                      std::vector<const Reflection::Type*>& path, const Reflection::PropertyBinding* parent,
                      const Reflection::Value& owner)
        {
            const auto depth = static_cast<unsigned>(path.size());
            path.push_back(&type);
            const Reflection::Type* section = nullptr;
            const auto& properties = type.properties();
            for (std::size_t index = 0; index < properties.size(); ++index)
            {
                const auto& property = properties[index];
                auto& field = output.emplace_back(Field{.binding = Reflection::PropertyBinding(property, parent), .displayed = {}});
                const auto caption = PropertyFormatting::caption(property);
                if (PropertyFormatting::grouped(property.type()) &&
                    std::find(path.begin(), path.end(), &property.type()) == path.end())
                {
                    heading(caption, depth);
                    populate(property.type(), field.children, path, &field.binding,
                             mode == Mode::Editable ? property.read(owner) : Reflection::Value{});
                    section = nullptr;
                    continue;
                }

                // Each base contributes a prefix. Find the class that introduced this row.
                const auto* declaring = &type;
                while (declaring->base() && index < declaring->base()->properties().size())
                    declaring = declaring->base();
                if (!depth && declaring->base() && section != declaring)
                    heading(PropertyFormatting::caption(declaring->name()), 0);
                section = declaring;

                auto& area = row(caption, depth);
                if (mode == Mode::Editable)
                {
                    field.editor = PropertyEditors::create(area, field.binding, target, owner);
                    if (field.editor)
                        continue;
                }
                const bool colour = property.type().native() == typeid(SDL_Color);
                field.label = &readout(area, colour ? &field.swatch : nullptr);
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
                .text = {.value = text, .style = Styles::section()}
            });
        }

        /**
         * @brief Allocate the same control area for labels and generated editors.
         * @param caption Human-readable label copied during construction.
         * @param depth First-level rows align with the root. Further nesting indents the caption.
         * @return Row-owned content panel.
         */
        UI::Panel& row(const std::string& caption, unsigned depth)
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
            return property.content();
        }

        /**
         * @param area Control panel provided by the row.
         * @param swatch Optional destination for the borrowed colour sample.
         * @return Borrowed passive value label owned by the row.
         */
        UI::Label& readout(UI::Panel& area, UI::Panel** swatch = nullptr)
        {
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

        Mode mode; ///< Controls input generation and hit testing.
        bool showType; ///< Display the reflected name above the fields.
        PropertyTarget target; ///< Original target for this editable column.
        std::string rootHeading; ///< Application-supplied root caption.
        std::string emptyText; ///< Message used when the target is unavailable.
        UI::Container* column = nullptr; ///< Panel-owned branch replaced on type changes.
        const Reflection::Type* displayedType = nullptr; ///< Cached type only, never an object address.
        std::vector<Field> fields; ///< Bindings and display caches for this column.
    };
}
