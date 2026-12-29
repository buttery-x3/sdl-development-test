/**
 * @file
 * @brief Lifecycle contract for collection-owned assets.
 * @ingroup core
 */
#pragma once

#include <string>
#include <utility>

// Implement the load and unload hooks here so a collection can manage different asset types together.
namespace Framework
{
    /**
     * @brief A persistent asset definition whose loaded data has a shorter lifetime.
     * @ingroup core
     * Constructors only record settings. ResourceCollection manages the data while
     * graphics services are available. Derived types expose their own accessors.
     */
    class Resource
    {
        friend class ResourceCollection;

    public:
        /// Destroy through the collection's owning base pointer after unloading.
        virtual ~Resource() = default;
        /// Resource addresses stay fixed for the lifetime of the collection.
        Resource(const Resource&) = delete;
        /// Prevent replacing a registered definition or its loaded data.
        Resource& operator=(const Resource&) = delete;

    protected:
        /**
         * @brief Record an asset without opening it or calling SDL.
         * @param path File relative to the executable or web filesystem root.
         */
        explicit Resource(std::string path) : path(std::move(path)) {}

    private:
        /**
         * @brief Acquire data while the framework services are running.
         * @param file Resolved file path, borrowed for this call.
         * @return True on success. Log the cause of any failure before returning false.
         */
        virtual bool load(const std::string& file) = 0;

        /// Release data, including any partial state left by a failed load.
        virtual void unload() = 0;

        std::string path; ///< Relative path retained across unload and reload.
    };
}
