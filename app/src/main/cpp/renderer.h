#pragma once

#include "game_engine.h"
#include "mesh_builder.h"
#include "shader_program.h"
#include <GLES3/gl3.h>
#include <vector>

namespace hz {

// Projected 2D screen-space label sent to Kotlin Canvas HUD for crisp HD typography on 3D objects
struct ScreenLabel {
    float normX = 0.0f; // 0..1
    float normY = 0.0f; // 0..1 (top-down)
    float scale = 1.0f;
    int kind = 0;       // 0=gate+, 1=gate-, 2=crate, 3=floatDmg, 4=floatCrit, 5=floatGate+, 6=floatGate-, 7=floatMerge, 8=floatWeapon
    int param1 = 0;     // op or crate type or number
    int param2 = 0;     // value or hp pct
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    void onSurfaceCreated();
    void onSurfaceChanged(int width, int height);
    void render(const GameEngine& engine, float dt);

    const std::vector<ScreenLabel>& screenLabels() const { return screenLabels_; }

private:
    int width_ = 1080;
    int height_ = 1920;
    bool initialized_ = false;

    // Smoothed camera state
    Vec3 camPos_ = {0.0f, 15.0f, -12.0f};
    Vec3 camTarget_ = {0.0f, 0.8f, 11.0f};
    Mat4 lastViewProj_ = Mat4::identity();

    // Shaders
    ShaderProgram shEntity_;
    ShaderProgram shRoad_;
    ShaderProgram shGateField_;
    ShaderProgram shParticle_;
    ShaderProgram shSky_;
    ShaderProgram shShadow_;

    // Meshes
    GpuMesh enemyLod0_[static_cast<int>(EnemyType::COUNT)];
    GpuMesh enemyLod1_[static_cast<int>(EnemyType::COUNT)];
    GpuMesh squadMeshes_[4];
    GpuMesh vehicleHull_[4];
    GpuMesh vehicleTurret_[4];
    GpuMesh meshBarrel_;
    GpuMesh meshCrate_;
    GpuMesh meshTurretBase_;
    GpuMesh meshTurretHead_;
    GpuMesh meshDrone_;
    GpuMesh meshBarricade_;
    GpuMesh meshWreck_;
    GpuMesh meshLamp_;
    GpuMesh meshGateFrame_;
    GpuMesh meshQuadXZ_;
    GpuMesh meshProjectile_;

    // Dynamic streaming GPU buffers (grow automatically with ZERO artificial cap!)
    GLuint instanceVbo_ = 0;
    size_t instanceVboCap_ = 0;

    GLuint roadVao_ = 0, roadVbo_ = 0;
    GLuint gateQuadVao_ = 0, gateQuadVbo_ = 0;
    GLuint particleVao_ = 0, particleVbo_ = 0;
    GLuint lineVao_ = 0, lineVbo_ = 0;
    GLuint skyVao_ = 0;

    // Reusable CPU staging vectors (zero per-frame allocations once warmed up)
    std::vector<InstanceData> enemyBucketsLod0_[static_cast<int>(EnemyType::COUNT)];
    std::vector<InstanceData> enemyBucketsLod1_[static_cast<int>(EnemyType::COUNT)];
    std::vector<InstanceData> squadBuckets_[4];
    std::vector<InstanceData> scratchInst_;
    std::vector<Vec4> shadowInst_;
    std::vector<ScreenLabel> screenLabels_;

    struct ParticleVertex {
        float x, y, z;
        float r, g, b, a;
        float size;
    };
    std::vector<ParticleVertex> pAlphaVerts_;
    std::vector<ParticleVertex> pAddVerts_;
    std::vector<ParticleVertex> lineVerts_;

    void ensureInstanceCapacity(size_t count);
    void drawInstancedMesh(const GpuMesh& mesh, const std::vector<InstanceData>& inst,
                           int articulate, const Vec3& tint = {1.0f, 1.0f, 1.0f});
    void drawShadows(const std::vector<Vec4>& shadows);
    void drawGateFields(const GameEngine& engine);
    void drawOrbitalBeamAndShield(const GameEngine& engine);
    void drawParticlesAndLightning(const GameEngine& engine);
    void buildScreenLabels(const GameEngine& engine);
    bool projectToScreen(const Vec3& world, float& outX, float& outY, float& outDepth) const;
    void destroyResources();
};

} // namespace hz
