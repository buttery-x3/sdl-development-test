/**
 * @file
 * @brief World-owned objects, runtime identity and deferred destruction.
 * @defgroup world Worlds and objects
 * @brief Own objects independently of UI widgets and rendering.
 */
#pragma once

#include "../Scheduling/Scheduler.hpp"
#include "../Resources/ResourceRef.hpp"
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// The world owns each object. Keep a handle across frames and resolve it before accessing the object.
namespace Framework
{
    class World;
    class Object;
    template<typename T = Object> class ObjectHandle;

    /**
     * @brief Runtime key valid only within the issuing world. Never use as a save-file ID.
     * @ingroup world
     * A recycled slot gets a new generation. Different worlds can issue identical keys.
     */
    struct ObjectID
    {
        std::size_t index = 0; ///< Storage slot, independent of rendering order.
        std::uint32_t generation = 0; ///< Zero denotes an empty ID. Live generations start at one.

        /**
         * @brief Describe ObjectID properties once for inspection.
         * @param type Builder for the cached ObjectID description.
         */
        static void reflect(Reflection::Builder<ObjectID>& type)
        {
            type.name("ObjectID");
            type.readOnly("index", &ObjectID::index);
            type.readOnly("generation", &ObjectID::generation);
        }

        /// @return True when both slot and generation match.
        bool operator==(const ObjectID&) const = default;
    };

    /**
     * @brief Shared creation settings for the object group of every world draft.
     * @ingroup world
     */
    struct ObjectOptions
    {
        std::string name = {}; ///< Editable, non-unique label owned by the draft and copied on creation.

        /// @param type Register the name shared with live objects. IDs belong to the world.
        static void reflect(Reflection::Builder<ObjectOptions>& type);
    };

    /**
     * @brief Non-spatial base for objects owned exclusively by a world.
     * @ingroup world
     * Objects have stable addresses until swept. Use handles for longer-lived references.
     * Each world object type supplies static void reflect(Reflection::Builder<T>&).
     * Name the type and register its reflected base before any optional local properties.
     * The world supplies runtime discovery even when inspecting through an Object reference.
     */
    class Object
    {
        friend class World;

    public:
        using WorldType = World; ///< Non-spatial objects can live in any world.
        /// Shared by ObjectOptions and the editable live label.
        inline static const Reflection::PropertyDefinition<std::string> nameProperty{.name = "name"};

        /// Settings for a plain object.
        struct Options
        {
            ObjectOptions object = {}; ///< Common settings under the same key as spatial drafts.

            /// @param type Describe the creation groups for a plain object.
            static void reflect(Reflection::Builder<Options>& type)
            {
                type.name("Object.Options");
                type.property("object", &Options::object);
            }
        };

        /// Allow the world to release derived objects through its owning pointers.
        virtual ~Object() = default;
        /// A world identity cannot be copied.
        Object(const Object&) = delete;
        /// An existing identity cannot be replaced.
        Object& operator=(const Object&) = delete;

        std::string name; ///< Editable, non-unique label independent of identity.

        /// @return Owning world, which outlives the object.
        World& world() const { return owner; }
        /// @return Local key assigned when creation finishes.
        ObjectID id() const { return identity; }

        /**
         * @brief Retain a non-owning reference across frames.
         * @tparam T Requested object type. Defaults to Object.
         * @return Handle that only resolves while this object is live and compatible with T.
         */
        template<typename T = Object>
        ObjectHandle<T> handle() const;

        /**
         * @brief Retire immediately from lookup and request release at EndFrame.
         * @return True only for the first accepted request.
         * @warning The current callback can finish. Discard borrowed references before the sweep.
         */
        bool destroy();

        /// @return Whether the world has accepted a destruction request.
        bool isPendingDestruction() const { return pending; }

