/**
 * @file
 * @brief Read-only JSON documents, checked conversions and traversal.
 * @ingroup json
 */
#pragma once

#include "Error.hpp"
#include <yyjson.h>
#include <concepts>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>

/// @ingroup json
/// Parsed values and their iteration ranges share the original document's lifetime.
namespace Json
{
    template<bool Members> class Range;

    /**
     * @brief A read-only node that keeps its entire parsed document alive.
     * @ingroup json
     * Extract a string or number to retain just that data. Reading never inserts
     * members. Access and conversion errors include the path from the root.
     */
    class Value
    {
        friend class Document;
        template<bool> friend class Range;

    public:
        /// @return Diagnostic location, with zero-based array indices.
        std::string path() const { return location; }
        /// @return Whether this value is explicitly null.
        bool isNull() const { return yyjson_is_null(node.get()); }
        /// @return Whether this value is a boolean.
        bool isBool() const { return yyjson_is_bool(node.get()); }
        /// @return Whether this value is a string.
        bool isString() const { return yyjson_is_str(node.get()); }
        /// @return Whether this value is an integer or real number.
        bool isNumber() const { return yyjson_is_num(node.get()); }
        /// @return Whether the parser stored an exact integer.
        bool isInteger() const { return yyjson_is_int(node.get()); }
        /// @return Whether this value is an object.
        bool isObject() const { return yyjson_is_obj(node.get()); }
        /// @return Whether this value is an array.
        bool isArray() const { return yyjson_is_arr(node.get()); }

        /// @return Number of elements or members. Throws for scalars.
        std::size_t size() const
        {
            require(isObject() || isArray(), "object or array");
            return yyjson_get_len(node.get());
        }

        /// @return Independent UTF-8 string, preserving embedded nulls. Throws for non-strings.
        std::string asString() const
        {
            require(isString(), "string");
            return {yyjson_get_str(node.get()), yyjson_get_len(node.get())};
        }

        /**
         * @brief Read a scalar without coercing strings or booleans to numbers.
         * @tparam T bool, std::string, an integer up to 64 bits, float or double.
         * @return Independent value. Real-to-integer conversion is rejected even for 1.0.
         * Floating-point targets accept integers and may round to their own precision.
         * @throws Error For incompatible types or values outside the target range.
         */
        template<class T>
        T as() const
        {
            if constexpr (std::same_as<T, std::string>)
                return asString();
            else if constexpr (std::same_as<T, bool>)
            {
                require(isBool(), "boolean");
                return yyjson_get_bool(node.get());
            }
            else if constexpr (std::integral<T>)
            {
                static_assert(sizeof(T) <= 8);
                require(isInteger(), "integer");
                if (yyjson_is_uint(node.get()))
                {
                    auto value = yyjson_get_uint(node.get());
                    if (value <= static_cast<std::uint64_t>(std::numeric_limits<T>::max()))
                        return static_cast<T>(value);
                }
                else
                {
                    auto value = yyjson_get_sint(node.get());
                    if constexpr (std::is_signed_v<T>)
                        if (value >= std::numeric_limits<T>::lowest() && value <= std::numeric_limits<T>::max())
                            return static_cast<T>(value);
                }
            }
            else
            {
                static_assert(std::same_as<T, float> || std::same_as<T, double>);
                require(isNumber(), "number");
                const double value = yyjson_get_num(node.get());
                if (value >= std::numeric_limits<T>::lowest() && value <= std::numeric_limits<T>::max())
                    return static_cast<T>(value);
            }
            throw Error(ErrorKind::Range, "Number outside target range", location);
        }

        /**
         * @param key Exact UTF-8 member name.
         * @return First matching member or no value if absent. JSON null remains present.
         * @throws Error If this is not an object.
         */
        std::optional<Value> find(std::string_view key) const
        {
            require(isObject(), "object");
            auto* child = yyjson_obj_getn(node.get(), key.empty() ? "" : key.data(), key.size());
            if (!child)
                return std::nullopt;
            return Value(node, child, memberPath(location, key));
        }

        /// @param key Required member name.
        /// @return First matching member. Throws if absent or the parent is not an object.
        Value at(std::string_view key) const
        {
            if (auto child = find(key))
                return std::move(*child);
            throw Error(ErrorKind::Missing, "Missing member", memberPath(location, key));
        }

        /// @param index Zero-based array position. Prefer elements() for sequential reads.
        /// @return Selected element. Throws for a missing element or a non-array parent.
        Value at(std::size_t index) const
        {
            require(isArray(), "array");
            return element(yyjson_arr_get(node.get(), index), index);
        }

        /// @return Lazy array range retaining this document. Throws for non-arrays.
        Range<false> elements() const;
        /// @return All name/value pairs in input order, including duplicate keys. Throws for non-objects.
        Range<true> members() const;

    private:
        /// Alias a node inside a shared allocation.
        /// @param owner Document or another value sharing its lifetime.
        /// @param value Node owned by the same document.
        /// @param path Location of the node within the document.
        template<class Owner>
        Value(const std::shared_ptr<Owner>& owner, yyjson_val* value, std::string path)
            : node(owner, value), location(std::move(path)) {}

