/**
 * @file
 * @brief Build a JSON tree with owned keys and values, then write it to UTF-8.
 * @ingroup json
 */
#pragma once

#include "Error.hpp"
#include <yyjson.h>
#include <cmath>
#include <concepts>
#include <cstdlib>
#include <memory>
#include <type_traits>

/// @ingroup json
/// Construction is independent of parsing. All mutable views share one document.
namespace Json
{
    /// @ingroup json
    /// Formatting for Builder::write().
    struct WriteOptions
    {
        bool pretty = false; ///< Use four-space indentation instead of compact output.
    };

    /**
     * @brief Shared access to a container in a document under construction.
     * @ingroup json
     * Child views keep storage alive. Added containers cannot be replaced, so
     * another view never silently becomes detached. Keys and strings are copied.
     */
    class MutableValue
    {
        friend class Builder;

    public:
        // Keep the arena and its borrowed pointer together even when passed as an rvalue.
        /// @param other Container to share without transferring ownership away from it.
        MutableValue(const MutableValue& other) = default;
        /// @param other Container to share.
        /// @return This view referring to the same container as other.
        MutableValue& operator=(const MutableValue& other) = default;

        /// @return Diagnostic path from the root, including array indices.
        std::string path() const { return location; }

        /**
         * @brief Add or replace a scalar member. Replacing a container is an error.
         * @tparam T String, boolean, integer up to 64 bits, float, double or nullptr.
         * @param key UTF-8 name copied into the document.
         * @param value Scalar to store. Use nullptr for JSON null.
         */
        template<class T>
        void set(std::string_view key, const T& value)
        {
            auto path = memberPath(location, key);
            put(key, scalar(owner.get(), value, path), path);
        }

        /// @param key New member name.
        /// @return A new nested object. Throws if the name already exists.
        MutableValue addObject(std::string_view key) { return add(key, yyjson_mut_obj(owner.get())); }
        /// @param key New member name.
        /// @return A new nested array. Throws if the name already exists.
        MutableValue addArray(std::string_view key) { return add(key, yyjson_mut_arr(owner.get())); }

        /// @tparam T Any scalar accepted by set().
        /// @param value Append this scalar to the array, copying strings immediately.
        template<class T>
        void append(const T& value)
        {
            auto path = nextPath();
            auto* child = scalar(owner.get(), value, path);
            if (!child || !yyjson_mut_arr_append(node, child))
                throw std::bad_alloc();
        }

        /// @return A new object at the end of this array.
        MutableValue appendObject() { return push(yyjson_mut_obj(owner.get())); }
        /// @return A new array at the end of this array.
        MutableValue appendArray() { return push(yyjson_mut_arr(owner.get())); }

    private:
        /// @param owner Shared mutable arena.
        /// @param node Container inside that arena.
        /// @param path Diagnostic location of the container.
        MutableValue(std::shared_ptr<yyjson_mut_doc> owner, yyjson_mut_val* node, std::string path)
            : owner(std::move(owner)), node(node), location(std::move(path)) {}

        /// @param doc Destination arena.
        /// @param text Possibly empty UTF-8 string, including any embedded nulls.
        /// @return Document-owned string node or null on allocation failure.
        static yyjson_mut_val* copyString(yyjson_mut_doc* doc, std::string_view text)
        {
            return yyjson_mut_strncpy(doc, text.empty() ? "" : text.data(), text.size());
        }

        /// @tparam T Supported scalar type.
        /// @param doc Arena that will own the result.
        /// @param value C++ scalar to encode without implicit boolean conversion.
        /// @param path Destination location for diagnostics.
        /// @return Allocated node or null on allocation failure.
        template<class T>
        static yyjson_mut_val* scalar(yyjson_mut_doc* doc, const T& value, const std::string& path)
        {
            if constexpr (std::same_as<T, std::nullptr_t>)
                return yyjson_mut_null(doc);
            else if constexpr (std::same_as<T, bool>)
                return yyjson_mut_bool(doc, value);
            else if constexpr (std::integral<T>)
            {
                static_assert(sizeof(T) <= 8);
                if constexpr (std::is_signed_v<T>)
                    return yyjson_mut_sint(doc, value);
                else
                    return yyjson_mut_uint(doc, value);
            }
            else if constexpr (std::floating_point<T>)
            {
                static_assert(std::same_as<T, float> || std::same_as<T, double>);
                if (!std::isfinite(value))
                    throw Error(ErrorKind::Range, "JSON requires a finite number", path);
                return yyjson_mut_real(doc, value);
            }
            else
            {
                static_assert(std::convertible_to<const T&, std::string_view>);
                if constexpr (std::is_pointer_v<T>)
                    if (!value)
                        throw Error(ErrorKind::Write, "Null string pointer", path);
                return copyString(doc, value);
            }
        }

