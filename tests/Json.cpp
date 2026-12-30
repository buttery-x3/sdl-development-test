/** @file Standalone Windows and WebAssembly checks for the in-memory JSON API. */
#include "../framework/Json/Builder.hpp"
#include "../framework/Json/Document.hpp"
#include <cstdio>
#include <cstdint>
#include <limits>

namespace
{
    /// @param passed Condition to verify even in optimised builds.
    /// @param context Short diagnostic for a failed check.
    void check(bool passed, const char* context)
    {
        if (!passed)
            throw std::runtime_error(context);
    }

    /// @tparam Operation A check expected to throw.
    /// @param kind Expected failure category.
    /// @param path Expected diagnostic location.
    /// @param operation Operation to exercise.
    template<class Operation>
    void expect(Json::ErrorKind kind, std::string_view path, Operation operation)
    {
        try { operation(); }
        catch (const Json::Error& error)
        {
            check(error.kind == kind && error.path == path, error.what());
            if (kind == Json::ErrorKind::Syntax)
                check(error.line && error.column, "missing syntax location");
            return;
        }
        throw std::runtime_error("Expected JSON error");
    }

    /// Verify shared lifetimes, temporary strings, repeated writes and owned extractions.
    void ownership()
    {
        Json::Builder builder;
        auto root = builder.createObject();
        auto sprite = root.addArray("objects").appendObject();
        {
            std::string key(64, 'k'), text(99, 'a');
            sprite.set(key, text);
            key.assign(64, 'z');
            text.assign(99, 'z');
        }
        sprite.set("name", "Orange Spark");
        auto original = builder.write();
        auto alias = builder;
        sprite.set("name", "Blue Spark");
        auto pretty = alias.write({.pretty = true});
        check(pretty.find('\n') != pretty.npos && original.find('\n') == original.npos, "formatting");

        auto saved = Json::Document::parse(original).root().at("objects").at(0);
        original.clear();
        check(saved.at("name").asString() == "Orange Spark", "saved child");
        check(saved.at(std::string(64, 'k')).asString() == std::string(99, 'a'), "copied strings");
        auto copy = Json::Document::parse(pretty).root().at("objects").at(0);
        check(copy.size() == 2 && copy.at("name").as<std::string>() == "Blue Spark", "scalar replacement");
        check(!copy.find("missing"), "optional lookup");

        auto child = Json::Builder{}.createObject().addArray("retained");
        child.appendObject().set("stillAlive", true);
        auto entries = root.addArray("entries");
        for (int i = 0; i < 1000; ++i)
            entries.appendObject().set("index", i);
        sprite.set("name", "After Growth");
        auto data = Json::Document::parse(builder.write()).root();
        check(data.at("objects").at(0).at("name").asString() == "After Growth", "stable mutable child");
        int index = 0;
        for (auto entry : data.at("entries").elements())
            check(entry.at("index").as<int>() == index++, "nested object sequence");
        check(index == 1000, "all nested objects visited");
        auto kept = Json::Document::parse(std::string(R"({"value":"kept"})")).root().at("value");
        check(kept.asString() == "kept", "temporary document and source");
    }