        /// @param matches Whether the current kind supports the requested operation.
        /// @param expected Name of the required kind for diagnostics.
        void require(bool matches, const char* expected) const
        {
            if (!matches)
                throw Error(ErrorKind::Type, std::string("Expected ") + expected + ", received " +
                            yyjson_get_type_desc(node.get()), location);
        }

        /// @param value Selected child or null for a missing index.
        /// @param index Zero-based position.
        /// @return Child with its indexed path, or throw for out-of-bounds access.
        Value element(yyjson_val* value, std::size_t index) const
        {
            auto path = location + "[" + std::to_string(index) + "]";
            if (!value)
                throw Error(ErrorKind::Missing, "Missing array element", path);
            return Value(node, value, std::move(path));
        }

        std::shared_ptr<yyjson_val> node; ///< Points at a child but releases the owning document.
        std::string location; ///< Path retained even when all parent views are gone.
    };

    /**
     * @brief Sequential traversal without allocating a collection of child views.
     * @ingroup json
     * @tparam Members True for object pairs with owning string keys, false for array elements.
     */
    template<bool Members>
    class Range
    {
        friend class Value;
        using Cursor = std::conditional_t<Members, yyjson_obj_iter, yyjson_arr_iter>;

        /// @param parent Checked object or array to retain during iteration.
        explicit Range(const Value& parent) : parent(parent) {}

        Value parent; ///< Keeps a temporary document alive across a range-for loop.

    public:
        /// Forward cursor for range-for. Each dereference returns an independent view.
        class Iterator
        {
        public:
            /// @param source Container to visit in document order.
            explicit Iterator(const Value& source) : parent(source)
            {
                if constexpr (Members)
                    cursor = yyjson_obj_iter_with(parent.node.get());
                else
                    cursor = yyjson_arr_iter_with(parent.node.get());
            }

            /// @return Current array element or owning key and member value.
            auto operator*() const
            {
                auto copy = cursor;
                if constexpr (Members)
                {
                    auto* key = yyjson_obj_iter_next(&copy);
                    std::string name(yyjson_get_str(key), yyjson_get_len(key));
                    Value child(parent.node, yyjson_obj_iter_get_val(key), memberPath(parent.location, name));
                    return std::pair{std::move(name), std::move(child)};
                }
                else
                    return parent.element(yyjson_arr_iter_next(&copy), cursor.idx);
            }

            /// @return This cursor advanced by one complete subtree.
            Iterator& operator++()
            {
                if constexpr (Members)
                    yyjson_obj_iter_next(&cursor);
                else
                    yyjson_arr_iter_next(&cursor);
                return *this;
            }

            /// @return Whether all entries have been visited.
            bool operator==(std::default_sentinel_t) const { return cursor.idx == cursor.max; }

        private:
            Value parent; ///< Retains storage even if the range goes out of scope.
            Cursor cursor; ///< Next entry in yyjson's sequential traversal.
        };

        /// @return Cursor at the first entry.
        Iterator begin() const { return Iterator(parent); }
        /// @return End marker shared by empty and nonempty ranges.
        std::default_sentinel_t end() const { return {}; }
    };

    inline Range<false> Value::elements() const
    {
        require(isArray(), "array");
        return Range<false>(*this);
    }

    inline Range<true> Value::members() const
    {
        require(isObject(), "object");
        return Range<true>(*this);
    }

    /**
     * @brief Parse a complete JSON document without retaining the input buffer.
     * @ingroup json
     * @code
     * auto doc = Json::Document::parse(contents);
     * for (auto [key, value] : doc.root().members())
     *     if (value.isString()) useName(key, value.asString());
     * @endcode
     */
    class Document
    {
    public:
        /**
         * @param text UTF-8 JSON containing exactly one root value.
         * @return Immutable document. Copies share storage with all derived values.
         * @throws Error On invalid syntax, including trailing content.
         */
        static Document parse(std::string_view text)
        {
            yyjson_read_err error{};
            // No in-situ flag. yyjson reads but never modifies or borrows the input.
            std::shared_ptr<yyjson_doc> storage(
                yyjson_read_opts(const_cast<char*>(text.empty() ? "" : text.data()), text.size(),
                                 0, nullptr, &error), yyjson_doc_free);
            if (!storage)
            {
                if (error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION)
                    throw std::bad_alloc();
                std::size_t line = 1, column = 1;
                if (!text.empty())
                    yyjson_locate_pos(text.data(), text.size(), error.pos, &line, &column, nullptr);
                throw Error(ErrorKind::Syntax, error.msg, {}, line, column);
            }
            return Document(storage);
        }

        /// @return Owning view of the document root, including scalar and null roots.
        Value root() const { return Value(storage, yyjson_doc_get_root(storage.get()), "$"); }

    private:
        /// @param owner Successfully parsed document.
        explicit Document(std::shared_ptr<yyjson_doc> owner) : storage(std::move(owner)) {}
        std::shared_ptr<yyjson_doc> storage; ///< Last document, range or value frees the parse tree.
    };
}
