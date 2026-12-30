/**
 * @file
 * @brief Access nested properties through a cached path of reflected descriptors.
 * @ingroup reflection
 */
#pragma once

#include "Reflection.hpp"
#include <cstddef>
#include <vector>

// Bind paths independently of the storage or lifetime of the supplied root.
namespace Reflection
{
    /**
     * @brief An ordered path of cached descriptors, reusable across instances of the same type.
     * @ingroup reflection
     * The caller supplies a freshly resolved root for each read. Never cache a borrowed result
     * across target changes. Descriptors are process-local and cannot be saved as addresses.
     * @code
     * auto root = Reflection::view(sprite);
     * Reflection::PropertyBinding transform(*root.type()->find("transform"));
     * Reflection::PropertyBinding rotation(*transform.property().type().find("rotation"), &transform);
     * rotation.set(root, 45.0);
     * @endcode
     */
    class PropertyBinding
    {
    public:
        /**
         * @brief Extend the enclosing group's path by one descriptor during row generation.
         * @param property Field on the root or on the parent group's value.
         * @param parent Enclosing binding, or nullptr for a top-level property. Copied immediately.
         */
        explicit PropertyBinding(const Property& property, const PropertyBinding* parent = nullptr)
        {
            if (parent)
                path = parent->path;
            path.push_back(&property);
        }

        /// @return Final descriptor for formatting or reading directly from an already resolved parent.
        const Property& property() const { return *path.back(); }

        /**
         * @brief Read one field independently, following its groups from the supplied root.
         * @param root Fresh view of the intended target. Its access permissions propagate to children.
         * @return Member view or getter snapshot, empty if any step fails.
         */
        Value read(Value root) const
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
        bool set(Value root, const T& value) const
        {
            for (std::size_t i = 0; root && i + 1 < path.size(); ++i)
                root = path[i]->read(root);
            return root && property().set(root, value);
        }

    private:
        std::vector<const Property*> path; ///< Program-lifetime descriptors in root-to-leaf order.
    };
}
