/**
 * @file
 * @brief Portable file filters and distinct open and save outcomes.
 * @ingroup file_access
 */
#pragma once

#include "Document.hpp"
#include <stdexcept>
#include <variant>

// Dialogs exchange documents with the application through these platform-independent types.
namespace Files
{
    /**
     * @brief Suggest a group of extensions to a picker. Readers must still validate the data.
     * @ingroup file_access
     * @code
     * Files::FileFilter images{.name = "Images", .extensions = {"png", "jpg", "jpeg"}};
     * @endcode
     */
    struct FileFilter
    {
        std::string name; ///< Human-readable label for the group.
        std::vector<std::string> extensions; ///< Bare extensions without leading dots or wildcards.
    };

    /// @brief The user dismissed the picker without selecting a file.
    /// @ingroup file_access
    struct Cancelled {};

    /// @brief A picker or file transfer failed.
    /// @ingroup file_access
    struct Error
    {
        std::string message; ///< Owned diagnostic copied before platform callback data expires.
    };

    /// @brief The platform confirmed that writing the file succeeded.
    /// @ingroup file_access
    struct Saved {};

    /// @brief A browser download was requested. Its final outcome is unknown.
    /// @ingroup file_access
    struct DownloadRequested {};

    /**
     * @brief One or more loaded documents, cancellation or an error.
     * @ingroup file_access
     * @code
     * if (result.opened())
     *     for (const auto& file : result.documents())
     *         inspect(file);
     * @endcode
     */
    class OpenResult
    {
    public:
        /**
         * @brief Take ownership of all loaded files in selection order.
         * @param files At least one document, even for a single-file picker.
         * @throws std::invalid_argument For an empty selection. Use Cancelled for dismissal.
         */
        explicit OpenResult(std::vector<Document> files) : outcome(std::move(files))
        {
            if (documents().empty())
                throw std::invalid_argument("Opening files requires at least one document");
        }

        /// @param value Dismissal without any file data.
        explicit OpenResult(Cancelled value) : outcome(value) {}
        /// @param failure Diagnostic for a failed selection or read.
        explicit OpenResult(Error failure) : outcome(std::move(failure)) {}

        /// @return True when the selected documents are available.
        [[nodiscard]] bool opened() const { return std::holds_alternative<std::vector<Document>>(outcome); }
        /// @return True when the user dismissed the picker.
        [[nodiscard]] bool cancelled() const { return std::holds_alternative<Cancelled>(outcome); }
        /// @return True when selection or reading failed.
        [[nodiscard]] bool failed() const { return std::holds_alternative<Error>(outcome); }

        /// @return Documents borrowed from this result in selection order.
        /// @throws std::bad_variant_access Unless opened() is true.
        [[nodiscard]] const std::vector<Document>& documents() const
        {
            return std::get<std::vector<Document>>(outcome);
        }

        /// @return Diagnostic borrowed from this result.
        /// @throws std::bad_variant_access Unless failed() is true.
        [[nodiscard]] const std::string& error() const { return std::get<Error>(outcome).message; }

    private:
        std::variant<std::vector<Document>, Cancelled, Error> outcome; ///< One outcome per open request.
    };

    /**
     * @brief Distinguish a confirmed write from a download request, cancellation or failure.
     * @ingroup file_access
     * Only saved() confirms a write. A browser may still block or cancel a requested download.
     */
    class SaveResult
    {
    public:
        /// @param value Confirmation that writing succeeded.
        explicit SaveResult(Saved value) : outcome(value) {}
        /// @param value Download request whose completion cannot be observed.
        explicit SaveResult(DownloadRequested value) : outcome(value) {}
        /// @param value Dismissal without writing.
        explicit SaveResult(Cancelled value) : outcome(value) {}
        /// @param failure Diagnostic for a failed selection or write.
        explicit SaveResult(Error failure) : outcome(std::move(failure)) {}

        /// @return True only for a confirmed write.
        [[nodiscard]] bool saved() const { return std::holds_alternative<Saved>(outcome); }
        /// @return True when the browser was asked to download the document.
        [[nodiscard]] bool downloadRequested() const { return std::holds_alternative<DownloadRequested>(outcome); }
        /// @return True when the user dismissed the picker.
        [[nodiscard]] bool cancelled() const { return std::holds_alternative<Cancelled>(outcome); }
        /// @return True when selection or writing failed.
        [[nodiscard]] bool failed() const { return std::holds_alternative<Error>(outcome); }

        /// @return Diagnostic borrowed from this result.
        /// @throws std::bad_variant_access Unless failed() is true.
        [[nodiscard]] const std::string& error() const { return std::get<Error>(outcome).message; }

    private:
        std::variant<Saved, DownloadRequested, Cancelled, Error> outcome; ///< One outcome per save request.
    };
}