        /// @param key Member name to copy, even when supplied as a temporary.
        /// @param value New scalar or container in this arena.
        /// @param path Member location used to report collisions.
        void put(std::string_view key, yyjson_mut_val* value, const std::string& path)
        {
            if (!yyjson_mut_is_obj(node))
                throw Error(ErrorKind::Type, "Expected object", location);
            if (!value)
                throw std::bad_alloc();
            auto* previous = yyjson_mut_obj_getn(node, key.empty() ? "" : key.data(), key.size());
            if (previous && (yyjson_mut_is_ctn(previous) || yyjson_mut_is_ctn(value)))
                throw Error(ErrorKind::Write, "Cannot replace a container or add a duplicate member", path);

            // yyjson's named convenience functions can borrow the key even when copying the value.
            auto* name = copyString(owner.get(), key);
            if (!name || !(previous ? yyjson_mut_obj_put(node, name, value)
                                    : yyjson_mut_obj_add(node, name, value)))
                throw std::bad_alloc();
        }

        /// @param key New member name.
        /// @param child Empty object or array allocated in the same document.
        /// @return View of the inserted child.
        MutableValue add(std::string_view key, yyjson_mut_val* child)
        {
            auto path = memberPath(location, key);
            put(key, child, path);
            return MutableValue(owner, child, std::move(path));
        }

        /// @return Path of the next array entry. Throws for non-arrays.
        std::string nextPath() const
        {
            if (!yyjson_mut_is_arr(node))
                throw Error(ErrorKind::Type, "Expected array", location);
            return location + "[" + std::to_string(yyjson_mut_arr_size(node)) + "]";
        }

        /// @param child New entry allocated in the same document.
        /// @return Shared view of the appended container.
        MutableValue push(yyjson_mut_val* child)
        {
            auto path = nextPath();
            if (!child || !yyjson_mut_arr_append(node, child))
                throw std::bad_alloc();
            return MutableValue(owner, child, std::move(path));
        }

        std::shared_ptr<yyjson_mut_doc> owner; ///< Keeps all allocated nodes alive.
        yyjson_mut_val* node; ///< Borrowed from owner, stable during append and scalar replacement.
        std::string location; ///< Diagnostic path of this container.
    };

    /**
     * @brief Construct one document, then write as often as needed.
     * @ingroup json
     * Copies share the document. Writing produces an independent string.
     * @code
     * Json::Builder builder;
     * auto root = builder.createObject();
     * root.set("version", 1);
     * root.addArray("objects").appendObject().set("type", "Sprite");
     * auto text = builder.write({.pretty = true});
     * @endcode
     */
    class Builder
    {
    public:
        /// Start an empty document. Create exactly one root before writing.
        Builder() : owner(yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free)
        {
            if (!owner)
                throw std::bad_alloc();
        }

        /// @return New object root. Throws if a root already exists.
        MutableValue createObject() { return start(yyjson_mut_obj(owner.get())); }
        /// @return New array root. Throws if a root already exists.
        MutableValue createArray() { return start(yyjson_mut_arr(owner.get())); }

        /// @tparam T Any scalar accepted by MutableValue::set().
        /// @param value Single scalar root. Throws if a root already exists.
        template<class T>
        void setRoot(const T& value)
        {
            start(MutableValue::scalar(owner.get(), value, "$"));
        }

        /// @param options Output formatting, compact by default.
        /// @return Independent UTF-8 document.
        /// @throws Error If the root is missing or encoding fails, including invalid UTF-8.
        std::string write(WriteOptions options = {}) const
        {
            if (!yyjson_mut_doc_get_root(owner.get()))
                throw Error(ErrorKind::Write, "Missing root", "$");
            yyjson_write_err error{};
            std::size_t size = 0;
            std::unique_ptr<char, decltype(&std::free)> output(
                yyjson_mut_write_opts(owner.get(), options.pretty ? YYJSON_WRITE_PRETTY : 0,
                                      nullptr, &size, &error), std::free);
            if (!output)
            {
                if (error.code == YYJSON_WRITE_ERROR_MEMORY_ALLOCATION)
                    throw std::bad_alloc();
                throw Error(ErrorKind::Write, error.msg, "$");
            }
            return {output.get(), size};
        }

    private:
        /// @param root Node allocated from this builder's document.
        /// @return Root view. A second root would invalidate earlier views and is rejected.
        MutableValue start(yyjson_mut_val* root)
        {
            if (yyjson_mut_doc_get_root(owner.get()))
                throw Error(ErrorKind::Write, "Root already exists", "$");
            if (!root)
                throw std::bad_alloc();
            yyjson_mut_doc_set_root(owner.get(), root);
            return MutableValue(owner, root, "$");
        }

        std::shared_ptr<yyjson_mut_doc> owner; ///< Released with the final builder or child view.
    };
}