        /**
         * @brief Describe Object properties once for inspection.
         * @param type Builder for the cached Object description.
         */
        static void reflect(Reflection::Builder<Object>& type)
        {
            type.name("Object");
            type.property(nameProperty, &Object::name);
            type.property("id", &Object::id, nullptr, {
                .displayName = "ID",
                .description = "Object slot and generation within this world."
            });
        }

        /**
         * @return Shared concrete description bound by the world alongside the object ID.
         * @throws std::logic_error If queried before the world finishes constructing the object.
         */
        const Reflection::Type& reflectedType() const
        {
            if (!description)
                throw std::logic_error("Object reflection requires completed world creation");
            return *description;
        }

    protected:
        /**
         * @brief Initialise an object before the world publishes its identity.
         * @param world Owning world. Wait until create() returns for reflection, handles or destruction.
         * @param options Common settings forwarded by derived objects.
         */
        Object(World& world, const ObjectOptions& options) : name(options.name), owner(world) {}

        /// Drop borrowed data immediately after retirement, before any EndFrame destructors run.
        virtual void onRetired() {}

    private:
        /**
         * @param world World creating a plain object.
         * @param options Complete draft for this concrete type.
         */
        Object(World& world, const Options& options) : Object(world, options.object) {}

        World& owner; ///< Stable owner for the object's lifetime.
        const Reflection::Type* description = nullptr; ///< Borrowed program-wide description, bound after construction.
        ObjectID identity; ///< Assigned after construction, before returning to the caller.
        bool pending = false; ///< Set once when queued for destruction.
    };

    inline void ObjectOptions::reflect(Reflection::Builder<ObjectOptions>& type)
    {
        type.name("ObjectOptions");
        type.property(Object::nameProperty, &ObjectOptions::name);
    }

    /**
     * @brief Own objects and coordinate their retirement on the application thread.
     * @ingroup world
     * Traversal follows creation order independently of reusable storage slots.
     * Rendering applies its own priorities. One scheduler registration handles
     * every destruction request for this world.
     */
    class World
    {
        friend class Object;
        template<typename T> friend class ObjectHandle;

    public:
        /// Expire all handles and cancel queued work before releasing the owned objects.
        virtual ~World()
        {
            destructionTask.reset();
            lifetime.reset();
        }

        /// Objects and scheduler callbacks depend on a stable owner address.
        World(const World&) = delete;
        /// A world cannot take over another world's identity.
        World& operator=(const World&) = delete;

        /**
         * @brief Look up a key issued by this world.
         * @param id World-local runtime key. Use a handle to retain world identity too.
         * @return Borrowed live object, or nullptr for an empty, stale or pending key.
         */
        Object* find(ObjectID id) const
        {
            if (id.index >= slots.size())
                return nullptr;
            const auto& slot = slots[id.index];
            if (slot.generation != id.generation || !slot.object || slot.object->pending)
                return nullptr;
            return slot.object.get();
        }

        /// @return Number of live objects, excluding those awaiting the sweep.
        std::size_t count() const { return liveCount; }

        /**
         * @brief Visit live objects in creation order, including nonvisual and hidden objects.
         * @tparam Visitor Callable accepting a const Object reference.
         * @param visit Synchronous operation. Borrow the object only for the call.
         * @note Objects retired before their turn are skipped immediately. Objects created
         * during a visit wait for the next traversal, even if they reuse earlier slots.
         * @pre Keep this world alive and leave EndFrame dispatch to the host.
         * @code
         * world.forEachObject([](const Framework::Object& object) {
         *     SDL_Log("%s", object.name.c_str());
         * });
         * @endcode
         */
        template<class Visitor>
        void forEachObject(Visitor&& visit) const
        {
            const auto stop = lastCreated;
            auto index = firstCreated;
            while (index != noSlot)
            {
                // The callback may grow slots. Keep only indices and the stable object address.
                const Object& object = *slots[index].object;
                index = index == stop ? noSlot : slots[index].next;
                if (!object.isPendingDestruction())
                    visit(object);
            }
        }

