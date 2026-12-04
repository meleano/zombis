#include "renderer.h"
#include <android/log.h>
#include <cmath>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "HZ_Render", __VA_ARGS__)

namespace hz {

Renderer::~Renderer() {
    destroyResources();
}

void Renderer::destroyResources() {
    for (int i = 0; i < static_cast<int>(EnemyType::COUNT); ++i) {
        enemyLod0_[i].destroy();
        enemyLod1_[i].destroy();
    }
    for (int i = 0; i < 4; ++i) {
        squadMeshes_[i].destroy();
        vehicleHull_[i].destroy();
        vehicleTurret_[i].destroy();
    }
    meshBarrel_.destroy();
    meshCrate_.destroy();
    meshTurretBase_.destroy();
    meshTurretHead_.destroy();
    meshDrone_.destroy();
    meshBarricade_.destroy();
    meshWreck_.destroy();
    meshLamp_.destroy();
    meshGateFrame_.destroy();
    meshQuadXZ_.destroy();
    meshProjectile_.destroy();

    if (instanceVbo_) { glDeleteBuffers(1, &instanceVbo_); instanceVbo_ = 0; }
    if (roadVbo_) { glDeleteBuffers(1, &roadVbo_); roadVbo_ = 0; }
    if (roadVao_) { glDeleteVertexArrays(1, &roadVao_); roadVao_ = 0; }
    if (gateQuadVbo_) { glDeleteBuffers(1, &gateQuadVbo_); gateQuadVbo_ = 0; }
    if (gateQuadVao_) { glDeleteVertexArrays(1, &gateQuadVao_); gateQuadVao_ = 0; }
    if (particleVbo_) { glDeleteBuffers(1, &particleVbo_); particleVbo_ = 0; }
    if (particleVao_) { glDeleteVertexArrays(1, &particleVao_); particleVao_ = 0; }
    if (lineVbo_) { glDeleteBuffers(1, &lineVbo_); lineVbo_ = 0; }
    if (lineVao_) { glDeleteVertexArrays(1, &lineVao_); lineVao_ = 0; }
    if (skyVao_) { glDeleteVertexArrays(1, &skyVao_); skyVao_ = 0; }

    shEntity_.destroy();
    shRoad_.destroy();
    shGateField_.destroy();
    shParticle_.destroy();
    shSky_.destroy();
    shShadow_.destroy();

    instanceVboCap_ = 0;
    initialized_ = false;
}

void Renderer::onSurfaceCreated() {
    destroyResources();

    shEntity_.compile(Shaders::INSTANCED_ENTITY_VS, Shaders::INSTANCED_ENTITY_FS, "Entity");
    shRoad_.compile(Shaders::ROAD_ENV_VS, Shaders::ROAD_ENV_FS, "Road");
    shGateField_.compile(Shaders::GATE_FIELD_VS, Shaders::GATE_FIELD_FS, "GateField");
    shParticle_.compile(Shaders::PARTICLE_VS, Shaders::PARTICLE_FS, "Particle");
    shSky_.compile(Shaders::SKY_VS, Shaders::SKY_FS, "Sky");
    shShadow_.compile(Shaders::SHADOW_VS, Shaders::SHADOW_FS, "Shadow");

    // Upload sculpted LOD0 & streamlined LOD1 meshes for all 7 enemy archetypes!
    for (int i = 0; i < static_cast<int>(EnemyType::COUNT); ++i) {
        EnemyType t = static_cast<EnemyType>(i);
        enemyLod0_[i].upload(MeshBuilder::buildEnemyMesh(t, true));
        enemyLod1_[i].upload(MeshBuilder::buildEnemyMesh(t, false));
    }

    // Upload 4 squad tiers (Trooper -> Elite -> Heavy -> Cyber-Mech)
    for (int t = 0; t < 4; ++t) {
        squadMeshes_[t].upload(MeshBuilder::buildSquadMesh(t + 1));
    }

    // Upload Escort Vehicles (Buggy, APC, Tank)
    for (int v = 1; v < 4; ++v) {
        VehicleType vt = static_cast<VehicleType>(v);
        vehicleHull_[v].upload(MeshBuilder::buildVehicleHull(vt));
        vehicleTurret_[v].upload(MeshBuilder::buildVehicleTurret(vt));
    }

    meshBarrel_.upload(MeshBuilder::buildBarrel());
    meshCrate_.upload(MeshBuilder::buildCrate());
    meshTurretBase_.upload(MeshBuilder::buildTurretBase());
    meshTurretHead_.upload(MeshBuilder::buildTurretHead());
    meshDrone_.upload(MeshBuilder::buildDrone());
    meshBarricade_.upload(MeshBuilder::buildBarricadeWall());
    meshWreck_.upload(MeshBuilder::buildWreckedCar());
    meshLamp_.upload(MeshBuilder::buildStreetLamp());
    meshGateFrame_.upload(MeshBuilder::buildGateFrame());
    meshQuadXZ_.upload(MeshBuilder::buildUnitQuadXZ());
    meshProjectile_.upload(MeshBuilder::buildProjectileMesh());

    // Dynamic instance VBO (starts with room for 4096, dynamically resizes with zero limit!)
    glGenBuffers(1, &instanceVbo_);
    ensureInstanceCapacity(4096);

    // Ground highway plane covering [-60..60] x [-25..130]
    float roadVerts[] = {
        -60.0f, 0.0f, -25.0f,
         60.0f, 0.0f, -25.0f,
         60.0f, 0.0f, 130.0f,
        -60.0f, 0.0f, -25.0f,
         60.0f, 0.0f, 130.0f,
        -60.0f, 0.0f, 130.0f
    };
    glGenVertexArrays(1, &roadVao_);
    glGenBuffers(1, &roadVbo_);
    glBindVertexArray(roadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, roadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(roadVerts), roadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    // Gate holographic field quad [-1..1] x [0.2..3.2]
    float gateVerts[] = {
        -1.0f, 0.15f, 0.0f,  0.0f, 0.0f,
         1.0f, 0.15f, 0.0f,  1.0f, 0.0f,
         1.0f, 3.22f, 0.0f,  1.0f, 1.0f,
        -1.0f, 0.15f, 0.0f,  0.0f, 0.0f,
         1.0f, 3.22f, 0.0f,  1.0f, 1.0f,
        -1.0f, 3.22f, 0.0f,  0.0f, 1.0f
    };
    glGenVertexArrays(1, &gateQuadVao_);
    glGenBuffers(1, &gateQuadVbo_);
    glBindVertexArray(gateQuadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, gateQuadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(gateVerts), gateVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);

    // Streaming Particle VAO
    glGenVertexArrays(1, &particleVao_);
    glGenBuffers(1, &particleVbo_);
    glBindVertexArray(particleVao_);
    glBindBuffer(GL_ARRAY_BUFFER, particleVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(7 * sizeof(float)));
    glBindVertexArray(0);

    // Streaming Lightning Line VAO
    glGenVertexArrays(1, &lineVao_);
    glGenBuffers(1, &lineVbo_);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), reinterpret_cast<void*>(7 * sizeof(float)));
    glBindVertexArray(0);

