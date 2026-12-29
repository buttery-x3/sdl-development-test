/**
 * @file
 * @brief Shared lifetime for a set of signal connections.
 * @ingroup events
 */
#pragma once

#include "Connection.hpp"
#include <algorithm>
#include <vector>

// Group connections even when their signals have different callback signatures.
namespace Events
{
    /**
     * @brief Keep listeners active until the group is cleared or destroyed.
     * @ingroup events
     * @code
     * selectionConnections.add(selection.changed.connect(this, &Editor::refresh));
     * @endcode
     */
    class ConnectionGroup
    {
    public:
        /**
         * @brief Take ownership of a connection without keeping its signal alive.
         * @param connection Handle returned by connect(). Disconnected handles are ignored.
         */
        void add(Connection connection)
        {
            if (!connection.connected())
                return;
            // Long-lived listeners can outlast many short-lived signals. Reuse their slots before growing.
            if (connections.size() == connections.capacity())
                std::erase_if(connections, [](const Connection& item) { return !item.connected(); });
            connections.push_back(std::move(connection));
        }

        /// Disconnect all listeners together. A callback already executing may finish.
        void clear() { connections.clear(); }

    private:
        std::vector<Connection> connections; ///< Destruction of each handle cancels its registration.
    };
}
