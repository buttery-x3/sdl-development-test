/**
 * @file
 * @brief Checked views of borrowed objects and owned snapshots.
 * @ingroup reflection
 */
#pragma once

#include "Forward.hpp"
#include "PropertyDefinition.hpp"
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

// Value exposes access through a type description. Operations that inspect Type are defined in Value.inl.
namespace Reflection
{
    /**
     * @ingroup reflection
     * @brief A live reference or a read-only snapshot returned by a getter.
     * @warning A borrowed view does not extend an object's lifetime. Keep ObjectHandle across
     * frames and reacquire the view after lookup. Nested views of snapshots share their storage.
     */
    class Value
    {
        friend class ActionMap;
        template<class> friend class Builder;
        template<class T> friend Value view(T&);

    public:
        /// Create an empty result for missing properties or incompatible owners.
        Value() = default;

        /// @return True when this result points to a value, including false or zero.
        explicit operator bool() const { return data.get() != nullptr; }

        /// @return Description of this value, or nullptr for a failed read.
        const Type* type() const { return data ? description : nullptr; }

        /// @return Whether this reference permits writes, subject to each property's access rules.
        bool writable() const { return data && mutableAccess; }

        /**
         * @tparam T Unqualified value type or registered base.
         * @return Borrowed pointer, or nullptr on mismatch. Keep the view alive for snapshot data.
         */
        template<class T> const T* get() const &
        {
            return static_cast<const T*>(address(typeOf<T>()));
        }

        /// @tparam T Keep the Value in a local variable before borrowing a T pointer.
        template<class T> const T* get() const && = delete;

        /**
         * @tparam T Unqualified value type or registered base.
         * @return Mutable borrowed pointer only for writable storage of a compatible type.
         */
        template<class T> T* edit() const &
        {
            return writable() ? const_cast<T*>(get<T>()) : nullptr;
        }

        /// @tparam T Keep the Value in a local variable before editing a T through a pointer.
        template<class T> T* edit() const && = delete;

        /**
         * @param key Registered property name.
         * @return Borrowed member, owned getter result, or an empty view on a miss.
         */
        Value read(std::string_view key) const;

        /**
         * @tparam T Exact property type. No parsing or numeric conversions occur.
         * @param key Registered property name.
         * @param input Replacement copied or passed to the setter during this call.
         * @return False for missing, read-only, incompatible or out-of-limits writes.
         */
        template<class T> bool set(std::string_view key, const T& input) const;

        /**
         * @brief Call a registered action synchronously on this writable view.
         * @tparam Args Exact argument types. No string parsing or implicit conversions occur.
         * @param key Case-sensitive action name, including inherited actions.
         * @param args Values borrowed until the call returns.
         * @return True if called. Empty or read-only views, unknown names and mismatched arguments return false.
         * @note Exceptions from the method propagate to the caller.
         * @code
         * auto target = Reflection::view(button);
         * target.invoke("setEnabled", false);
         * target.invoke("hide");
         * @endcode
         */
        template<class... Args> bool invoke(std::string_view key, const Args&... args) const;

        /**
         * @brief Copy the current value of a shared property, including getter results.
         * @tparam T Copyable property type. Pointers and views still borrow their underlying data.
         * @param definition Same definition used at registration.
         * @return A snapshot, or std::nullopt for an empty view or unmatched definition.
         */
        template<class T> std::optional<T> read(const PropertyDefinition<T>& definition) const;

        /**
         * @brief Write through the owner's registered member or setter.
         * @tparam T Exact value type deduced from both arguments.
         * @param definition Same definition used at registration.
         * @param input New value, checked against the property's hard limits.
         * @return False for missing, mismatched, read-only or rejected writes.
         */
        template<class T> bool set(const PropertyDefinition<T>& definition, const T& input) const;

    private:
        /**
         * @param type Concrete description matching the stored address.
         * @param storage Aliasing pointer, empty ownership for live objects.
         * @param allowWrites True only for mutable lvalues reached through writable parents.
         */
        Value(const Type& type, std::shared_ptr<const void> storage, bool allowWrites)
            : description(&type), data(std::move(storage)), mutableAccess(allowWrites) {}

        /**
         * @param target Requested owner or value type.
         * @return Pointer adjusted at each registered base boundary, or nullptr on mismatch.
         */
        const void* address(const Type& target) const;

        const Type* description = nullptr; ///< Static metadata for the stored address.
        std::shared_ptr<const void> data; ///< Empty owner for borrows, shared owner for getter results.
        bool mutableAccess = false; ///< Read-only ancestors and getter snapshots prohibit edits.
    };
}