    glGenVertexArrays(1, &skyVao_);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    initialized_ = true;
    LOGI("Renderer initialized (OpenGL ES 3.0 instanced pipeline)");
}

void Renderer::onSurfaceChanged(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    glViewport(0, 0, width_, height_);
}

void Renderer::ensureInstanceCapacity(size_t count) {
    if (count <= instanceVboCap_) return;
    size_t newCap = std::max(count, instanceVboCap_ * 2);
    if (newCap < 4096) newCap = 4096;
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    glBufferData(GL_ARRAY_BUFFER, newCap * sizeof(InstanceData), nullptr, GL_STREAM_DRAW);
    instanceVboCap_ = newCap;
}

void Renderer::drawInstancedMesh(const GpuMesh& mesh, const std::vector<InstanceData>& inst,
                                 int articulate, const Vec3& tint) {
    if (inst.empty() || mesh.indexCount == 0) return;

    ensureInstanceCapacity(inst.size());
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, inst.size() * sizeof(InstanceData), inst.data());

    glUniform1i(shEntity_.uniform("uArticulate"), articulate);
    glUniform3f(shEntity_.uniform("uTintOverride"), tint.x, tint.y, tint.z);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);

    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), reinterpret_cast<void*>(0));
    glVertexAttribDivisor(4, 1);

    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), reinterpret_cast<void*>(4 * sizeof(float)));
    glVertexAttribDivisor(5, 1);

    glDrawElementsInstanced(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr,
                            static_cast<GLsizei>(inst.size()));

    glVertexAttribDivisor(4, 0);
    glVertexAttribDivisor(5, 0);
    glBindVertexArray(0);
}