    /// Exercise nested ranges, scalar roots, Unicode, embedded nulls and numeric limits.
    void roundTrip()
    {
        Json::Builder builder;
        auto array = builder.createArray();
        array.append(nullptr);
        array.append(false);
        array.append(std::numeric_limits<std::uint64_t>::max());
        array.append(std::numeric_limits<std::int64_t>::min());
        array.append(0.123456789012345);
        array.append(-0.7f);
        auto nested = array.appendArray();
        std::string key("a\0b", 3);
        std::string name("x\0y", 3);
        name += " \xE2\x9C\xA8 \"test\"";
        nested.appendObject().set(key, name);
        auto root = Json::Document::parse(builder.write()).root();
        check(root.size() == 7 && root.at(0).isNull() && !root.at(1).as<bool>(), "null and false");
        check(root.at(2).as<std::uint64_t>() == UINT64_MAX && root.at(3).as<std::int64_t>() == INT64_MIN,
              "integer boundaries");
        check(root.at(4).as<double>() == 0.123456789012345 && root.at(5).as<float>() == -0.7f, "reals");
        check(root.at(6).at(0).at(key).asString() == name, "embedded nulls and unicode");
        std::size_t count = 0;
        for (auto value : Json::Document::parse(builder.write()).root().elements())
        {
            check(value.path() == "$[" + std::to_string(count++) + "]", "array paths");
            if (value.isArray())
                for (auto [member, item] : value.at(0).members())
                    check(member == key && item.asString() == name, "member iteration");
        }
        check(count == 7, "array traversal");
        const auto object = Json::Document::parse(R"({"a":[],"b":null,"c":{},"c":42})").root();
        std::string keys;
        for (auto [keyName, value] : object.members())
            keys += keyName;
        check(keys == "abcc" && object.at("c").isObject(), "member order and duplicate lookup");
        check(object.find("b")->isNull() && !object.find("absent"), "present null");
        for ([[maybe_unused]] auto ignored : object.at("a").elements())
            throw std::runtime_error("empty range");
        Json::Builder scalar;
        scalar.setRoot("hello");
        check(Json::Document::parse(scalar.write()).root().asString() == "hello", "scalar root");
    }

    /// Verify errors remain catchable with precise paths on both targets.
    void failures()
    {
        using enum Json::ErrorKind;
        expect(Syntax, "", [] { Json::Document::parse(""); });
        expect(Syntax, "", [] { Json::Document::parse("true false"); });
        try
        {
            Json::Document::parse("{\n\"x\": ]}");
            throw std::runtime_error("expected syntax error");
        }
        catch (const Json::Error& error)
        {
            check(error.kind == Syntax && error.line == 2 && error.column == 6, error.what());
        }
        auto root = Json::Document::parse(R"({"a.b":[256,-1,1.5,true,1e40,18446744073709551615]})").root();
        auto a = root.at("a.b");
        expect(Missing, "$.missing", [&] { root.at("missing"); });
        expect(Missing, "$[\"a.b\"][6]", [&] { a.at(6); });
        expect(Type, "$", [&] { root.elements(); });
        expect(Type, "$[\"a.b\"]", [&] { a.members(); });
        expect(Range, "$[\"a.b\"][0]", [&] { a.at(0).as<std::uint8_t>(); });
        expect(Range, "$[\"a.b\"][1]", [&] { a.at(1).as<unsigned>(); });
        expect(Type, "$[\"a.b\"][2]", [&] { a.at(2).as<int>(); });
        expect(Type, "$[\"a.b\"][3]", [&] { a.at(3).as<float>(); });
        expect(Range, "$[\"a.b\"][4]", [&] { a.at(4).as<float>(); });
        expect(Range, "$[\"a.b\"][5]", [&] { a.at(5).as<std::int64_t>(); });
        Json::Builder builder;
        expect(Write, "$", [&] { builder.write(); });
        auto obj = builder.createObject();
        auto items = obj.addArray("items");
        expect(Write, "$", [&] { builder.createArray(); });
        expect(Write, "$.items", [&] { obj.set("items", 1); });
        expect(Write, "$.items", [&] { obj.addArray("items"); });
        expect(Type, "$.items", [&] { items.set("bad", true); });
        expect(Type, "$", [&] { obj.append(true); });
        expect(Range, "$.items[0]", [&] { items.append(std::numeric_limits<double>::infinity()); });
        items.append(2);
        check(builder.write() == R"({"items":[2]})", "recovery after failed mutations");
        obj.set("bad", "\xff");
        expect(Write, "$", [&] { builder.write(); });
    }
}

/// @return Zero only after all checks pass.
int main()
{
    try
    {
        ownership();
        roundTrip();
        failures();
        std::puts("JSON ownership, iteration, round trips and error checks passed");
        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "JSON check failed: %s\n", error.what());
        return 1;
    }
}
