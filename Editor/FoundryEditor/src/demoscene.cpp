#include "DemoScene.h"

#include <ctime>
#include <random>

#include "Core/Geometry3D.h"
#include "Core/Quaternions.h"
#include "Core/Vectors.h"

namespace
{
// NOTE: relative to the working directory. The CMake post-build step copies
// Assets/ next to the executable and sets the debugger's working directory.
const char* TEXTURED_LIT_VS_PATH = "Assets/Shaders/TexturedLit.vs";
const char* TEXTURED_LIT_FS_PATH = "Assets/Shaders/TexturedLit.fs";
const char* WOOD_TEXTURE_PATH = "Assets/Textures/wood.jpg";
const char* METAL_TEXTURE_PATH = "Assets/Textures/metal.png";

constexpr float kPlayerSpeed = 10.0f;
constexpr float kPlayerJumpImpulse = 2500.0f;
constexpr float kKillHeight = -10.0f;
constexpr float kCameraDistance = 10.0f;
constexpr float kCameraSmoothSpeed = 6.0f;
constexpr float kLightGizmoRadius = 0.3f;

float GetRandomColor()
{
    static std::mt19937 gen(static_cast<unsigned int>(std::time(nullptr)));
    std::uniform_real_distribution<float> dis(0.5f, 1.0f);
    return dis(gen);
}
}

DemoScene::DemoScene(IGraphics* graphics, IPhysics* physics)
    : m_graphics(graphics), m_physics(physics)
{
}

// Defined here (not in the header) so the unique_ptr members are destroyed
// where their types are complete, and in a controlled order: gameplay objects
// first, then the debug renderer. The engines are destroyed by the owner
// AFTER this object, exactly like the old main().
DemoScene::~DemoScene()
{
    m_rotatingPlatform.reset();
    m_player.reset();
    m_debugRenderer.reset();
}

bool DemoScene::Fail(const std::string& message)
{
    m_lastError = message;
    return false;
}

bool DemoScene::Build()
{
    m_debugRenderer = std::make_unique<Debugger::DebugRenderer>(m_graphics);

    if (!BuildPlayer())            return false;
    if (!BuildRotatingPlatform())  return false;
    if (!BuildFloorLayout())       return false;
    BuildLighting();
    return true;
}

bool DemoScene::BuildPlayer()
{
    MeshRendererHandle renderer = m_graphics->CreateMeshRenderer(MeshType::M_SPHERE, ShaderType::S_TEXTURE_LIT,
                                                                 m_playerStart, m_playerSize,
                                                                 Vec3(1.f), // Color
                                                                 TEXTURED_LIT_VS_PATH, TEXTURED_LIT_FS_PATH);

    if (m_graphics->LoadTextureToMeshRenderer(METAL_TEXTURE_PATH, renderer) == -1)
        return Fail(std::string("Texture could not be loaded: ") + METAL_TEXTURE_PATH);

    Material material;
    material.ambientStrength = 0.15f;
    material.specularStrength = 0.8f;
    material.shininess = 80.0f;
    m_graphics->SetMeshRendererMaterial(renderer, material);

    RigidbodyHandle body = m_physics->CreateRigidbody(BodyType::B_SPHERE, m_playerStart,
                                                      1.f, 1.f, 0.1f); // mass, friction, restitution
    m_physics->SetRigidbodySphereRadius(body, m_playerSize.y);
    m_physics->SetRigidbodySphereRollingResistance(body, 0.6f);
    m_physics->SetRigidbodyFriction(body, 0.7f);
    m_physics->SetRigidbodyDamping(body, 0.1f);
    m_physics->SetRigidbodyAngularDamping(body, 0.2f);

    m_player = std::make_unique<PlayerObject>(body, renderer, m_physics, m_graphics);
    return true;
}

bool DemoScene::BuildRotatingPlatform()
{
    const Vec3 position = Vec3(0.0f, -2.0f, -80.0f);
    const Vec3 size = Vec3(4.0f, 0.2f, 10.0f);

    m_rotPlatformRenderer = m_graphics->CreateMeshRenderer(MeshType::M_CUBE, ShaderType::S_TEXTURE_LIT,
                                                           position, size,
                                                           Vec3(0.2f), // Color
                                                           TEXTURED_LIT_VS_PATH, TEXTURED_LIT_FS_PATH);

    if (m_graphics->LoadTextureToMeshRenderer(WOOD_TEXTURE_PATH, m_rotPlatformRenderer) == -1)
        return Fail(std::string("Texture could not be loaded: ") + WOOD_TEXTURE_PATH);

    Material material;
    material.ambientStrength = 0.15f;
    material.specularStrength = 0.1f;
    material.shininess = 10.0f;
    m_graphics->SetMeshRendererMaterial(m_rotPlatformRenderer, material);

    RigidbodyHandle body = m_physics->CreateRigidbody(BodyType::B_BOX, position,
                                                      0.0f, 0.9f, 0.0f); // mass, friction, restitution
    m_physics->SetRigidbodyBoxHalfExtents(body, size * 0.5f);

    m_rotatingPlatform = std::make_unique<RotatingPlatform>(body, m_rotPlatformRenderer,
                                                            m_physics, m_graphics, Vec3(-1.0f, 0.0f, 0.0f));
    return true;
}

