/**
 * @file
 * @brief Shared declarations for reflection descriptors and runtime lookup.
 * @ingroup reflection
 */
#pragma once

// Declare lookup before Value and Type refer to each other. Include Reflection.hpp for the definitions.
namespace Reflection
{
    class Type;
    class Value;
    template<class T> class Builder;

    /**
     * @ingroup reflection
     * @brief Build once on first use. Descriptions never hold an inspected instance.
     * @tparam T Unqualified C++ type. Unregistered types are opaque leaves.
     * @return Immutable process-local description, including inherited properties, actions and signals.
     */
    template<class T> const Type& typeOf();

    /**
     * @ingroup reflection
     * @brief Borrow a live object, preserving constness and discovering opted-in runtime types.
     * A polymorphic object can supply its concrete description through reflectedType().
     * Worlds bind it automatically during creation. Wait for creation to finish before inspection.
     * If no exact runtime description is available, the static type is used.
     * @tparam T Mutable or const object type, deduced from an lvalue.
     * @param object Existing instance. Resolve handles again before each independent operation.
     * @return View valid only while the object and its storage remain live.
     */
    template<class T> Value view(T& object);
}
