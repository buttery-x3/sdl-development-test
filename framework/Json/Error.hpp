/**
 * @file
 * @brief Diagnostics shared by JSON readers and writers.
 * @defgroup json JSON
 * @brief Parse, traverse and build independent UTF-8 documents in memory.
 */
#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

/**
 * @brief In-memory JSON documents independent of reflection, SDL and file access.
 * @ingroup json
 */
namespace Json
{
    /// @ingroup json
    /// Which operation failed. Allocation failures use std::bad_alloc instead.
    enum class ErrorKind
    {
        Syntax,  ///< Invalid JSON input.
        Missing, ///< Required member or array element absent.
        Type,    ///< Incompatible value or container kind.
        Range,   ///< Number outside the supported representation.
        Write    ///< Invalid builder operation or encoding failure.
    };

    /**
     * @brief JSON failure with a printable message and structured location.
     * @ingroup json
     */
    class Error : public std::runtime_error
    {
    public:
        /// @param kind Failure category.
        /// @param message Explanation without the location.
        /// @param path Diagnostic path rooted at $, or empty for syntax errors.
        /// @param line One-based input line when available.
        /// @param column One-based character position within the line.
        Error(ErrorKind kind, std::string message, std::string path = {},
              std::size_t line = 0, std::size_t column = 0)
            : std::runtime_error((line ? "Line " + std::to_string(line) + ", column " +
                                  std::to_string(column) : path.empty() ? "JSON" : path) + ": " + message),
              kind(kind), path(std::move(path)), line(line), column(column) {}

        ErrorKind kind;     ///< Category for programmatic handling.
        std::string path;   ///< Member or element being accessed, empty for syntax errors.
        std::size_t line;   ///< One-based line or zero when unavailable.
        std::size_t column; ///< One-based Unicode column or zero when unavailable.
    };

    /** @addtogroup json
     * @{
     */
    /**
     * @brief Extend a diagnostic path, quoting unusual names and escaping control bytes.
     * @param parent Path to the containing object.
     * @param key Exact member name, possibly empty.
     * @return A readable location such as $.objects[0].name.
     */
    inline std::string memberPath(const std::string& parent, std::string_view key)
    {
        if (!key.empty() && key.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == key.npos)
            return parent + "." + std::string(key);

        std::string result = parent + "[\"";
        constexpr char hex[] = "0123456789abcdef";
        for (unsigned char c : key)
        {
            if (c < 32)
            {
                result += "\\u00";
                result += hex[c >> 4];
                result += hex[c & 15];
            }
            else
            {
                if (c == '"' || c == '\\')
                    result += '\\';
                result += static_cast<char>(c);
            }
        }
        return result + "\"]";
    }
    /** @} */
}
