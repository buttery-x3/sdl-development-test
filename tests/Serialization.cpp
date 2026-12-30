/** @file Exercise reflection-driven JSON conversion before SDL initialisation. */
#include "../framework/Serialization/Json.hpp"
#include "../framework/World/Sprite.hpp"
#include <cstdio>
#include <vector>

namespace
{
    using Codec = Serialization::Json;
    using Transform = Framework::Transform2D;
    using Options = Framework::Sprite::Options;

    /// @param passed Condition to verify even in optimised builds.
    /// @param context Explanation on failure.
    void check(bool passed, const char* context)
    {
        if (!passed)
            throw std::runtime_error(context);
    }

    /// @tparam Failure Expected exception class.
    /// @tparam Operation Callable performing the failing conversion.
    /// @param path Required location of the failure.
    /// @param operation Conversion to check.
    template<class Failure, class Operation>
    void expect(std::string_view path, Operation operation)
    {
        try { operation(); }
        catch (const Failure& error)
        {
            check(error.path == path, error.what());
            return;
        }
        throw std::runtime_error("Expected conversion failure at " + std::string(path));
    }

    /// Confirm the reflection descriptions alone supply coordinates and default scales.
    void transforms()
    {
        const Transform original{.position = {-4.125f, 0.3f}, .scale = {2, 0.125f}, .rotation = 720.123456789};
        auto text = Codec::write(original, {.pretty = true});
        auto root = Json::Document::parse(text).root();
        check(text.find('\n') != text.npos && root.size() == 3, "pretty transform");
        check(root.at("position").at("x").as<float>() == -4.125f, "point registration");
        auto copy = Codec::read<Transform>(text);
        check(copy.position.x == original.position.x && copy.position.y == original.position.y &&
              copy.scale.x == original.scale.x && copy.scale.y == original.scale.y &&
              copy.rotation == original.rotation, "transform round trip");
        auto partial = Codec::read<Transform>(R"({"rotation":-45,"scale":{"x":0}})");
        check(partial.position.x == 0 && partial.scale.x == 0 && partial.scale.y == 1 &&
              partial.rotation == -45, "defaults and suggested editing range");
        std::puts("Transform2D round trip and partial defaults passed");
    }

    /// Exercise every sprite group and retain a texture identity without loading a texture.
    void sprites()
    {
        const Options original{
            .object = {.name = "Orange \"Spark\""},
            .transform = {.position = {280, 330}, .scale = {4, 4}, .rotation = -15.25},
            .visual = {.visible = false, .hitTestable = false, .zIndex = -10},
            .appearance = {
                .texture = Framework::ResourceID{"particles/spark_2.png"},
                .anchor = {0.25f, 0.75f}, .colour = {255, 149, 48, 0}
            }
        };
        const auto text = Codec::write(original);
        auto root = Json::Document::parse(text).root();
        check(root.size() == 4 && !root.find("id") && root.at("visual").at("zIndex").as<int>() == -10,
              "sprite group names");
        auto appearance = root.at("appearance");
        check(appearance.at("texture").asString() == "particles/spark_2.png" &&
              appearance.at("colour").at("g").as<int>() == 149, "resource path and registered channels");

        auto copy = Codec::read<Options>(text);
        check(copy.object.name == original.object.name && copy.transform.position.x == 280 &&
              copy.transform.rotation == -15.25 && !copy.visual.visible && !copy.visual.hitTestable &&
              copy.visual.zIndex == -10 && copy.appearance.anchor.y == 0.75f &&
              copy.appearance.colour.a == 0 && copy.appearance.texture.id() == original.appearance.texture.id() &&
              !copy.appearance.texture.active() && !copy.appearance.texture.get(), "sprite round trip");
        check(Codec::write(copy) == text, "stable re-encoding");
        copy.object.name.clear();
        check(original.object.name == "Orange \"Spark\"", "independent settings");

        auto partial = Codec::read<Options>(R"({"appearance":{"colour":{"g":0}},"visual":{"visible":false}})");
        check(partial.appearance.colour.g == 0 && partial.appearance.colour.a == 255 &&
              partial.appearance.anchor.x == 0.5f && partial.transform.scale.y == 1 &&
              !partial.visual.visible && partial.visual.hitTestable && partial.appearance.texture.id().empty(),
              "nested sprite defaults");
        check(Codec::read<Options>(Codec::write(Options{})).appearance.texture.id().empty(), "empty resource");
        std::puts("Sprite::Options groups, colour, resource identity and default checks passed");
    }

    /// Test-only property demonstrates that a new type needs no JSON registration.
    struct Limited
    {
        int level = 1; ///< Small range to test metadata separately from integer overflow.
        /// @return Current level.
        int get() const { return level; }
        /// @param value Level accepted through reflection.
        void set(int value) { level = value; }
        /// @param type Ordinary checked scalar accessor registration.
        static void reflect(Reflection::Builder<Limited>& type)
        {
            type.property("level", &Limited::get, &Limited::set, {.numeric = {.limits = {0, 10}}});
        }
    };

    /// An opaque field must fail explicitly instead of disappearing from saved data.
    struct Unsupported
    {
        std::vector<double> samples; ///< Sequence conversion is outside the current scalar and group rules.
        /// @param type Register a field without a corresponding value conversion.
        static void reflect(Reflection::Builder<Unsupported>& type)
        {
            type.property("samples", &Unsupported::samples);
        }
    };

    /// Confirm user-facing failure locations and enforce the existing reflection limits.
    void failures()
    {
        check(Codec::read<Limited>(Codec::write(Limited{8})).level == 8, "registered accessor");
        expect<Serialization::Error>("$.level", [] { Codec::read<Limited>(R"({"level":11})"); });
        expect<Serialization::Error>("$.level", [] { Codec::write(Limited{-1}); });
        expect<Serialization::Error>("$.samples", [] { Codec::write(Unsupported{}); });
        expect<Serialization::Error>("$.samples", [] { Codec::read<Unsupported>(R"({"samples":[]})"); });
        expect<Serialization::Error>("$.transform.angle", [] {
            Codec::read<Options>(R"({"transform":{"angle":2}})");
        });
        expect<Serialization::Error>("$.visual.visible", [] {
            Codec::read<Options>(R"({"visual":{"visible":false,"visible":true}})");
        });
        expect<Serialization::Error>("$.appearance.texture", [] {
            Codec::read<Options>(R"({"appearance":{"texture":"../missing.png"}})");
        });
        expect<Json::Error>("$.appearance.colour.r", [] {
            Codec::read<Options>(R"({"appearance":{"colour":{"r":256}}})");
        });
        expect<Json::Error>("$.transform.position.y", [] {
            Codec::read<Options>(R"({"transform":{"position":{"y":"12"}}})");
        });
        expect<Json::Error>("$.visual.zIndex", [] {
            Codec::read<Options>(R"({"visual":{"zIndex":1.5}})");
        });
        expect<Json::Error>("$.scale", [] { Codec::read<Transform>(R"({"scale":null})"); });
        expect<Json::Error>("$", [] { Codec::read<Options>("[]"); });
        expect<Json::Error>("", [] { Codec::read<Options>("{"); });
        std::puts("Serialization limits, setters and diagnostic path checks passed");
    }
}

/// @return Zero when all conversions work without a world, renderer or application.
int main()
{
    try
    {
        transforms();
        sprites();
        failures();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Serialization check failed: %s\n", error.what());
        return 1;
    }
}
