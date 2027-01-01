/** @file Check scene documents and live world reconstruction on desktop and web. */
#include "../framework/World/SceneSerialization.hpp"
#include "../framework/Files/DialogTypes.hpp"
#include "../app/Demos/SparkDemo.hpp"
#include <cstdio>
#include <limits>

namespace
{
    using namespace Framework;
    using Codec = SceneSerialization;

    /// @param passed Required invariant, including in optimised builds.
    /// @param message Explanation of a failed check.
    void check(bool passed, const char* message)
    {
        if (!passed)
            throw std::runtime_error(message);
    }

    /// @param example Real spark scene JSON to exchange as an in-memory file before SDL startup.
    void fileTypes(const std::string& example)
    {
        using namespace Files;
        FileFilter filter{.name = "Scenes", .extensions = {"json"}};
        auto scene = Document::fromText("Sparks.scene.json", std::string(example));
        check(scene.name.ends_with(filter.extensions.front()) && scene.text() == example,
              "Document lost its name or temporary source text");
        const auto restored = Codec::read(scene.text(), Editor::createObjectCatalogue());
        check(Codec::write(restored, {.pretty = true}) == example, "Scene document round trip");

        const std::string bytes("a\0\xff", 3);
        auto binary = Document::fromText("data.bin", bytes);
        check(binary.contents.size() == 3 && binary.contents.back() == std::byte{0xff} &&
              binary.text() == bytes && binary.text().data() == reinterpret_cast<const char*>(binary.contents.data()),
              "Binary bytes or borrowed view changed");
        OpenResult opened{std::vector<Document>{std::move(scene), std::move(binary), Document::fromText("empty", {})}};
        check(opened.opened() && !opened.failed() && !opened.cancelled() &&
              opened.documents().size() == 3 && opened.documents().front().text() == example &&
              opened.documents()[1].text() == bytes && opened.documents().back().text().empty(),
              "Document order or empty file handling");
        try
        {
            OpenResult empty{std::vector<Document>{}};
            throw std::runtime_error("Accepted a successful open with no documents");
        }
        catch (const std::invalid_argument&) {}
        OpenResult cancelled{Cancelled{}};
        OpenResult failed{Files::Error{"Read failed"}};
        check(cancelled.cancelled() && !cancelled.opened() && !cancelled.failed() &&
              failed.failed() && failed.error() == "Read failed", "Open outcomes");

        SaveResult saved{Saved{}};
        SaveResult download{DownloadRequested{}};
        SaveResult dismissed{Cancelled{}};
        SaveResult error{Files::Error{"Write failed"}};
        check(saved.saved() && !saved.downloadRequested() && download.downloadRequested() &&
              !download.saved() && dismissed.cancelled() && !dismissed.failed() &&
              error.failed() && error.error() == "Write failed", "Save outcomes");
        std::puts("File documents, filters, open and save outcomes passed");
    }

    /// @param input Document that must be rejected.
    /// @param path Expected error location, empty for invalid JSON syntax.
    void reject(std::string_view input, std::string_view path)
    {
        try { Codec::read(input, Editor::createObjectCatalogue()); }
        catch (const Serialization::Error& error) { return check(error.path == path, error.what()); }
        catch (const Json::Error& error) { return check(error.path == path, error.what()); }
        throw std::runtime_error("Accepted invalid scene at " + std::string(path));
    }

