/**
 * @file
 * @brief World picking, dragging and selection feedback in the composition editor.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Math/Vector2.hpp"
#include "../framework/UI/Viewport2D.hpp"
#include "Selection.hpp"
#include <optional>

/**
 * @brief Show one composition and edit the application's shared selection.
 * @ingroup sandbox
 * The canvas owns the widget. Its world, renderer and selection must outlive it.
 */
class CompositionViewport : public UI::Viewport2D
{
public:
    /// Placement and application services for this view.
    struct Options
    {
        std::string_view name = {}; ///< Optional diagnostic name copied by the widget.
        UI::Size size = {}; ///< Dimensions for fixed axes.
        UI::Positioning position = {}; ///< Position within the parent.
        UI::Sizing sizing = {}; ///< Use UI::stretch() for a full-canvas view.
        std::optional<UI::Theme> theme = {}; ///< Optional theme for this branch.
        UI::FocusPolicy focusPolicy = UI::FocusPolicy::ClickOnly; ///< Click the scene to leave inspector navigation.
        Framework::World2D& world; ///< Borrowed composition.
        Graphics::Renderer2D& renderer; ///< Borrowed scene renderer.
        Selection& selection; ///< Borrowed application selection.
    };

    /**
     * @brief Give the base viewport its layout and scene, retaining the shared selection.
     * @param selected Effective theme supplied by the canvas or parent.
     * @param options Layout requests and borrowed services.
     */
    CompositionViewport(UI::ThemeHandle selected, const Options& options)
        : UI::Viewport2D(std::move(selected), {
              .name = options.name, .size = options.size, .position = options.position,
              .sizing = options.sizing, .focusPolicy = options.focusPolicy,
              .world = options.world, .renderer = options.renderer
          }),
          selection(options.selection) {}

private:
    /// A drag stays with the original hit even if another control changes selection.
    struct Drag
    {
        Framework::ObjectHandle<Framework::Visual2D> target; ///< Non-owning, expires on retirement.
        SDL_FPoint offset; ///< World-space vector from the visual's origin to the initial press.
    };

    /**
     * @brief Select the frontmost visual and capture a left drag. Empty space clears selection.
     * @param event Direct viewport press after the canvas has resolved overlapping widgets.
     */
    void onPointerDown(UI::PointerEvent& event) override
    {
        using namespace Math;
        if (event.pointer.button != SDL_BUTTON_LEFT || drag)
            return;

        event.consume();
        const auto local = event.localPosition();
        const auto hit = hitTestWorld(local);
        selection.select(hit);

        // Selection listeners can retire the object before we start dragging.
        if (auto* visual = hit.get(); visual && event.capturePointer())
            drag = Drag{hit, localToWorld(local) - visual->transform.position};
    }

    /**
     * @brief Follow the pointer even outside the viewport while captured.
     * @param event Canvas motion, including ordinary hover when idle.
     */
    void onPointerMove(UI::PointerEvent& event) override
    {
        if (drag)
            updateDrag(event);
    }

    /**
     * @brief Apply the final left release position before the canvas releases capture.
     * @param event Button release, which can arrive without a preceding move.
     */
    void onPointerUp(UI::PointerEvent& event) override
    {
        if (drag && event.pointer.button == SDL_BUTTON_LEFT)
        {
            updateDrag(event);
            drag.reset();
        }
    }

    /// End an interrupted drag at its last position, for example on focus loss.
    void onPointerCaptureCancelled(UI::InteractionEvent&) override
    {
        drag.reset();
    }

    /**
     * @brief Move the captured visual without rotating the grab offset as the sprite spins.
     * @param event Motion or release during an active drag.
     */
    void updateDrag(UI::PointerEvent& event)
    {
        using namespace Math;
        event.consume();
        if (auto* visual = drag->target.get())
            visual->transform.position = localToWorld(event.localPosition()) - drag->offset;
        else
        {
            drag.reset();
            event.releasePointer();
        }
    }

    /**
     * @brief Outline the selected visual above the scene, inside the viewport clip.
     * @param target SDL renderer already positioned by the base viewport.
     */
    void renderOverlay(SDL_Renderer* target) const override
    {
        const auto* visual = dynamic_cast<const Framework::Visual2D*>(selection.get());
        if (!visual || &visual->world() != &world)
            return;

        // The wider dark stroke keeps the cyan edge legible over bright images.
        constexpr Graphics::Stroke backing{.colour = {8, 15, 24, 215}, .thickness = 4};
        constexpr Graphics::Stroke outline{.colour = {64, 220, 255, 255}, .thickness = 2};
        if (!renderer.drawBounds(*visual, backing, target) || !renderer.drawBounds(*visual, outline, target))
            SDL_Log("Bounds drawing failed: %s", SDL_GetError());
    }

    Selection& selection; ///< Shared with other editor controls, owned by App.
    std::optional<Drag> drag; ///< Active from a captured press until release, cancellation or target loss.
};
