/**
 * @file
 * @brief Describe a callable method and its checked argument types.
 * @ingroup reflection
 */
#pragma once

#include "Value.hpp"
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// An action validates a borrowed target and arguments before calling the registered method.
namespace Reflection
{
    /**
     * @brief A registered void member function. Descriptors retain no target or argument instances.
     * @ingroup reflection
     */
    class Action
    {
        template<class> friend class Builder;

    public:
        /// @return Case-sensitive name owned by the descriptor.
        std::string_view name() const { return key; }

        /// @return Exact number of required arguments, excluding the target.
        std::size_t argumentCount() const { return parameters.size(); }

        /**
         * @param index Zero-based position in the method signature.
         * @return Expected unqualified argument type.
         * @throws std::out_of_range If index is outside the signature.
         */
        const Type& argumentType(std::size_t index) const { return parameters.at(index)(); }

        /**
         * @brief Invoke a resolved action without looking up its name again.
         * @param owner Borrowed writable instance of the declaring type or a registered descendant.
         * @param arguments Ordered borrowed values, valid through this synchronous call.
         * @return False without calling the method for an incompatible target, count or type.
         * @note The method's own exceptions propagate. Success means the method ran, even for a no-op.
         */
        bool invoke(const Value& owner, std::span<const Value> arguments = {}) const
        {
            if (!call || !owner.writable() || arguments.size() != argumentCount())
                return false;
            for (std::size_t i = 0; i < arguments.size(); ++i)
                if (arguments[i].type() != &argumentType(i))
                    return false;
            return call(owner, arguments);
        }

    private:
        std::string key; ///< Owned action name.
        std::vector<const Type& (*)()> parameters; ///< Lazy lookup avoids recursion for self-referencing signatures.
        std::function<bool(const Value&, std::span<const Value>)> call; ///< Adjusts the target and unpacks checked values.
    };
}
