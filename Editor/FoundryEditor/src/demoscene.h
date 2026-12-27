#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Debugger/DebugRenderer.h"
#include "EngineInterfaces/GraphicsPublicData.h"
#include "EngineInterfaces/IGraphics.h"
#include "EngineInterfaces/IPhysics.h"
#include "GameplayObjects/PlayerObject.h"
#include "GameplayObjects/RotatingPlatform.h"
#include "InputState.h"

/// The scene that used to live in App.cpp (floor layout, lights, player,
/// rotating platform), moved here with the same behaviour.
///
/// TEMPORARY: step 2 of the editor replaces this hard-coded setup with a
/// data-driven SceneData + SceneRuntime. Until then it gives the viewport
/// something real to show.
class DemoScene
{
public:
    DemoScene(IGraphics* graphics, IPhysics* physics);
    ~DemoScene();
    DemoScene(const DemoScene&) = delete;
    DemoScene& operator=(const DemoScene&) = delete;

    /// Creates every object. Returns false (and fills LastError()) on failure,
    /// e.g. when a texture can't be found.
    bool Build();
    const std::string& LastError() const { return m_lastError; }

    /// One input + simulation + camera step, in the same order as the old main loop.
    void Update(float frameTime, const InputState& input);

    /// Draws the debug overlay. Call it AFTER IGraphics::Render().
    void DrawDebug();

private:
    bool BuildPlayer();
    bool BuildRotatingPlatform();
    bool BuildFloorLayout();
    void BuildLighting();
    bool CreatePlatform(Vec3 position, Vec3 size, Quaternion orientation);
    bool Fail(const std::string& message);

    IGraphics* m_graphics;
    IPhysics* m_physics;

    std::unique_ptr<Debugger::DebugRenderer> m_debugRenderer;
    std::unique_ptr<PlayerObject> m_player;
    std::unique_ptr<RotatingPlatform> m_rotatingPlatform;

    // Kept so DrawDebug() can outline the boxes and draw the light gizmos.
    MeshRendererHandle m_rotPlatformRenderer{};
    std::vector<MeshRendererHandle> m_boxRenderers;
    std::vector<RigidbodyHandle> m_boxVolumes;
    std::vector<LightParams> m_lightGizmos;

    Vec3 m_playerStart = Vec3(0.0f, 10.0f, 0.0f);
    Vec3 m_playerSize = Vec3(0.5f);
    bool m_drawDebug = true;
    std::string m_lastError;
};