bool DemoScene::CreatePlatform(Vec3 position, Vec3 size, Quaternion orientation)
{
    MeshRendererHandle renderer = m_graphics->CreateMeshRenderer(MeshType::M_CUBE, ShaderType::S_TEXTURE_LIT,
                                                                 position, size,
                                                                 Vec3(GetRandomColor()), // Color
                                                                 TEXTURED_LIT_VS_PATH, TEXTURED_LIT_FS_PATH);
    m_boxRenderers.push_back(renderer);

    if (m_graphics->LoadTextureToMeshRenderer(WOOD_TEXTURE_PATH, renderer) == -1)
        return Fail(std::string("Texture could not be loaded: ") + WOOD_TEXTURE_PATH);

    const float yTiling = m_graphics->GetMeshRendererScale(renderer).z / 2.0f;
    m_graphics->SetTextureTilingToMeshRenderer(renderer, Vec2(1.0f, yTiling));

    Material material;
    material.ambientStrength = 0.2f;
    material.specularStrength = 0.2f;
    material.shininess = 16.0f;
    m_graphics->SetMeshRendererMaterial(renderer, material);
    m_graphics->SetMeshRendererRotation(renderer, orientation);

    RigidbodyHandle body = m_physics->CreateRigidbody(BodyType::B_BOX, position,
                                                      0.0f, 0.9f, 0.0f); // mass, friction, restitution
    m_physics->SetRigidbodyBoxHalfExtents(body, size * 0.5f);
    m_physics->SetRigidbodyOrientation(body, orientation);
    m_boxVolumes.push_back(body);
    return true;
}

bool DemoScene::BuildFloorLayout()
{
    bool ok = true;

    // Platform 0
    ok &= CreatePlatform(Vec3(0.0f, 0.0f, -10.0f), Vec3(6.0f, 0.2f, 30.0f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));
    // Platform 1
    ok &= CreatePlatform(Vec3(6.0f, 0.0f, -30.0f), Vec3(12.0f, 0.2f, 5.0f), CoreMath::FromEuler(0.0f, 0.0f, 40.0f));
    // Platform 2
    ok &= CreatePlatform(Vec3(-6.0f, 0.0f, -40.0f), Vec3(12.0f, 0.2f, 5.0f), CoreMath::FromEuler(0.0f, 0.0f, -40.0f));
    // Platform 3
    ok &= CreatePlatform(Vec3(0.0f, -2.0f, -60.0f), Vec3(10.0f, 0.2f, 20.0f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));

    // GOAL
    // Platform 4
    ok &= CreatePlatform(Vec3(0.0f, -2.0f, -100.0f), Vec3(30.0f, 0.2f, 20.0f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));
    // Platform 5 (back wall)
    ok &= CreatePlatform(Vec3(0.0f, 1.0f, -110.0f), Vec3(30.0f, 6.0f, 0.2f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));
    // Platform 6 (left wall)
    ok &= CreatePlatform(Vec3(-15.0f, 1.0f, -100.0f), Vec3(0.2f, 6.0f, 20.0f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));
    // Platform 7 (right wall)
    ok &= CreatePlatform(Vec3(15.0f, 1.0f, -100.0f), Vec3(0.2f, 6.0f, 20.0f), CoreMath::FromEuler(0.0f, 0.0f, 0.0f));

    return ok;
}