    /// Verify that external data never inherits an application's interactive preferences.
    void defaults()
    {
        auto catalogue = Editor::createObjectCatalogue();
        auto preset = catalogue.find("Sprite")->createDefinition();
        const auto view = preset.properties();
        const auto* options = view.get<Sprite::Options>();
        check(options && options->object.name == "New Sprite" && options->transform.scale.x == 3 &&
              !options->appearance.texture.id().empty(), "Editor preset changed");

        auto restored = Codec::read(R"({"objects":[{"options":{},"type":"Sprite"}],
                                       "version":1,"format":"Scene2D"})", catalogue);
        Scene2D expected;
        expected.add<Sprite>();
        check(Codec::write(restored) == Codec::write(expected), "Preset leaked into scene defaults");
        check(Codec::read(Codec::write(Scene2D{}), catalogue).empty(), "Empty scene");
        const auto unknownAsset = Codec::read(R"({"format":"Scene2D","version":1,"objects":[
            {"type":"Sprite","options":{"appearance":{"texture":"particles/not-installed.png"}}}]})", catalogue);
        ResourceCollection assets;
        unknownAsset.collectResources(assets);
        check(assets.size() == 1 && resources().size() == 0, "Unexpected resource activation");
        std::puts("Scene defaults, preset independence and inactive resources passed");
    }

    /// Validate both the scene envelope and nested property paths.
    void failures()
    {
        reject("{", "");
        reject("[]", "$");
        reject(R"({"format":"Layout","version":1,"objects":[]})", "$.format");
        reject(R"({"format":"Scene2D","objects":[]})", "$.version");
        reject(R"({"format":"Scene2D","version":2,"objects":[]})", "$.version");
        reject(R"({"format":"Scene2D","version":1.5,"objects":[]})", "$.version");
        reject(R"({"format":"Scene2D","version":1,"version":1,"objects":[]})", "$.version");
        reject(R"({"format":"Scene2D","version":1,"extra":0,"objects":[]})", "$.extra");
        reject(R"({"format":"Scene2D","version":1})", "$.objects");
        reject(R"({"format":"Scene2D","version":1,"objects":{}})", "$.objects");
        const auto entries = [](std::string entry, std::string_view path) {
            reject(R"({"format":"Scene2D","version":1,"objects":[{"type":"Sprite","options":{}},)" +
                   entry + "]}", "$.objects[1]" + std::string(path));
        };
        entries("null", "");
        entries(R"({"options":{}})", ".type");
        entries(R"({"type":"sprite","options":{}})", ".type");
        entries(R"({"type":"Sprite","type":"Sprite","options":{}})", ".type");
        entries(R"({"type":"Sprite","extra":0,"options":{}})", ".extra");
        entries(R"({"type":"Sprite"})", ".options");
        entries(R"({"type":"Sprite","options":null})", ".options");
        entries(R"({"type":"Sprite","options":{"transform":{"angle":1}}})", ".options.transform.angle");
        entries(R"({"type":"Sprite","options":{"visual":{"visible":true,"visible":false}}})",
                ".options.visual.visible");
        entries(R"({"type":"Sprite","options":{"appearance":{"colour":{"r":256}}}})", ".options.appearance.colour.r");
        entries(R"({"type":"Sprite","options":{"appearance":{"texture":"../bad.png"}}})", ".options.appearance.texture");

        Scene2D invalid;
        invalid.add<Sprite>({.transform = {.rotation = std::numeric_limits<double>::infinity()}});
        try { Codec::write(invalid); }
        catch (const Json::Error& error)
        {
            check(error.path == "$.objects[0].options.transform.rotation", "Write path");
            std::puts("Scene validation and diagnostic paths passed");
            return;
        }
        throw std::runtime_error("Accepted non-finite rotation");
    }

    /// @param example Two sprites sharing a texture, used for both replacement and append.
    void replacement(const std::string& example)
    {
        World2D world;
        const auto sparks = Codec::read(example, Editor::createObjectCatalogue());
        const auto original = sparks.instantiate(world);
        original.front().get()->name = "Unsaved edit";
        const auto before = Codec::write(Scene2D::capture(world));

        // The first sprite succeeds before the second resource fails to activate.
        auto broken = sparks;
        broken.remove(1);
        broken.add<Sprite>({.appearance = {.texture = {"particles/not-installed.png"}}});
        try
        {
            broken.replaceContents(world);
            throw std::runtime_error("Missing texture accepted");
        }
        catch (const ResourceError&)
        {
            check(original[0].get() && original[1].get() && world.count() == 2 &&
                  Codec::write(Scene2D::capture(world)) == before, "Failed load lost original objects");
        }

        // Leave the failed additions pending until after another replacement.
        const auto marker = world.create<Object>().handle();
        sparks.replaceContents(world);
        check(!original[0].get() && !original[1].get() && !marker.get(), "Old handles still live");
        check(world.count() == 2 && Codec::write(Scene2D::capture(world)) == Codec::write(sparks),
              "Replacement lost scene contents or order");
        Scheduling::executePhase(Scheduling::Phase::EndFrame);
        check(resources().size() == 1 && world.count() == 2, "Shared texture or replacement lost during sweep");
        const auto appended = sparks.instantiate(world);
        check(world.count() == 4 && !marker.get() && !original[0].get() && !original[1].get(),
              "Append or slot reuse broke replacement");
        Scene2D{}.replaceContents(world);
        check(world.count() == 0 && !appended[0].get() && !appended[1].get(), "Empty replacement");
        Scheduling::executePhase(Scheduling::Phase::EndFrame);
        std::puts("Scene replacement, rollback, shared resources, append and empty scenes passed");
    }

    /// @param example Spark demo generated before graphics startup.
    void roundTrip(const std::string& example)
    {
        World2D preview;
        {
            World2D original;
            auto scene = Codec::read(example, Editor::createObjectCatalogue());
            auto created = scene.instantiate(original);
            check(created.size() == 2, "Expected two demo sprites");
            auto& first = dynamic_cast<Sprite&>(*created[0].get());
            first.name = "Edited Spark";
            first.transform.rotation = -45.125;
            first.setZIndex(20);
            original.create<Object2D>({.object = {.name = "Marker"}});
            original.create<Object>({.object = {.name = "Hidden record"}});
            auto& retired = original.create<Sprite>();
            retired.destroy();

            auto text = Codec::write(Scene2D::capture(original));
            auto restored = Codec::read(text, ObjectCatalogue<World2D>::create<Object, Object2D, Sprite>());
            check(restored.count() == 4 && Codec::write(restored) == text, "Mixed scene round trip");
            restored.instantiate(preview);
        }

        const auto snapshot = Scene2D::capture(preview);
        check(snapshot.count() == 4 && snapshot.at(2).typeName() == "Object2D" &&
              snapshot.at(3).typeName() == "Object", "Mixed types and order");
        const auto orange = snapshot.at(0).properties();
        const auto blue = snapshot.at(1).properties();
        const auto& a = *orange.get<Sprite::Options>();
        const auto& b = *blue.get<Sprite::Options>();
        check(a.object.name == "Edited Spark" && b.object.name == "Blue Spark" &&
              a.visual.zIndex == b.visual.zIndex && a.transform.rotation == -45.125,
              "Live edits and equal-depth order");
        check(a.appearance.texture.id() == b.appearance.texture.id() && resources().size() == 1,
              "Expected one shared texture");
        std::puts("Live world to JSON to independent preview passed");
    }
}

/// @param argc Argument count.
/// @param argv Pass --example to print the sample document without initialising SDL.
/// @return Zero on success.
int main(int argc, char** argv)
{
    try
    {
        const auto example = Framework::SceneSerialization::write(
            Editor::SparkDemo::create(1280, 720), {.pretty = true});
        if (argc == 2 && std::string_view(argv[1]) == "--example")
        {
            std::puts(example.c_str());
            return 0;
        }
        fileTypes(example);
        defaults();
        failures();
#ifndef __EMSCRIPTEN__
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
#endif
        if (!SDL_Init(SDL_INIT_VIDEO) || !Graphics::init({.vsync = false}))
            throw std::runtime_error(SDL_GetError());
        roundTrip(example);
        replacement(example);
        Framework::resources().shutdown();
        Graphics::shutdown();
        SDL_Quit();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Scene check failed: %s\n", error.what());
        Framework::resources().shutdown();
        Graphics::shutdown();
        SDL_Quit();
        return 1;
    }
}
