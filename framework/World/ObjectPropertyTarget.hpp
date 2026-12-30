/**
 * @file
 * @brief Non-owning access to reflected world objects and object definitions.
 * @ingroup world
 */
#pragma once

#include "ObjectDefinition.hpp"
#include <memory>
#include <type_traits>
#include <variant>

// Resolve lifetimes here so reflection itself stays independent of world objects.
namespace Framework
{
    /**
     * @brief Resolve a live object or object definition for one synchronous operation.
     * @ingroup world
     * @tparam W World type accepted by the object definition. Live handles work across world types.
     * The owner controls lifetime. Retirement invalidates object handles immediately.
     * A definition is kept alive during the callback even if its owner releases it.
     * @code
     * auto target = Framework::ObjectPropertyTarget<Framework::World2D>::object(&sprite);
     * target.withRoot([](Reflection::Value root) { return root.set("zIndex", 10); });
     * @endcode
     */
    template<class W>
    class ObjectPropertyTarget
    {
        using Definition = ObjectDefinition<W>; ///< Configuration for the chosen world type.
        using Handle = ObjectHandle<>; ///< Empty handles resolve to an empty view.

    public:
        /// Default to an empty target.
        ObjectPropertyTarget() = default;

        /**
         * @param selected Live object to access, or nullptr for an empty target.
         * @return A handle tied to the original object and its world.
         */
        static ObjectPropertyTarget object(Object* selected)
        {
            ObjectPropertyTarget target;
            if (selected)
                target.source = selected->handle();
            return target;
        }

        /**
         * @param owner Shared owner of the configuration.
         * @return Weak target specific to this instance, independent of subsequent replacements.
         */
        static ObjectPropertyTarget definition(const std::shared_ptr<Definition>& owner)
        {
            ObjectPropertyTarget target;
            target.source = std::weak_ptr<Definition>(owner);
            return target;
        }

        /**
         * @brief Borrow the root for one synchronous operation, holding any definition alive until it returns.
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
            auto current = std::get<std::weak_ptr<Definition>>(source).lock();
            return operation(current ? current->properties() : Reflection::Value{});
        }

    private:
        std::variant<Handle, std::weak_ptr<Definition>> source; ///< Copies never extend the target lifetime.
    };
}