        /**
         * @brief Validate a concrete description once, whether discovery or creation happens first.
         * @tparam T Object providing its own reflection registration.
         * @return Cached description shared by catalogues and live instances.
         * @throws std::logic_error If the named base chain does not lead to Object.
         */
        template<std::derived_from<Object> T>
        static const Reflection::Type& objectType()
        {
            static_assert(requires(Reflection::Builder<T>& builder) {
                { T::reflect(builder) } -> std::same_as<void>;
            }, "World objects must declare static void reflect(Reflection::Builder<T>&) for their own type");

            static const auto& type = validateObjectType(Reflection::typeOf<T>());
            return type;
        }

        /// Retire all current objects through the normal deferred path. New creations remain live.
        void clear()
        {
            for (auto& slot : slots)
                if (slot.object)
                    slot.object->destroy();
        }

    protected:
        /// Establish a distinct lifetime and an initially idle EndFrame task.
        World()
            : lifetime(std::make_shared<Lifetime>(*this)),
              destructionTask(Scheduling::registerTask(
                  {"World destruction", Scheduling::Phase::EndFrame}, this, &World::processDestruction)) {}

        /**
         * @brief Validate the type, construct the object, then publish its identity and description together.
         * @tparam T Object type admitted by the concrete world. Grant World access to protected constructors.
         * @param options Initial properties passed to T.
         * @return Borrowed object valid until its sweep or world shutdown.
         * @throws ResourceError If a stored resource cannot be activated before publication.
         * @throws std::logic_error If registration is invalid. No object or slot is created in that case.
         */
        template<typename T>
        T& createObject(const typename T::Options& options)
        {
            const auto& type = objectType<T>();
            auto object = std::unique_ptr<T>(new T(*this, options));
            auto& result = *object;
            Object& base = result;
            base.description = &type;
            // A failed acquisition destroys the unpublished object without consuming a slot.
            activateResources(Reflection::view(result));
            std::size_t index;
            if (freeSlots.empty())
            {
                index = slots.size();
                slots.emplace_back();
            }
            else
            {
                index = freeSlots.back();
                freeSlots.pop_back();
            }

            auto& slot = slots[index];
            base.identity = {index, slot.generation};
            slot.object = std::move(object);
            appendToOrder(index);
            ++liveCount;
            return result;
        }

    private:
        /**
         * @brief Check every declared base, including abstract types never created on their own.
         * @param type Cached concrete description. The builder already checks C++ base compatibility.
         * @return The same description after checking its chain through Object.
         * @throws std::logic_error If a name is missing or the reflected chain ends outside Object.
         */
        static const Reflection::Type& validateObjectType(const Reflection::Type& type)
        {
            const auto& root = Reflection::typeOf<Object>();
            for (auto* current = &type; ; current = current->base())
            {
                if (!current->hasExplicitName())
                    throw std::logic_error(std::string("Missing type.name() for world object type ") +
                                           current->native().name());
                if (current == &root)
                    return type;
                if (!current->base())
                    throw std::logic_error("Missing reflected base for " + std::string(current->name()) +
                                           " while registering " + std::string(type.name()) +
                                           ". Call type.base<Parent>() to link the chain to Object");
            }
        }

        /// One token per world. Only the world keeps a strong reference between lookups.
        struct Lifetime
        {
            World& world; ///< Borrowed only while the issuing world exists.
        };

        static constexpr auto noSlot = std::numeric_limits<std::size_t>::max(); ///< End of the creation chain.

        /// Reusable location for a single object. Indices survive slot vector growth.
        struct Slot
        {
            std::unique_ptr<Object> object; ///< Sole owner until EndFrame or shutdown.
            std::uint32_t generation = 1; ///< Advanced before publishing a replacement.
            std::size_t previous = noSlot; ///< Earlier neighbour in creation order until swept.
            std::size_t next = noSlot; ///< Later neighbour in creation order until swept.
        };

