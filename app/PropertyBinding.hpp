/**
 * @file
 * @brief Resolve nested reflected fields without retaining the inspected object.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/World/ObjectCatalogue.hpp"
#include "../framework/World/World2D.hpp"
#include <memory>
#include <type_traits>
#include <variant>
#include <vector>

/**
 * @brief A non-owning editing target fixed when the column is generated.
 * @ingroup sandbox
 * Live objects resolve through their original world handle. Drafts remain accessible
 * only while the Create window or an in-progress operation owns them.
 */
class PropertyTarget
{
    using Draft = Framework::ObjectDraft<Framework::World2D>; ///< Configuration for this application's world.
    using Handle = Framework::ObjectHandle<>; ///< Empty handles represent an empty panel.

public:
    /// Default to an empty column.
    PropertyTarget() = default;

    /**
     * @param selected Object to edit, or nullptr to clear the panel.
     * @return A target that never follows subsequent selection changes.
     */
    static PropertyTarget object(Framework::Object* selected)
    {
        PropertyTarget target;
        if (selected)
            target.source = selected->handle();
        return target;
    }

    /**
     * @param owner Current configuration retained by the Create window.
     * @return Weak target specific to this draft, even after Reset.
     */
    static PropertyTarget draft(const std::shared_ptr<Draft>& owner)
    {
        PropertyTarget target;
        target.source = std::weak_ptr<Draft>(owner);
        return target;
    }

    /**
     * @brief Borrow the root for one synchronous operation, holding any draft alive until it returns.
     * @tparam F Callback receiving a Reflection::Value and returning void or a success flag.
     * @param operation Called once, with an empty view if the target expired.
     * @return The callback result.
     * @warning Never retain views or member pointers beyond the callback.
     */
    template<class F>
    auto withRoot(F operation) const
    {
        using Result = std::invoke_result_t<F&, Reflection::Value>;
        static_assert(std::is_void_v<Result> || std::is_same_v<Result, bool>);
        if (const auto* handle = std::get_if<Handle>(&source))
        {
            auto* live = handle->get();
            return operation(live ? Reflection::view(*live) : Reflection::Value{});
        }
        auto current = std::get<std::weak_ptr<Draft>>(source).lock();
        return operation(current ? current->properties() : Reflection::Value{});
    }

private:
    std::variant<Handle, std::weak_ptr<Draft>> source; ///< No persistent ownership in controls.
};

/**
 * @brief An ordered path of cached descriptors, reusable across instances of the same type.
 * @ingroup sandbox
 * The caller supplies a freshly resolved root for each read. Never cache a borrowed result
 * across target changes. An edit callback must resolve its original editing target,
 * even if another object of the same type has since been selected.
 */
class PropertyBinding
{
public:
    /**
     * @brief Extend the enclosing group's path by one descriptor during row generation.
     * @param property Field on the root or on the parent group's value.
     * @param parent Enclosing binding, or nullptr for a top-level property. Copied immediately.
     */
    explicit PropertyBinding(const Reflection::Property& property, const PropertyBinding* parent = nullptr)
    {
        if (parent)
            path = parent->path;
        path.push_back(&property);
    }

    /// @return Final descriptor for formatting or reading directly from an already resolved parent.
    const Reflection::Property& property() const { return *path.back(); }

    /**
     * @brief Read one field independently, following its groups from the supplied root.
     * @param root Fresh view of the intended target. Its access permissions propagate to children.
     * @return Member view or getter snapshot, empty if any step fails.
     */
    Reflection::Value read(Reflection::Value root) const
    {
        for (const auto* step : path)
        {
            if (!root)
                return {};
            root = step->read(root);
        }
        return root;
    }

    /**
     * @brief Resolve the owner and invoke the leaf's registered write, including setter side effects.
     * @tparam T Exact registered leaf type.
     * @param root Fresh view from the editor's original target.
     * @param value Proposed replacement.
     * @return False for expired, incompatible or read-only paths and rejected values.
     */
    template<class T>
    bool set(Reflection::Value root, const T& value) const
    {
        for (std::size_t i = 0; root && i + 1 < path.size(); ++i)
            root = path[i]->read(root);
        return root && property().set(root, value);
    }

private:
    std::vector<const Reflection::Property*> path; ///< Program-lifetime descriptors in root-to-leaf order.
};
