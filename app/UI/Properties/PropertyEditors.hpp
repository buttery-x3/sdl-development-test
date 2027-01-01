/**
 * @file
 * @brief Generate commit-on-submit controls for reflected object properties.
 * @ingroup app_properties
 */
#pragma once

#include "../../../framework/Reflection/PropertyBinding.hpp"
#include "../../../framework/World/ObjectPropertyTarget.hpp"
#include "../../../framework/World/World2D.hpp"
#include "../../Reflection/PropertyFormatting.hpp"
#include "../../../framework/UI/Container.hpp"
#include "../../../framework/UI/Label.hpp"
#include "../../../framework/UI/NumberInput.hpp"
#include "../../../framework/UI/TextInput.hpp"
#include <stdexcept>

// Generate commit-on-submit controls for reflected object properties.
namespace Editor
{
    /** @brief The editor resolves live objects and drafts for its 2D world.
     * @ingroup app_properties
     */
    using PropertyTarget = Framework::ObjectPropertyTarget<Framework::World2D>;

    /**
     * @brief A row-owned editor with its own path and original target for deferred callbacks.
     * @ingroup app_properties
     * Each editor owns its input subscriptions. Pending branches ignore signals immediately,
     * before the canvas disconnects the retiring subtree at EndFrame.
     */
    class PropertyEditor : public UI::Container
    {
    public:
        /// Settings copied into a generated editor. No borrowed model values survive construction.
        struct Options
        {
            UI::WidgetOptions widget = {}; ///< Widget policies and diagnostic name.
            UI::LayoutOptions layout = {}; ///< Space allocated by the row or point editor.
            Reflection::PropertyBinding binding; ///< Full path from the target to this value.
            PropertyTarget target; ///< Handle captured when the column was built.
            Reflection::Value initial; ///< Current value, borrowed only during construction.

            /**
             * @tparam T Concrete type expected by the editor.
             * @return Initial field value borrowed during construction.
             * @throws std::logic_error If the editor and reflected value are incompatible.
             */
            template<class T>
            const T& initialValue() const
            {
                if (const auto* value = initial.get<T>())
                    return *value;
                throw std::logic_error("Incompatible editor for " + std::string(binding.property().name()));
            }
        };

        /**
         * @param value Fresh read from the panel, or from the target after submission.
         * @param force Replace a focused draft after submission, rejection or cancellation.
         * @return Whether the display is current or deliberately preserving user input.
         */
        virtual bool refresh(const Reflection::Value& value, bool force = false) = 0;

    protected:
        /**
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Layout, path and target for the entire lifetime of the control.
         */
        PropertyEditor(const UI::WidgetContext& context, const Options& options)
            : Container(context, {.widget = options.widget, .layout = options.layout,
                                .direction = UI::Direction::Horizontal, .spacing = 4,
                                .childAlignment = UI::CrossAlignment::Middle}),
              binding(options.binding), target(options.target) {}

        /**
         * @tparam T Exact value type emitted by the input.
         * @param value Accepted input. Reread the model even if the setter rejected or adjusted it.
         */
        template<class T>
        void commit(const T& value)
        {
            if (isPendingDestruction())
                return;
            target.withRoot([&](const Reflection::Value& root) {
                if (root && !binding.set(root, value))
                    SDL_Log("Rejected edit to %s", binding.property().name().data());
            });
            restore();
        }

        /// Restore the model's latest value, which may have changed while the input had focus.
        void restore()
        {
            if (isPendingDestruction())
                return;
            target.withRoot([this](const Reflection::Value& root) {
                auto value = binding.read(root);
                if (value && !refresh(value, true))
                    SDL_Log("Failed to refresh %s", binding.property().name().data());
            });
        }

        Reflection::PropertyBinding binding; ///< Independent of the panel's replaceable field list.
        PropertyTarget target; ///< Never redirected to a subsequent selection.
    };