void DemoScene::BuildLighting()
{
    LightParams dirLight;
    dirLight.type = L_DIRECTIONAL;
    dirLight.color = Vec3(1.f, 1.f, 1.f);
    dirLight.intensity = 0.1f;
    m_graphics->CreateLight(dirLight);

    // Creates the light and remembers its params so DrawDebug() can draw a
    // wireframe sphere at its position, tinted with its own color.
    auto addLight = [this](LightParams params)
    {
        m_graphics->CreateLight(params);
        m_lightGizmos.push_back(params);
    };

    auto spot = [&](Vec3 position, Vec3 color, float cutOff, float outerCutOff)
    {
        LightParams light;
        light.type = L_SPOT;
        light.position = position;
        light.color = color;
        light.intensity = 1.f;
        light.cutOff = cutOff;
        light.outerCutOff = outerCutOff;
        addLight(light);
    };

    auto point = [&](Vec3 position, Vec3 color, float intensity)
    {
        LightParams light;
        light.type = L_POINT;
        light.position = position;
        light.color = color;
        light.intensity = intensity;
        addLight(light);
    };

    // Spot Lights
    spot(Vec3(6.0f, 6.0f, -30.0f),  Vec3(1.f, 1.f, 1.f), 20.f, 24.f);
    spot(Vec3(-6.0f, 6.0f, -40.0f), Vec3(1.f, 1.f, 1.f), 20.f, 24.f);
    // Over the rotating platform
    spot(Vec3(0.0f, 4.0f, -80.0f),  Vec3(1.f, 1.f, 0.0f), 20.f, 30.f);
    spot(Vec3(0.0f, 2.0f, -80.0f),  Vec3(1.f, 1.f, 1.f), 25.f, 28.f);

    // Point Lights
    point(Vec3(-4.0f, 3.0f, 0.0f),   Vec3(0.5f, 0.7f, 0.2f), 1.5f);
    point(Vec3(4.0f, 3.0f, -5.0f),   Vec3(0.7f, 0.5f, 0.2f), 1.5f);
    point(Vec3(-4.0f, 3.0f, -10.0f), Vec3(0.5f, 0.7f, 0.2f), 1.0f);
    point(Vec3(4.0f, 3.0f, -15.0f),  Vec3(0.7f, 0.5f, 0.2f), 1.0f);
    point(Vec3(-4.0f, 1.0f, -54.0f), Vec3(0.1f, 0.1f, 0.9f), 1.5f);
    point(Vec3(4.0f, 1.0f, -66.0f),  Vec3(0.6f, 0.8f, 0.1f), 1.5f);

    // Over GOAL
    point(Vec3(-10.0f, 3.0f, -100.0f), Vec3(0.9f, 0.9f, 0.9f), 3.0f);
    point(Vec3(0.0f, 3.0f, -100.0f),   Vec3(0.8f, 0.8f, 0.1f), 3.0f);
    point(Vec3(10.0f, 3.0f, -100.0f),  Vec3(1.0f, 0.1f, 0.0f), 3.0f);
}

void DemoScene::Update(float frameTime, const InputState& input)
{
    // Toggle debug draw: a press EDGE, so holding T doesn't flicker it.
    if (input.WasPressed(Key::T))
        m_drawDebug = !m_drawDebug;

    // Player movement
    if (input.IsDown(Key::A)) m_player->Move(Vec3(-kPlayerSpeed, 0.0f, 0.0f) * frameTime);
    if (input.IsDown(Key::D)) m_player->Move(Vec3(kPlayerSpeed, 0.0f, 0.0f) * frameTime);
    if (input.IsDown(Key::W)) m_player->Move(Vec3(0.0f, 0.0f, -kPlayerSpeed) * frameTime);
    if (input.IsDown(Key::S)) m_player->Move(Vec3(0.0f, 0.0f, kPlayerSpeed) * frameTime);
    if (input.IsDown(Key::Space)) m_player->Jump(kPlayerJumpImpulse * frameTime);

    m_physics->Update(frameTime);
    m_player->Update(frameTime);
    m_rotatingPlatform->Update(frameTime);

    if (m_player->GetPosition().y < kKillHeight)
        m_player->Reset(m_playerStart);

    // Camera
    m_graphics->CameraFollow(m_player->GetPosition(), kCameraDistance, frameTime, kCameraSmoothSpeed);
    if (input.IsMouseDown(MouseButton::Left))
        m_graphics->CameraOrbit(m_player->GetPosition(), kCameraDistance,
                                input.MouseDeltaX(), input.MouseDeltaY(), frameTime, kCameraSmoothSpeed);
}

void DemoScene::DrawDebug()
{
    if (!m_drawDebug)
        return;

    m_debugRenderer->Clear();

    m_debugRenderer->AddSphere({ m_player->GetPosition(), m_playerSize.x });

    for (const MeshRendererHandle& box : m_boxRenderers)
    {
        m_debugRenderer->AddBox({
            m_graphics->GetMeshRendererPosition(box),
            m_graphics->GetMeshRendererScale(box) * 0.5f,
            CoreMath::ToMat3(m_graphics->GetMeshRendererRotation(box))
        });
    }

    m_debugRenderer->AddBox({
        m_graphics->GetMeshRendererPosition(m_rotPlatformRenderer),
        m_graphics->GetMeshRendererScale(m_rotPlatformRenderer) * 0.5f,
        CoreMath::ToMat3(m_graphics->GetMeshRendererRotation(m_rotPlatformRenderer))
    });

    // Light gizmos: a small wireframe sphere per light, tinted with its color.
    for (const LightParams& light : m_lightGizmos)
        m_debugRenderer->AddColoredSphere({ light.position, kLightGizmoRadius }, light.color);

    m_debugRenderer->DrawDebug(Vec3(1.0f, 0.1f, 0.1f));
}