        /// @param index Newly published slot. Reusing storage always appends a new creation.
        void appendToOrder(std::size_t index)
        {
            auto& slot = slots[index];
            slot.previous = lastCreated;
            slot.next = noSlot;
            if (lastCreated == noSlot)
                firstCreated = index;
            else
                slots[lastCreated].next = index;
            lastCreated = index;
        }

        /// @param slot Retired slot to unlink before reuse or any user destructor can run.
        void unlinkFromOrder(Slot& slot)
        {
            if (slot.previous == noSlot)
                firstCreated = slot.next;
            else
                slots[slot.previous].next = slot.next;
            if (slot.next == noSlot)
                lastCreated = slot.previous;
            else
                slots[slot.next].previous = slot.previous;
            slot.previous = slot.next = noSlot;
        }

        /**
         * @brief Remove a live object from lookup and queue its slot once.
         * @param object Member of this world requesting destruction.
         * @return False during construction, teardown or after a previous request.
         */
        bool retire(Object& object)
        {
            if (object.pending || !object.identity.generation || !lifetime)
                return false;

            retired.push_back(object.identity);
            object.pending = true;
            --liveCount;
            destructionTask.request();
            object.onRetired();
            return true;
        }

        /// Release just the queued objects. Destructors can queue more work for the next EndFrame.
        void processDestruction()
        {
            auto batch = std::exchange(retired, {});
            for (const auto id : batch)
            {
                auto& slot = slots[id.index];
                unlinkFromOrder(slot);
                // Remove ownership before running user destructors, which might grow the slot vector.
                auto object = std::move(slot.object);
                if (slot.generation != std::numeric_limits<std::uint32_t>::max())
                {
                    ++slot.generation;
                    freeSlots.push_back(id.index);
                }
                // Exhausted slots stay empty so a very old handle can never become valid again.
            }
        }

        std::shared_ptr<Lifetime> lifetime; ///< Weak handle lookups expire before teardown.
        std::size_t liveCount = 0; ///< Updated on creation and retirement.
        std::size_t firstCreated = noSlot; ///< Oldest unswept slot, possibly pending destruction.
        std::size_t lastCreated = noSlot; ///< Newest unswept slot, independent of storage index.
        std::vector<std::size_t> freeSlots; ///< Vacant indices eligible for another generation.
        std::vector<ObjectID> retired; ///< Exactly one entry per pending object.
        std::vector<Slot> slots; ///< Owns spatial and non-spatial objects together.
        Scheduling::TaskRegistration destructionTask; ///< Coalesces all requests for this owner.
    };

    /**
     * @brief Copyable, non-owning reference that survives slot reuse and world teardown.
     * @ingroup world
     * @tparam T Object type required at lookup. Use Object for a heterogeneous selection.
     * @note Resolve and use on the application thread. Retain the handle across frames, not get()'s result.
     */
    template<typename T>
    class ObjectHandle
    {
        friend class Object;

    public:
        /// An empty selection resolves to nullptr.
        ObjectHandle() = default;

        /// @return Borrowed object, or nullptr after retirement, type mismatch or world shutdown.
        T* get() const
        {
            static_assert(std::derived_from<T, Object>, "Handles require an Object type.");
            auto owner = lifetime.lock();
            return owner ? dynamic_cast<T*>(owner->world.find(identity)) : nullptr;
        }

        /// @return Whether the requested type can be borrowed now.
        explicit operator bool() const { return get() != nullptr; }

    private:
        /**
         * @brief Bind the local key to its issuing world.
         * @param object Source of both the lifetime token and the key.
         */
        explicit ObjectHandle(const Object& object)
            : lifetime(object.world().lifetime), identity(object.id()) {}

        std::weak_ptr<World::Lifetime> lifetime; ///< Never prolongs world ownership.
        ObjectID identity; ///< Slot and generation captured together.
    };

    template<typename T>
    inline ObjectHandle<T> Object::handle() const
    {
        return ObjectHandle<T>(*this);
    }

    inline bool Object::destroy()
    {
        return owner.retire(*this);
    }
}