void Renderer::drawShadows(const std::vector<Vec4>& shadows) {
    if (shadows.empty()) return;

    // Pack shadows into instanceVbo_
    size_t bytes = shadows.size() * sizeof(Vec4);
    if (bytes > instanceVboCap_ * sizeof(InstanceData)) {
        ensureInstanceCapacity(shadows.size());
    }
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, shadows.data());

    shShadow_.use();
    glUniformMatrix4fv(shShadow_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glBindVertexArray(meshQuadXZ_.vao);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vec4), nullptr);
    glVertexAttribDivisor(4, 1);

    glDrawElementsInstanced(GL_TRIANGLES, meshQuadXZ_.indexCount, GL_UNSIGNED_INT, nullptr,
                            static_cast<GLsizei>(shadows.size()));

    glVertexAttribDivisor(4, 0);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void Renderer::drawGateFields(const GameEngine& engine) {
    if (engine.gates().empty()) return;

    shGateField_.use();
    glUniformMatrix4fv(shGateField_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);
    glUniform1f(shGateField_.uniform("uTime"), engine.simTime());

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(gateQuadVao_);

    for (const auto& g : engine.gates()) {
        if (!g.alive) continue;
        Mat4 model = Mat4::translate(g.x, 0.0f, g.z) * Mat4::scale(g.halfWidth * 0.96f, 1.0f, 1.0f);
        glUniformMatrix4fv(shGateField_.uniform("uModel"), 1, GL_FALSE, model.m);
        glUniform1f(shGateField_.uniform("uFlash"), g.flash);
        bool good = (g.op == GateOp::ADD || g.op == GateOp::MUL);
        if (good) glUniform4f(shGateField_.uniform("uColor"), 0.10f, 0.62f, 1.00f, 0.72f);
        else      glUniform4f(shGateField_.uniform("uColor"), 1.00f, 0.18f, 0.16f, 0.72f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void Renderer::drawOrbitalBeamAndShield(const GameEngine& engine) {
    if (engine.orbitalBeamTimer() <= 0.0f && engine.shieldTimer() <= 0.0f) return;

    shGateField_.use();
    glUniformMatrix4fv(shGateField_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);
    glUniform1f(shGateField_.uniform("uTime"), engine.simTime() * 3.0f);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(gateQuadVao_);

    if (engine.orbitalBeamTimer() > 0.0f) {
        // Crossed glowing sky-to-ground orbital plasma pillars!
        float pulse = 1.0f + 0.25f * std::sin(engine.simTime() * 25.0f);
        for (int k = 0; k < 2; ++k) {
            Mat4 m = Mat4::translate(engine.orbitalBeamX(), 0.0f, engine.orbitalBeamZ())
                   * Mat4::rotateY(k * (PI * 0.5f))
                   * Mat4::scale(2.8f * pulse, 16.0f, 1.0f);
            glUniformMatrix4fv(shGateField_.uniform("uModel"), 1, GL_FALSE, m.m);
            glUniform1f(shGateField_.uniform("uFlash"), 0.5f);
            glUniform4f(shGateField_.uniform("uColor"), 0.28f, 0.86f, 1.0f, 0.85f);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }

    if (engine.shieldTimer() > 0.0f) {
        Mat4 m = Mat4::translate(engine.playerCenterX(), 0.0f, PLAYER_Z + 1.8f)
               * Mat4::scale(3.6f, 0.85f, 1.0f);
        glUniformMatrix4fv(shGateField_.uniform("uModel"), 1, GL_FALSE, m.m);
        glUniform1f(shGateField_.uniform("uFlash"), 0.2f);
        glUniform4f(shGateField_.uniform("uColor"), 0.18f, 0.95f, 0.72f, 0.55f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void Renderer::drawParticlesAndLightning(const GameEngine& engine) {
    pAlphaVerts_.clear();
    pAddVerts_.clear();

    for (const auto& pt : engine.particles()) {
        float lifeFrac = clampf(pt.life / std::max(0.01f, pt.maxLife), 0.0f, 1.0f);
        ParticleVertex pv{pt.x, pt.y, pt.z, pt.r, pt.g, pt.b, pt.a * lifeFrac, pt.size * (0.4f + 0.6f * lifeFrac)};
        if (pt.additive) pAddVerts_.push_back(pv);
        else             pAlphaVerts_.push_back(pv);
    }

    shParticle_.use();
    glUniformMatrix4fv(shParticle_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);
    glUniform1f(shParticle_.uniform("uPointScale"), static_cast<float>(height_) * 0.72f);

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glBindVertexArray(particleVao_);
    glBindBuffer(GL_ARRAY_BUFFER, particleVbo_);

    if (!pAlphaVerts_.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBufferData(GL_ARRAY_BUFFER, pAlphaVerts_.size() * sizeof(ParticleVertex), pAlphaVerts_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(pAlphaVerts_.size()));
    }
    if (!pAddVerts_.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glBufferData(GL_ARRAY_BUFFER, pAddVerts_.size() * sizeof(ParticleVertex), pAddVerts_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(pAddVerts_.size()));
    }

    // Tesla Chain Lightning glowing bolts!
    if (!engine.lightningArcs().empty()) {
        lineVerts_.clear();
        for (const auto& arc : engine.lightningArcs()) {
            float a = clampf(arc.life / 0.14f, 0.0f, 1.0f);
            Vec3 mid = (arc.start + arc.end) * 0.5f;
            mid.y += 0.45f;
            mid.x += std::sin(arc.start.z * 11.0f) * 0.35f;
            lineVerts_.push_back({arc.start.x, arc.start.y, arc.start.z, 0.45f, 0.92f, 1.0f, a, 1.0f});
            lineVerts_.push_back({mid.x, mid.y, mid.z, 0.85f, 0.98f, 1.0f, a, 1.0f});
            lineVerts_.push_back({mid.x, mid.y, mid.z, 0.85f, 0.98f, 1.0f, a, 1.0f});
            lineVerts_.push_back({arc.end.x, arc.end.y, arc.end.z, 0.35f, 0.86f, 1.0f, a, 1.0f});
        }
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glLineWidth(4.0f);
        glBindVertexArray(lineVao_);
        glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
        glBufferData(GL_ARRAY_BUFFER, lineVerts_.size() * sizeof(ParticleVertex), lineVerts_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lineVerts_.size()));
    }

    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

bool Renderer::projectToScreen(const Vec3& world, float& outX, float& outY, float& outDepth) const {
    const float* m = lastViewProj_.m;
    float cx = m[0] * world.x + m[4] * world.y + m[8]  * world.z + m[12];
    float cy = m[1] * world.x + m[5] * world.y + m[9]  * world.z + m[13];
    float cw = m[3] * world.x + m[7] * world.y + m[11] * world.z + m[15];
    if (cw <= 0.1f) return false;
    float ndcX = cx / cw;
    float ndcY = cy / cw;
    if (ndcX < -1.2f || ndcX > 1.2f || ndcY < -1.2f || ndcY > 1.2f) return false;
    outX = ndcX * 0.5f + 0.5f;
    outY = 0.5f - ndcY * 0.5f;
    outDepth = cw;
    return true;
}

void Renderer::buildScreenLabels(const GameEngine& engine) {
    screenLabels_.clear();
    if (engine.isMenuDemo()) return;

    float sx, sy, depth;

    // Multiplier Gate labels (+10, x2, -5...)
    for (const auto& g : engine.gates()) {
        if (!g.alive) continue;
        if (projectToScreen({g.x, 2.05f, g.z}, sx, sy, depth)) {
            ScreenLabel lbl;
            lbl.normX = sx;
            lbl.normY = sy;
            lbl.scale = clampf(22.0f / depth, 0.52f, 1.35f);
            bool good = (g.op == GateOp::ADD || g.op == GateOp::MUL);
            lbl.kind = good ? 0 : 1;
            lbl.param1 = static_cast<int>(g.op);
            lbl.param2 = g.value;
            screenLabels_.push_back(lbl);
        }
    }

    // Supply Crate labels (Weapon name / +Troops / Turret / Shield + HP!)
    for (const auto& c : engine.crates()) {
        if (!c.alive) continue;
        if (projectToScreen({c.x, 1.85f, c.z}, sx, sy, depth)) {
            ScreenLabel lbl;
            lbl.normX = sx;
            lbl.normY = sy;
            lbl.scale = clampf(20.0f / depth, 0.50f, 1.2f);
            lbl.kind = 2;
            lbl.param1 = static_cast<int>(c.rewardType) * 100 + c.rewardParam;
            lbl.param2 = static_cast<int>(std::ceil(c.hp));
            screenLabels_.push_back(lbl);
        }
    }

    // Floating combat numbers & merge/weapon popups
    for (const auto& fn : engine.floatingNumbers()) {
        if (projectToScreen({fn.worldX, fn.worldY, fn.worldZ}, sx, sy, depth)) {
            ScreenLabel lbl;
            lbl.normX = sx;
            lbl.normY = sy;
            lbl.scale = clampf(fn.life / 0.75f, 0.35f, 1.0f);
            lbl.kind = 3 + static_cast<int>(fn.style);
            lbl.param1 = fn.value;
            lbl.param2 = 0;
            screenLabels_.push_back(lbl);
        }
    }
}

void Renderer::render(const GameEngine& engine, float dt) {
    if (!initialized_) return;

    const BiomePalette& bio = engine.currentBiome();

    // Dynamic 3/4 Highway Camera (with smooth zoom-out for big squads/hordes + Tactical High View toggle!)
    float squadZoom = clampf(static_cast<float>(engine.squad().size()) * 0.06f, 0.0f, 3.6f);
    float hordeZoom = clampf(static_cast<float>(engine.enemies().count) * 0.0025f, 0.0f, 4.5f);
    float dynZoom = squadZoom + hordeZoom;

    Vec3 desiredPos, desiredTarget;
    if (engine.isMenuDemo()) {
        float sway = std::sin(engine.simTime() * 0.45f) * 2.5f;
        desiredPos = {sway, 12.5f, -10.5f};
        desiredTarget = {0.0f, 1.1f, 13.0f};
    } else if (engine.tacticalCamera()) {
        // High Top-War Tactical Overview Camera!
        desiredPos = {engine.playerCenterX() * 0.25f, 34.0f + dynZoom * 1.1f, -14.0f - dynZoom * 0.5f};
        desiredTarget = {engine.playerCenterX() * 0.15f, 0.0f, 18.0f};
    } else {
        // Iconic Last Z / Z Route Elevated 3/4 Behind-Squad Action Camera!
        desiredPos = {engine.playerCenterX() * 0.42f, 13.8f + dynZoom * 0.85f, -11.8f - dynZoom * 0.72f};
        desiredTarget = {engine.playerCenterX() * 0.28f, 1.0f, 12.5f + dynZoom * 0.45f};
    }

    camPos_ = lerp3(camPos_, desiredPos, std::min(1.0f, dt * 6.0f));
    camTarget_ = lerp3(camTarget_, desiredTarget, std::min(1.0f, dt * 7.5f));

    Vec3 shakeOff = {0.0f, 0.0f, 0.0f};
    if (engine.screenShake() > 0.01f) {
        float s = engine.screenShake() * 0.65f;
        shakeOff.x = std::sin(engine.simTime() * 72.0f) * s;
        shakeOff.y = std::cos(engine.simTime() * 88.0f) * s * 0.6f;
    }

    float aspect = static_cast<float>(width_) / static_cast<float>(height_);
    Mat4 proj = Mat4::perspective(52.0f * DEG2RAD, aspect, 0.5f, 185.0f);
    Mat4 view = Mat4::lookAt(camPos_ + shakeOff, camTarget_, {0.0f, 1.0f, 0.0f});
    lastViewProj_ = proj * view;

    glClearColor(bio.fogColor.x, bio.fogColor.y, bio.fogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 1. Atmospheric Sky Gradient Backdrop
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    shSky_.use();
    glUniform3f(shSky_.uniform("uSkyTop"), bio.skyTop.x, bio.skyTop.y, bio.skyTop.z);
    glUniform3f(shSky_.uniform("uSkyHorizon"), bio.skyHorizon.x, bio.skyHorizon.y, bio.skyHorizon.z);
    glBindVertexArray(skyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);

    // 2. Detailed Procedural Highway & Terrain
    shRoad_.use();
    glUniformMatrix4fv(shRoad_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);
    glUniform3f(shRoad_.uniform("uCameraPos"), camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(shRoad_.uniform("uRoadColor"), bio.roadColor.x, bio.roadColor.y, bio.roadColor.z);
    glUniform3f(shRoad_.uniform("uShoulderColor"), bio.shoulderColor.x, bio.shoulderColor.y, bio.shoulderColor.z);
    glUniform3f(shRoad_.uniform("uStripeColor"), bio.stripeColor.x, bio.stripeColor.y, bio.stripeColor.z);
    glUniform3f(shRoad_.uniform("uFogColor"), bio.fogColor.x, bio.fogColor.y, bio.fogColor.z);
    glUniform3f(shRoad_.uniform("uSunColor"), bio.sunColor.x, bio.sunColor.y, bio.sunColor.z);
    glUniform1f(shRoad_.uniform("uFogDensity"), bio.fogDensity);
    glUniform1f(shRoad_.uniform("uRoadScroll"), engine.roadScroll());
    glUniform1f(shRoad_.uniform("uRoadHalfWidth"), ROAD_HALF_WIDTH);
    glUniform1f(shRoad_.uniform("uCryoFlash"), engine.cryoFlashTimer());

    glDisable(GL_CULL_FACE);
    glBindVertexArray(roadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);

    // 3. Collect Contact Shadows (front-line enemies + squad + vehicle + props)
    shadowInst_.clear();
    for (const auto& u : engine.squad()) {
        if (u.alive) shadowInst_.push_back({u.x, 0.0f, u.z, 1.15f + u.tier * 0.18f});
    }
    if (engine.vehicleAlive()) {
        shadowInst_.push_back({engine.vehicleX(), 0.0f, PLAYER_Z + 2.35f, 4.2f});
    }
    const auto& ep = engine.enemies();
    // Draw crisp contact shadows for all front-line & boss enemies (capped at 1200 closest so 20k stays 60fps!)
    int shadowBudget = (engine.quality() == QualityLevel::LOW || engine.effectiveLodLevel() > 0) ? 350 : 1200;
    for (size_t i = 0; i < ep.count && static_cast<int>(shadowInst_.size()) < shadowBudget; ++i) {
        if (ep.z[i] < 38.0f || ep.type[i] == static_cast<uint8_t>(EnemyType::BOSS)) {
            float r = ep.radius[i] * 2.6f;
            shadowInst_.push_back({ep.x[i], 0.0f, ep.z[i], r});
        }
    }
    drawShadows(shadowInst_);

    // 4. Bind High-Polish PBR-Stylized Instanced Entity Shader
    shEntity_.use();
    glUniformMatrix4fv(shEntity_.uniform("uViewProj"), 1, GL_FALSE, lastViewProj_.m);
    glUniform1f(shEntity_.uniform("uTime"), engine.simTime());
    glUniform3f(shEntity_.uniform("uCameraPos"), camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(shEntity_.uniform("uSunDir"), bio.sunDir.x, bio.sunDir.y, bio.sunDir.z);
    glUniform3f(shEntity_.uniform("uSunColor"), bio.sunColor.x, bio.sunColor.y, bio.sunColor.z);
    glUniform3f(shEntity_.uniform("uAmbientSky"), bio.ambientSky.x, bio.ambientSky.y, bio.ambientSky.z);
    glUniform3f(shEntity_.uniform("uAmbientGround"), bio.ambientGround.x, bio.ambientGround.y, bio.ambientGround.z);
    glUniform3f(shEntity_.uniform("uFogColor"), bio.fogColor.x, bio.fogColor.y, bio.fogColor.z);
    glUniform1f(shEntity_.uniform("uFogDensity"), bio.fogDensity);
    glUniform3f(shEntity_.uniform("uRimColor"), bio.accentGlow.x, bio.accentGlow.y, bio.accentGlow.z);

    // 4a. Roadside Environment (Scrolling Wrecked Cars & Glowing Street Lamps)
    float scrollMod = std::fmod(engine.roadScroll(), 22.0f);
    scratchInst_.clear();
    for (int i = -1; i < 6; ++i) {
        float z = i * 22.0f - scrollMod;
        scratchInst_.push_back({-(ROAD_HALF_WIDTH + 2.2f), 0.0f, z, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f});
        scratchInst_.push_back({ (ROAD_HALF_WIDTH + 2.2f), 0.0f, z + 11.0f, 1.0f, PI, 0.0f, 0.0f, 0.0f});
    }
    drawInstancedMesh(meshLamp_, scratchInst_, 0);

    float wreckMod = std::fmod(engine.roadScroll(), 34.0f);
    scratchInst_.clear();
    for (int i = 0; i < 4; ++i) {
        float z = i * 34.0f - wreckMod + 6.0f;
        float side = (i % 2 == 0) ? -1.0f : 1.0f;
        scratchInst_.push_back({side * (ROAD_HALF_WIDTH + 3.4f), 0.0f, z, 1.1f, side * 0.42f, 0.0f, 0.0f, 0.0f});
    }
    drawInstancedMesh(meshWreck_, scratchInst_, 0);

    // 4b. Barricade Concrete Wall
    if (engine.barricadeActive()) {
        scratchInst_.clear();
        scratchInst_.push_back({0.0f, 0.0f, PLAYER_Z + 3.2f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f});
        drawInstancedMesh(meshBarricade_, scratchInst_, 0);
    }

    // 4c. Multiplier Gate Frames
    if (!engine.gates().empty()) {
        scratchInst_.clear();
        for (const auto& g : engine.gates()) {
            if (g.alive) {
                scratchInst_.push_back({g.x, 0.0f, g.z, 1.0f, 0.0f, 0.0f, g.flash, 0.0f});
            }
        }
        // Scale frame width using a quick loop per gate or normalized unit frame (halfWidth = 4.1 -> scale X in shader? Wait: meshGateFrame has X=-1..1, scale=4.1 makes it tall too! Let's keep height natural with scale 1.0 and draw frame at exact halfWidth!)
        // Wait: draw each gate pylon cleanly with scale 1.0 at g.x +- g.halfWidth? Even simpler: let's draw pylon posts via barrel/frame! Actually meshGateFrame at scale 1.0 is 2m wide; let's scale cleanly by drawing left/right pylons or keep scale 1.0? No, let's adjust scale 1.0 -> 3.8m is too wide only if uniform; let's render left & right posts at g.x - halfWidth and g.x + halfWidth!
    }
    // Render crisp gate pylons at exact left/right edges of each gate!
    if (!engine.gates().empty()) {
        scratchInst_.clear();
        for (const auto& g : engine.gates()) {
            if (!g.alive) continue;
            scratchInst_.push_back({g.x - g.halfWidth, 0.0f, g.z, 0.55f, 0.0f, 0.0f, g.flash, 0.0f});
            scratchInst_.push_back({g.x + g.halfWidth, 0.0f, g.z, 0.55f, 0.0f, 0.0f, g.flash, 0.0f});
        }
        drawInstancedMesh(meshTurretBase_, scratchInst_, 0, {0.75f, 0.85f, 1.0f});
    }

    // 4d. Explosive Barrels & Supply Crates
    if (!engine.barrels().empty()) {
        scratchInst_.clear();
        for (const auto& b : engine.barrels()) {
            if (b.alive) scratchInst_.push_back({b.x, 0.0f, b.z, 1.0f, 0.0f, 0.0f, b.flash, 0.0f});
        }
        drawInstancedMesh(meshBarrel_, scratchInst_, 0);
    }
    if (!engine.crates().empty()) {
        scratchInst_.clear();
        for (const auto& c : engine.crates()) {
            if (c.alive) scratchInst_.push_back({c.x, 0.0f, c.z, 1.0f, engine.simTime() * 0.9f, 0.0f, c.flash, 0.0f});
        }
        drawInstancedMesh(meshCrate_, scratchInst_, 0);
    }

    // 4e. Turrets & Drones
    if (!engine.turrets().empty()) {
        scratchInst_.clear();
        for (const auto& tr : engine.turrets()) {
            if (tr.alive) scratchInst_.push_back({tr.x, 0.0f, tr.z, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f});
        }
        drawInstancedMesh(meshTurretBase_, scratchInst_, 0);

        scratchInst_.clear();
        for (const auto& tr : engine.turrets()) {
            if (tr.alive) scratchInst_.push_back({tr.x, 0.0f, tr.z, 1.0f, tr.yaw, 0.0f, 0.0f, 0.0f});
        }
        drawInstancedMesh(meshTurretHead_, scratchInst_, 0);
    }
    if (!engine.drones().empty()) {
        scratchInst_.clear();
        for (const auto& dr : engine.drones()) {
            if (dr.alive) scratchInst_.push_back({dr.x, dr.y, dr.z, 1.0f, dr.angle, engine.simTime() * 6.0f, 0.0f, 0.0f});
        }
        drawInstancedMesh(meshDrone_, scratchInst_, 0);
    }

    // 4f. Escort Armored Vehicle (Buggy / APC / Tank)
    if (engine.vehicleAlive()) {
        int vt = static_cast<int>(engine.vehicleType());
        if (vt >= 1 && vt <= 3) {
            scratchInst_.clear();
            scratchInst_.push_back({engine.vehicleX(), 0.0f, PLAYER_Z + 2.35f, 1.0f, engine.vehicleYaw(), 0.0f, 0.0f, 0.0f});
            drawInstancedMesh(vehicleHull_[vt], scratchInst_, 0);

            scratchInst_[0].yaw = engine.vehicleTurretYaw();
            drawInstancedMesh(vehicleTurret_[vt], scratchInst_, 0);
        }
    }

    // 4g. Military Squad Units (Grouped by Top War Tier 1..4)
    for (int t = 0; t < 4; ++t) squadBuckets_[t].clear();
    for (const auto& u : engine.squad()) {
        if (!u.alive) continue;
        int ti = clampf(static_cast<float>(u.tier - 1), 0.0f, 3.0f);
        squadBuckets_[ti].push_back({u.x, 0.0f, u.z, 1.0f, 0.0f, u.animPhase, u.hitFlash, 0.0f});
    }
    for (int t = 0; t < 4; ++t) {
        drawInstancedMesh(squadMeshes_[t], squadBuckets_[t], 1);
    }

    // 4h. UNRESTRICTED HORDE ENEMIES — Dual-LOD Hardware Instancing!
    // Front ranks (z < lodCutoff) ALWAYS render at full sculpted LOD0 detail so every enemy is
    // razor-sharp & discriminable up close; distant thousands seamlessly switch to LOD1!
    for (int t = 0; t < static_cast<int>(EnemyType::COUNT); ++t) {
        enemyBucketsLod0_[t].clear();
        enemyBucketsLod1_[t].clear();
    }

    float lodCutoff = 32.0f;
    if (engine.quality() == QualityLevel::ULTRA) lodCutoff = 48.0f;
    else if (engine.quality() == QualityLevel::HIGH) lodCutoff = 36.0f;
    else if (engine.quality() == QualityLevel::MEDIUM) lodCutoff = 26.0f;
    else lodCutoff = 18.0f;
    if (engine.effectiveLodLevel() > 0) lodCutoff = std::min(lodCutoff, 20.0f);

    for (size_t i = 0; i < ep.count; ++i) {
        int ti = ep.type[i];
        if (ti < 0 || ti >= static_cast<int>(EnemyType::COUNT)) continue;
        int flags = 0;
        if (ep.freezeTimer[i] > 0.0f) flags |= 1;
        if (ep.burnTimer[i] > 0.0f) flags |= 2;

        InstanceData id{
            ep.x[i], 0.0f, ep.z[i], 1.0f,
            ep.yaw[i], ep.animPhase[i], ep.hitFlash[i], static_cast<float>(flags)
        };
        if (ep.z[i] < lodCutoff || ti == static_cast<int>(EnemyType::BOSS)) {
            enemyBucketsLod0_[ti].push_back(id);
        } else {
            enemyBucketsLod1_[ti].push_back(id);
        }
    }

    // Give enemies warm/vivid rim lighting so they pop sharply against asphalt & each other!
    glUniform3f(shEntity_.uniform("uRimColor"), 1.0f, 0.72f, 0.42f);
    for (int t = 0; t < static_cast<int>(EnemyType::COUNT); ++t) {
        drawInstancedMesh(enemyLod0_[t], enemyBucketsLod0_[t], 1);
        drawInstancedMesh(enemyLod1_[t], enemyBucketsLod1_[t], 1);
    }

    // 4i. Glowing 3D Tracer Projectiles (grouped cleanly by color)
    if (!engine.projectiles().empty()) {
        scratchInst_.clear();
        for (const auto& p : engine.projectiles()) {
            if (!p.alive || p.fromEnemy) continue;
            float yaw = std::atan2(p.vx, p.vz);
            float sc = (p.weapon == static_cast<uint8_t>(WeaponType::ROCKET)) ? 1.8f :
                       (p.weapon == static_cast<uint8_t>(WeaponType::FLAMETHROWER) ? 1.5f : 1.0f);
            scratchInst_.push_back({p.x, p.y, p.z, sc, yaw, 0.0f, 0.0f, 0.0f});
        }
        drawInstancedMesh(meshProjectile_, scratchInst_, 0, {1.0f, 0.88f, 0.35f});

        // Toxic green enemy acid spit globs
        scratchInst_.clear();
        for (const auto& p : engine.projectiles()) {
            if (!p.alive || !p.fromEnemy) continue;
            float yaw = std::atan2(p.vx, p.vz);
            scratchInst_.push_back({p.x, p.y, p.z, 1.35f, yaw, 0.0f, 0.0f, 0.0f});
        }
        drawInstancedMesh(meshProjectile_, scratchInst_, 0, {0.25f, 1.0f, 0.20f});
    }

    // 5. Transparent Holographic Gate Energy Fields, Orbital Beam & Shield
    drawGateFields(engine);
    drawOrbitalBeamAndShield(engine);

    // 6. GPU Explosions, Fire, Blood/Ichor & Tesla Chain Lightning
    drawParticlesAndLightning(engine);

    // 7. Project 3D Gate/Crate/Floating Number coordinates for crisp Kotlin HD HUD overlay
    buildScreenLabels(engine);
}

} // namespace hz