    /**
     * @brief Edit an owned UTF-8 string through a single-line text field.
     * @ingroup app_properties
     */
    class TextPropertyEditor : public PropertyEditor
    {
    public:
        /**
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Settings for a writable string member.
         */
        TextPropertyEditor(const UI::WidgetContext& context, const Options& options)
            : PropertyEditor(context, options),
              input(createChild<UI::TextInput>({
                  .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}},
                  .text = {.value = options.initialValue<std::string>()}
              }))
        {
            input.submitted.subscribe(*this, [this](auto& field) { commit(field.text()); });
            input.cancelled.subscribe(*this, [this](auto&) { restore(); });
        }

        /**
         * @param value Current string in the model.
         * @param force Accept the model even during focus after an explicit edit action.
         * @return Whether the string is readable and any display update succeeded.
         */
        bool refresh(const Reflection::Value& value, bool force = false) override
        {
            if (!force && (input.hasFocus() || input.hasChanges()))
                return true;
            const auto* text = value.get<std::string>();
            return text && (input.text() == *text || input.setText(*text));
        }

    private:
        UI::TextInput& input; ///< Protected child with a local draft.
    };

    /**
     * @brief Preserve the property's exact numeric type, limits, precision and units.
     * @ingroup app_properties
     * @tparam T Registered numeric type supported by NumberInput.
     */
    template<class T>
    class NumberPropertyEditor : public PropertyEditor
    {
    public:
        /**
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Settings for a writable numeric property of type T.
         */
        NumberPropertyEditor(const UI::WidgetContext& context, const Options& options)
            : PropertyEditor(context, options),
              input(createChild<UI::NumberInput<T>>({
                  .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}},
                  .value = options.initialValue<T>(),
                  .numeric = binding.property().metadata().numeric,
                  .suffix = PropertyFormatting::suffix(binding.property().metadata().unit)
              }))
        {
            input.submitted.subscribe(*this, [this](auto& field) { this->commit(field.value()); });
            input.cancelled.subscribe(*this, [this](auto&) { restore(); });
        }

        /**
         * @param value Exact current numeric value before display rounding.
         * @param force Update even during focus after an explicit edit action.
         * @return Whether the value is readable and the input accepted any update.
         */
        bool refresh(const Reflection::Value& value, bool force = false) override
        {
            if (!force && (input.hasFocus() || input.hasChanges()))
                return true;
            const auto* number = value.get<T>();
            return number && (input.value() == *number || input.setValue(*number));
        }

    private:
        UI::NumberInput<T>& input; ///< Protected child retaining the unrounded baseline.
    };

    /**
     * @brief Pair independent X and Y controls so submitting one never overwrites the other.
     * @ingroup app_properties
     */
    class PointPropertyEditor : public PropertyEditor
    {
    public:
        /**
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Writable point member with reflected float coordinates.
         */
        PointPropertyEditor(const UI::WidgetContext& context, const Options& options)
            : PropertyEditor(context, options), x(axis("X", "x", options.initial)), y(axis("Y", "y", options.initial)) {}

        /**
         * @param value Fresh point shared by both component reads.
         * @param force Replace both drafts even when focused.
         * @return Whether both component readouts succeeded.
         */
        bool refresh(const Reflection::Value& value, bool force = false) override
        {
            return x.refresh(value.read("x"), force) && y.refresh(value.read("y"), force);
        }

    private:
        /**
         * @param caption Visible axis label.
         * @param key Reflected coordinate within the point.
         * @param point Initial point member borrowed during construction.
         * @return Owned child with the coordinate appended to the point's binding.
         */
        NumberPropertyEditor<float>& axis(const char* caption, const char* key, const Reflection::Value& point)
        {
            createChild<UI::Label>({
                .layout = {.size = {.width = UI::Dimension::dynamic(), .height = UI::Dimension::dynamic()}},
                .text = {.value = caption}
            });
            const auto* coordinate = point ? point.type()->find(key) : nullptr;
            if (!coordinate || !coordinate->writable())
                throw std::logic_error("Missing writable point coordinate " + std::string(key));
            return createChild<NumberPropertyEditor<float>>({
                .widget = {.name = caption},
                .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}},
                .binding = Reflection::PropertyBinding(*coordinate, &binding), .target = target, .initial = coordinate->read(point)
            });
        }

        NumberPropertyEditor<float>& x; ///< Left coordinate control.
        NumberPropertyEditor<float>& y; ///< Right coordinate control.
    };

    /** @brief Map writable leaf descriptions to application controls.
     *  @ingroup app_properties
     */
    namespace PropertyEditors
    {
        /** @addtogroup app_properties
         * @{
         */
        /**
         * @brief Choose an editor using the declared type and access through the entire path.
         * @param area Control area owned by the generated row.
         * @param binding Descriptor path to the leaf.
         * @param target Session active when this row was generated.
         * @param owner Current containing structure. A getter snapshot cannot accept nested writes.
         * @return Borrowed child or nullptr for a passive readout.
         */
        inline PropertyEditor* create(UI::Widget& area, const Reflection::PropertyBinding& binding,
                                      const PropertyTarget& target, const Reflection::Value& owner)
        {
            const auto& property = binding.property();
            if (!owner.writable() || !property.writable())
                return nullptr;
            const auto initial = property.read(owner);
            if (!initial)
                return nullptr;
            const PropertyEditor::Options options{
                .widget = {.name = std::string(property.name())},
                .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::fixed(30)}},
                .binding = binding, .target = target, .initial = initial
            };
            const auto& type = property.type().native();
            if (type == typeid(std::string))
                return &area.createChild<TextPropertyEditor>(options);
            if (type == typeid(int))
                return &area.createChild<NumberPropertyEditor<int>>(options);
            if (type == typeid(float))
                return &area.createChild<NumberPropertyEditor<float>>(options);
            if (type == typeid(double))
                return &area.createChild<NumberPropertyEditor<double>>(options);
            if (type == typeid(SDL_FPoint) && initial.writable())
                return &area.createChild<PointPropertyEditor>(options);
            return nullptr;
        }
        /** @} */
    }
}
