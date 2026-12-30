/**
 * @file
 * @brief Resolve nested reflected fields without retaining the inspected object.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Reflection/Reflection.hpp"
#include <vector>

/**
 * @brief An ordered path of cached descriptors, reusable across instances of the same type.
 * @ingroup sandbox
 * The caller supplies a freshly resolved root for each read. Never cache a borrowed result
 * across target changes. A future edit callback must resolve its original editing target,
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

private:
    std::vector<const Reflection::Property*> path; ///< Program-lifetime descriptors in root-to-leaf order.
};
