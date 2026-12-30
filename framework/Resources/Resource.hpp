/**
 * @file
 * @defgroup resources Resources
 * @brief Share packaged assets across applications, worlds and preload groups.
 */
#pragma once

#include <string>
#include <utility>

// Implement the load and unload hooks here so a manager can manage different asset types together.
namespace Framework
{
    /**
     * @brief One loaded asset in a manager cache.
     * @ingroup resources
     * ResourceManager manages the data while
     * graphics services are available. Derived types expose their own accessors.
     */
    class Resource
    {
        friend class ResourceManager;

    public:
        /// Destroy through the manager's owning base pointer after unloading.
        virtual ~Resource() = default;
        /// Resource addresses stay fixed for the lifetime of the cache entry.
        Resource(const Resource&) = delete;
        /// Prevent replacing a registered definition or its loaded data.
        Resource& operator=(const Resource&) = delete;

    protected:
        /// Loading is separate so the manager can clean up a partially loaded resource.
        Resource() = default;

    private:
        /**
         * @brief Acquire data while the framework services are running.
         * @param file Resolved file path, borrowed for this call.
         * @return True on success. Log the cause of any failure before returning false.
         */
        virtual bool load(const std::string& file) = 0;

        /// Release data, including any partial state left by a failed load.
        virtual void unload() noexcept = 0;
    };
}
