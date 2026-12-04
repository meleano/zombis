#include "mesh_builder.h"
#include <cmath>

namespace hz {

void GpuMesh::upload(const MeshData& data) {
    destroy();
    indexCount = static_cast<GLsizei>(data.indices.size());
    if (indexCount == 0) return;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(Vertex), data.vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(uint32_t), data.indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = sizeof(Vertex);
    // loc 0: position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    // loc 1: normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    // loc 2: color
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(6 * sizeof(float)));
    // loc 3: matParam (partId, emissive, spec, ao)
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(9 * sizeof(float)));

    glBindVertexArray(0);
}

void GpuMesh::destroy() {
    if (ebo) { glDeleteBuffers(1, &ebo); ebo = 0; }
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    indexCount = 0;
}

// ============================================================================
// Geometry Sculpting Primitives (Smooth ellipsoids, tapered capsules, beveled boxes, spikes)
// ============================================================================

static void pushBox(MeshData& m, Vec3 center, Vec3 halfSize, Vec3 col,
                    float partId, float emissive, float spec, float ao,
                    float tiltX = 0.0f, float tiltZ = 0.0f) {
    static const Vec3 normals[6] = {
        { 0, 0, 1}, { 0, 0,-1}, { 1, 0, 0},
        {-1, 0, 0}, { 0, 1, 0}, { 0,-1, 0}
    };
    static const int faces[6][4] = {
        {4,5,6,7}, {1,0,3,2}, {5,1,2,6},
        {0,4,7,3}, {7,6,2,3}, {0,1,5,4}
    };
    Vec3 corners[8] = {
        {-halfSize.x, -halfSize.y, -halfSize.z},
        { halfSize.x, -halfSize.y, -halfSize.z},
        { halfSize.x,  halfSize.y, -halfSize.z},
        {-halfSize.x,  halfSize.y, -halfSize.z},
        {-halfSize.x, -halfSize.y,  halfSize.z},
        { halfSize.x, -halfSize.y,  halfSize.z},
        { halfSize.x,  halfSize.y,  halfSize.z},
        {-halfSize.x,  halfSize.y,  halfSize.z}
    };
    float cx = std::cos(tiltX), sx = std::sin(tiltX);
    float cz = std::cos(tiltZ), sz = std::sin(tiltZ);
    auto xform = [&](Vec3 p) {
        // Rotate around X then Z
        float y1 = p.y * cx - p.z * sx;
        float z1 = p.y * sx + p.z * cx;
        float x2 = p.x * cz - y1 * sz;
        float y2 = p.x * sz + y1 * cz;
        return Vec3{x2 + center.x, y2 + center.y, z1 + center.z};
    };
    auto xformN = [&](Vec3 n) {
        float y1 = n.y * cx - n.z * sx;
        float z1 = n.y * sx + n.z * cx;
        float x2 = n.x * cz - y1 * sz;
        float y2 = n.x * sz + y1 * cz;
        return normalize({x2, y2, z1});
    };

    for (int f = 0; f < 6; ++f) {
        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        Vec3 n = xformN(normals[f]);
        // Subtle vertical gradient AO on each box face for crisp 3D volume
        for (int k = 0; k < 4; ++k) {
            Vec3 p = xform(corners[faces[f][k]]);
            float localAo = ao * (corners[faces[f][k]].y < 0.0f ? 0.84f : 1.0f);
            m.vertices.push_back({p.x, p.y, p.z, n.x, n.y, n.z, col.x, col.y, col.z, partId, emissive, spec, localAo});
        }
        m.indices.push_back(base + 0); m.indices.push_back(base + 1); m.indices.push_back(base + 2);
        m.indices.push_back(base + 0); m.indices.push_back(base + 2); m.indices.push_back(base + 3);
    }
}

static void pushEllipsoid(MeshData& m, Vec3 center, Vec3 radii, Vec3 col,
                          int segs, int rings, float partId, float emissive, float spec, float ao) {
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int r = 0; r <= rings; ++r) {
        float v = static_cast<float>(r) / static_cast<float>(rings);
        float phi = v * PI;
        float sp = std::sin(phi), cp = std::cos(phi);
        for (int s = 0; s <= segs; ++s) {
            float u = static_cast<float>(s) / static_cast<float>(segs);
            float theta = u * TWO_PI;
            float ct = std::cos(theta), st = std::sin(theta);
            Vec3 unit = {sp * ct, cp, sp * st};
            Vec3 p = {center.x + unit.x * radii.x, center.y + unit.y * radii.y, center.z + unit.z * radii.z};
            Vec3 n = normalize({unit.x / radii.x, unit.y / radii.y, unit.z / radii.z});
            float localAo = ao * lerpf(0.75f, 1.02f, 0.5f + 0.5f * unit.y);
            m.vertices.push_back({p.x, p.y, p.z, n.x, n.y, n.z, col.x, col.y, col.z, partId, emissive, spec, localAo});
        }
    }
    int stride = segs + 1;
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < segs; ++s) {
            uint32_t i0 = base + r * stride + s;
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + stride;
            uint32_t i3 = i2 + 1;
            // Outward CCW winding
            m.indices.push_back(i0); m.indices.push_back(i1); m.indices.push_back(i2);
            m.indices.push_back(i1); m.indices.push_back(i3); m.indices.push_back(i2);
        }
    }
}

// Smooth tapered cylinder between point A and point B (ideal for sculpted limbs, cannons, spikes, horns)
static void pushLimb(MeshData& m, Vec3 a, Vec3 b, float rA, float rB, Vec3 col,
                     int segs, float partId, float emissive, float spec, float ao) {
    Vec3 axis = b - a;
    float len = length(axis);
    if (len < 1e-4f) return;
    Vec3 dir = axis * (1.0f / len);
    Vec3 up = (std::abs(dir.y) < 0.92f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 side = normalize(cross(dir, up));
    Vec3 fwd = cross(side, dir);

    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int ring = 0; ring <= 1; ++ring) {
        Vec3 c = (ring == 0) ? a : b;
        float rad = (ring == 0) ? rA : rB;
        float rAo = ao * (ring == 0 ? 0.88f : 1.0f);
        for (int s = 0; s <= segs; ++s) {
            float ang = (static_cast<float>(s) / static_cast<float>(segs)) * TWO_PI;
            float ca = std::cos(ang), sa = std::sin(ang);
            Vec3 radial = side * ca + fwd * sa;
            Vec3 p = c + radial * rad;
            Vec3 n = normalize(radial);
            m.vertices.push_back({p.x, p.y, p.z, n.x, n.y, n.z, col.x, col.y, col.z, partId, emissive, spec, rAo});
        }
    }
    int stride = segs + 1;
    for (int s = 0; s < segs; ++s) {
        uint32_t i0 = base + s;
        uint32_t i1 = i0 + 1;
        uint32_t i2 = i0 + stride;
        uint32_t i3 = i2 + 1;
        // Outward CCW winding
        m.indices.push_back(i0); m.indices.push_back(i2); m.indices.push_back(i1);
        m.indices.push_back(i1); m.indices.push_back(i2); m.indices.push_back(i3);
    }

    // End caps so cylinders never look hollow
    auto cap = [&](Vec3 center, Vec3 capNorm, float rad, bool flip) {
        if (rad < 0.005f) return;
        uint32_t cIdx = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({center.x, center.y, center.z, capNorm.x, capNorm.y, capNorm.z,
                              col.x, col.y, col.z, partId, emissive, spec, ao});
        for (int s = 0; s <= segs; ++s) {
            float ang = (static_cast<float>(s) / static_cast<float>(segs)) * TWO_PI;
            Vec3 p = center + (side * std::cos(ang) + fwd * std::sin(ang)) * rad;
            m.vertices.push_back({p.x, p.y, p.z, capNorm.x, capNorm.y, capNorm.z,
                                  col.x, col.y, col.z, partId, emissive, spec, ao});
        }
        for (int s = 0; s < segs; ++s) {
            if (flip) {
                m.indices.push_back(cIdx); m.indices.push_back(cIdx + 1 + s); m.indices.push_back(cIdx + 2 + s);
            } else {
                m.indices.push_back(cIdx); m.indices.push_back(cIdx + 2 + s); m.indices.push_back(cIdx + 1 + s);
            }
        }
    };
    cap(a, -dir, rA, true);
    cap(b, dir, rB, false);
}

// ============================================================================
// High-Detail Articulated Enemy Archetypes (LOD0 sculpted + LOD1 fast)
// Front direction of enemy local mesh is +Z (shader rotates by yaw toward player)
// ============================================================================
MeshData MeshBuilder::buildEnemyMesh(EnemyType type, bool highDetail) {
    MeshData m;
    const int seg = highDetail ? 10 : 5;
    const int rng = highDetail ? 7 : 4;

    if (type == EnemyType::STALKER) {
        // Mutated 6-legged Arachnid Horror (unmistakable wide low silhouette, glowing cyan fangs & crimson eyes!)
        Vec3 chitinDark = {0.20f, 0.08f, 0.24f};
        Vec3 chitinHi   = {0.42f, 0.12f, 0.36f};
        Vec3 fangGlow   = {0.20f, 0.96f, 1.00f};
        Vec3 eyeGlow    = {1.00f, 0.16f, 0.22f};

        // Abdomen + cephalothorax
        pushEllipsoid(m, {0.0f, 0.62f, -0.45f}, {0.44f, 0.34f, 0.56f}, chitinDark, seg, rng, 0.0f, 0.0f, 0.72f, 0.95f);
        pushEllipsoid(m, {0.0f, 0.55f,  0.22f}, {0.34f, 0.24f, 0.34f}, chitinHi, seg, rng, 5.0f, 0.0f, 0.78f, 1.0f);
        // Dorsal glowing ridges
        if (highDetail) {
            pushEllipsoid(m, {0.0f, 0.88f, -0.42f}, {0.22f, 0.12f, 0.32f}, {0.88f, 0.18f, 0.55f}, 7, 4, 6.0f, 0.95f, 0.5f, 1.0f);
        }
        // Cluster of glowing predator eyes + curved venom fangs
        pushEllipsoid(m, {-0.13f, 0.62f, 0.48f}, {0.07f, 0.06f, 0.06f}, eyeGlow, 6, 4, 5.0f, 1.5f, 0.9f, 1.0f);
        pushEllipsoid(m, { 0.13f, 0.62f, 0.48f}, {0.07f, 0.06f, 0.06f}, eyeGlow, 6, 4, 5.0f, 1.5f, 0.9f, 1.0f);
        pushLimb(m, {-0.14f, 0.48f, 0.46f}, {-0.08f, 0.26f, 0.78f}, 0.055f, 0.01f, fangGlow, 6, 5.0f, 1.3f, 0.8f, 1.0f);
        pushLimb(m, { 0.14f, 0.48f, 0.46f}, { 0.08f, 0.26f, 0.78f}, 0.055f, 0.01f, fangGlow, 6, 5.0f, 1.3f, 0.8f, 1.0f);

        // 6 articulated scuttling legs (alternating partId 1 and 2 for rapid spider gait!)
        float legZ[3] = {0.20f, -0.08f, -0.36f};
        for (int side : {-1, 1}) {
            for (int k = 0; k < 3; ++k) {
                float pid = ((k + (side > 0 ? 1 : 0)) % 2 == 0) ? 1.0f : 2.0f;
                Vec3 hip  = {side * 0.28f, 0.54f, legZ[k]};
                Vec3 knee = {side * 0.78f, 0.86f, legZ[k] + (k == 0 ? 0.22f : -0.10f)};
                Vec3 foot = {side * 1.02f, 0.02f, legZ[k] + (k == 0 ? 0.35f : -0.18f)};
                pushLimb(m, hip, knee, 0.075f, 0.055f, chitinHi, highDetail ? 7 : 4, pid, 0.0f, 0.65f, 0.95f);
                pushLimb(m, knee, foot, 0.055f, 0.025f, chitinDark, highDetail ? 6 : 4, pid, 0.0f, 0.6f, 0.85f);
            }
        }
        return m;
    }

    // Humanoid / Monster archetypes share sculpted anatomy scaled & dressed uniquely per class!
    Vec3 skinCol, clothCol, pantsCol, accentCol, eyeCol;
    float scaleH = 1.0f;
    float bulkW = 1.0f;
    float hunch = 0.0f;
    float armReachZ = 0.55f;
    bool hasArmor = false;
    bool hasToxicSacs = false;
    bool hasMoltenCore = false;
    bool isBoss = false;

    switch (type) {
        case EnemyType::WALKER:
            skinCol   = {0.42f, 0.70f, 0.34f}; // Distinct vivid undead green skin
            clothCol  = {0.20f, 0.25f, 0.30f}; // Dark tattered jacket
            pantsCol  = {0.14f, 0.16f, 0.22f};
            accentCol = {0.72f, 0.10f, 0.10f}; // Crimson bloodstains
            eyeCol    = {0.98f, 1.00f, 0.22f};
            hunch = 0.12f;
            break;
        case EnemyType::RUNNER:
            skinCol   = {0.76f, 0.20f, 0.22f}; // Fierce crimson sprinter
            clothCol  = {0.15f, 0.10f, 0.13f};
            pantsCol  = {0.12f, 0.10f, 0.13f};
            accentCol = {1.00f, 0.18f, 0.14f};
            eyeCol    = {1.00f, 0.32f, 0.10f};
            scaleH = 0.94f; bulkW = 0.84f; hunch = 0.32f; armReachZ = 0.72f;
            break;
        case EnemyType::SPITTER:
            skinCol   = {0.24f, 0.56f, 0.32f};
            clothCol  = {0.14f, 0.28f, 0.20f};
            pantsCol  = {0.11f, 0.18f, 0.15f};
            accentCol = {0.22f, 1.00f, 0.18f}; // Blazing neon acid sacs
            eyeCol    = {0.30f, 1.00f, 0.20f};
            scaleH = 1.04f; bulkW = 1.12f; hunch = 0.22f; hasToxicSacs = true;
            break;
        case EnemyType::EXPLODER:
            skinCol   = {0.16f, 0.13f, 0.15f}; // Charred obsidian skin
            clothCol  = {0.13f, 0.10f, 0.12f};
            pantsCol  = {0.11f, 0.10f, 0.12f};
            accentCol = {1.00f, 0.42f, 0.04f}; // Blazing molten orange core
            eyeCol    = {1.00f, 0.78f, 0.12f};
            scaleH = 1.10f; bulkW = 1.38f; hunch = 0.14f; hasMoltenCore = true;
            break;
        case EnemyType::BRUTE:
            skinCol   = {0.32f, 0.48f, 0.32f};
            clothCol  = {0.20f, 0.23f, 0.28f};
            pantsCol  = {0.14f, 0.16f, 0.20f};
            accentCol = {0.50f, 0.56f, 0.64f}; // Gleaming steel armor & shield
            eyeCol    = {1.00f, 0.14f, 0.14f};
            scaleH = 1.48f; bulkW = 1.56f; hunch = 0.10f; armReachZ = 0.48f; hasArmor = true;
            break;
        case EnemyType::BOSS:
            skinCol   = {0.24f, 0.10f, 0.20f};
            clothCol  = {0.14f, 0.09f, 0.16f};
            pantsCol  = {0.10f, 0.08f, 0.14f};
            accentCol = {1.00f, 0.20f, 0.10f}; // Volcanic magma spines & cleavers
            eyeCol    = {1.00f, 0.88f, 0.15f};
            scaleH = 3.50f; bulkW = 3.60f; hunch = 0.15f; armReachZ = 0.65f; hasArmor = true; isBoss = true;
            break;
        default: break;
    }

    auto S = [&](float x, float y, float z) -> Vec3 {
        return {x * bulkW, y * scaleH, z * bulkW};
    };

    // Legs (partId 1 = left leg, 2 = right leg) with thighs, knees & boots
    for (int side : {-1, 1}) {
        float pid = (side < 0) ? 1.0f : 2.0f;
        Vec3 hip  = S(side * 0.15f, 0.84f, 0.0f);
        Vec3 knee = S(side * 0.17f, 0.44f, 0.08f);
        Vec3 foot = S(side * 0.16f, 0.04f, 0.02f);
        pushLimb(m, hip, knee, 0.115f * bulkW, 0.095f * bulkW, pantsCol, seg, pid, 0.0f, 0.20f, 0.88f);
        pushLimb(m, knee, foot, 0.095f * bulkW, 0.085f * bulkW, pantsCol * 0.82f, seg, pid, 0.0f, 0.22f, 0.80f);
        if (highDetail) {
            pushBox(m, S(side * 0.16f, 0.07f, 0.08f), S(0.085f, 0.06f, 0.13f), {0.12f, 0.11f, 0.10f}, pid, 0.0f, 0.25f, 0.78f);
        }
    }

    // Pelvis + Sculpted Muscular/Tattered Torso (partId 0)
    pushEllipsoid(m, S(0.0f, 0.88f, 0.0f), S(0.24f, 0.14f, 0.18f), pantsCol, seg, rng, 0.0f, 0.0f, 0.18f, 0.85f);
    pushEllipsoid(m, S(0.0f, 1.24f, hunch * 0.35f), S(0.29f, 0.34f, 0.22f), clothCol, seg, rng, 0.0f, 0.0f, 0.24f, 0.96f);

    // Chest detail / Blood splatter / Ribcage / Molten Core
    if (hasMoltenCore) {
        // Huge glowing unstable volcanic belly & cracks!
        pushEllipsoid(m, S(0.0f, 1.18f, 0.15f), S(0.32f, 0.30f, 0.26f), accentCol, seg, rng, 6.0f, 1.65f, 0.4f, 1.0f);
        if (highDetail) {
            pushEllipsoid(m, S(-0.18f, 1.38f, 0.14f), S(0.11f, 0.11f, 0.10f), {1.0f, 0.85f, 0.20f}, 7, 4, 6.0f, 1.8f, 0.5f, 1.0f);
            pushEllipsoid(m, S( 0.18f, 1.34f, 0.14f), S(0.10f, 0.10f, 0.09f), {1.0f, 0.85f, 0.20f}, 7, 4, 6.0f, 1.8f, 0.5f, 1.0f);
        }
    } else if (hasToxicSacs) {
        // Bioluminescent toxic pustules on back and shoulders!
        pushEllipsoid(m, S(0.0f, 1.35f, -0.18f), S(0.26f, 0.26f, 0.22f), accentCol, seg, rng, 6.0f, 1.5f, 0.75f, 1.0f);
        pushEllipsoid(m, S(-0.22f, 1.46f, -0.05f), S(0.14f, 0.14f, 0.14f), accentCol, 7, 5, 6.0f, 1.4f, 0.75f, 1.0f);
        pushEllipsoid(m, S( 0.22f, 1.46f, -0.05f), S(0.14f, 0.14f, 0.14f), accentCol, 7, 5, 6.0f, 1.4f, 0.75f, 1.0f);
    } else if (highDetail) {
        // Tattered chest wound / vest strap
        pushBox(m, S(0.0f, 1.26f, 0.19f + hunch * 0.25f), S(0.16f, 0.18f, 0.04f), accentCol, 0.0f, isBoss ? 1.2f : 0.0f, 0.35f, 0.95f);
    }

    // Heavy Armor Pauldrons & Chestplate for Brute & Boss
    if (hasArmor) {
        Vec3 armorCol = isBoss ? Vec3{0.24f, 0.22f, 0.26f} : accentCol;
        pushBox(m, S(0.0f, 1.28f, 0.22f), S(0.28f, 0.24f, 0.08f), armorCol, 0.0f, 0.0f, 0.85f, 1.0f);
        for (int side : {-1, 1}) {
            pushEllipsoid(m, S(side * 0.34f, 1.46f, 0.02f), S(0.18f, 0.16f, 0.18f), armorCol, seg, rng, 0.0f, 0.0f, 0.88f, 1.0f);
            if (highDetail) {
                // Shoulder spikes!
                pushLimb(m, S(side * 0.38f, 1.54f, 0.0f), S(side * 0.56f, 1.82f, -0.06f),
                         0.055f * bulkW, 0.008f * bulkW, isBoss ? accentCol : Vec3{0.78f, 0.78f, 0.82f},
                         6, 0.0f, isBoss ? 1.3f : 0.0f, 0.85f, 1.0f);
            }
        }
        // Riot shield on left arm for Brutes (immediately readable tank silhouette!)
        if (type == EnemyType::BRUTE) {
            pushBox(m, S(-0.42f, 1.12f, 0.36f), S(0.06f, 0.42f, 0.26f), {0.32f, 0.36f, 0.42f}, 3.0f, 0.0f, 0.92f, 1.0f, 0.0f, 0.18f);
            if (highDetail) {
                pushBox(m, S(-0.46f, 1.12f, 0.36f), S(0.02f, 0.12f, 0.22f), {0.95f, 0.22f, 0.14f}, 3.0f, 0.6f, 0.8f, 1.0f);
            }
        }
    }

    // Colossal Boss Back Spines & Curved Demon Horns!
    if (isBoss) {
        for (int s = 0; s < 4; ++s) {
            float y = 1.05f + s * 0.16f;
            pushLimb(m, S(0.0f, y, -0.18f), S(0.0f, y + 0.16f, -0.48f),
                     0.07f * bulkW, 0.01f * bulkW, accentCol, 6, 6.0f, 1.5f, 0.7f, 1.0f);
        }
        // Curved horns on head
        for (int side : {-1, 1}) {
            pushLimb(m, S(side * 0.14f, 1.78f, hunch * 0.5f), S(side * 0.36f, 2.06f, hunch * 0.5f + 0.14f),
                     0.065f * bulkW, 0.012f * bulkW, {0.86f, 0.82f, 0.72f}, 7, 5.0f, 0.15f, 0.7f, 1.0f);
        }
    }

    // Sculpted Head + Jaw + Recessed Glowing Eyes (partId 5)
    Vec3 headC = S(0.0f, 1.68f, hunch * 0.55f);
    pushEllipsoid(m, headC, S(0.18f, 0.20f, 0.19f), skinCol, seg, rng, 5.0f, 0.0f, 0.28f, 1.0f);
    if (highDetail) {
        // Lower jaw / snarling mouth
        pushBox(m, headC + S(0.0f, -0.12f, 0.08f), S(0.11f, 0.07f, 0.10f), skinCol * 0.85f, 5.0f, 0.0f, 0.25f, 0.9f);
        // Dark eye sockets + bright glowing pupils so every front-row zombie looks fiercely alive!
        for (int side : {-1, 1}) {
            pushEllipsoid(m, headC + S(side * 0.07f, 0.02f, 0.16f), S(0.042f, 0.036f, 0.032f), eyeCol, 6, 4, 5.0f, 1.75f, 0.9f, 1.0f);
        }
    } else {
        // Fast LOD1 glowing eye strip
        pushBox(m, headC + S(0.0f, 0.02f, 0.16f), S(0.11f, 0.035f, 0.03f), eyeCol, 5.0f, 1.6f, 0.8f, 1.0f);
    }

    // Articulated Outstretched Clawing Arms (partId 3 = left arm, 4 = right arm)
    for (int side : {-1, 1}) {
        float pid = (side < 0) ? 3.0f : 4.0f;
        Vec3 shldr = S(side * 0.30f, 1.44f, hunch * 0.30f);
        Vec3 elbow = S(side * 0.34f, 1.24f, armReachZ * 0.50f);
        Vec3 hand  = S(side * 0.28f, 1.20f, armReachZ);
        pushLimb(m, shldr, elbow, 0.095f * bulkW, 0.078f * bulkW, clothCol * 0.95f, seg, pid, 0.0f, 0.22f, 0.94f);
        pushLimb(m, elbow, hand, 0.076f * bulkW, 0.062f * bulkW, skinCol, seg, pid, 0.0f, 0.28f, 0.96f);
        if (highDetail) {
            // Clawed hand / Boss bone cleaver
            if (isBoss) {
                pushLimb(m, hand, hand + S(0.0f, -0.05f, 0.42f), 0.09f * bulkW, 0.015f * bulkW, accentCol, 6, pid, 1.1f, 0.85f, 1.0f);
            } else {
                pushEllipsoid(m, hand + S(0.0f, -0.02f, 0.05f), S(0.065f, 0.055f, 0.08f), skinCol * 0.9f, 6, 4, pid, 0.0f, 0.3f, 0.9f);
            }
        }
    }

    return m;
}

// ============================================================================
// Detailed Articulated Military Squad Soldiers (Top War Tiers 1..4)
// Facing +Z (firing down the highway!)
// ============================================================================
MeshData MeshBuilder::buildSquadMesh(int tier) {
    MeshData m;
    float s = (tier == 1) ? 1.0f : (tier == 2 ? 1.15f : (tier == 3 ? 1.32f : 1.65f));

    Vec3 armorCol, trimCol, visorCol, gunCol;
    if (tier == 1) {
        armorCol = {0.16f, 0.46f, 0.86f}; // Tactical Cobalt Blue
        trimCol  = {0.26f, 0.30f, 0.36f};
        visorCol = {0.25f, 0.92f, 1.00f};
        gunCol   = {0.20f, 0.22f, 0.26f};
    } else if (tier == 2) {
        armorCol = {0.18f, 0.62f, 0.48f}; // Elite Spec-Ops Emerald & Gold
        trimCol  = {0.98f, 0.78f, 0.20f};
        visorCol = {1.00f, 0.85f, 0.22f};
        gunCol   = {0.24f, 0.26f, 0.30f};
    } else if (tier == 3) {
        armorCol = {0.82f, 0.24f, 0.18f}; // Heavy Exo Crimson & Titanium
        trimCol  = {0.78f, 0.82f, 0.88f};
        visorCol = {1.00f, 0.55f, 0.15f};
        gunCol   = {0.32f, 0.35f, 0.40f};
    } else {
        armorCol = {0.92f, 0.94f, 0.98f}; // Tier 4 Cyber-Mech White/Gold/Cyan Reactor!
        trimCol  = {0.98f, 0.72f, 0.14f};
        visorCol = {0.15f, 0.96f, 1.00f};
        gunCol   = {0.26f, 0.30f, 0.38f};
    }

    auto S = [&](float x, float y, float z) -> Vec3 { return {x * s, y * s, z * s}; };

    // Armored Legs + Boots
    for (int side : {-1, 1}) {
        float pid = (side < 0) ? 1.0f : 2.0f;
        pushLimb(m, S(side * 0.15f, 0.82f, 0.0f), S(side * 0.15f, 0.42f, 0.04f), 0.105f * s, 0.095f * s, trimCol, 8, pid, 0.0f, 0.55f, 0.9f);
        pushLimb(m, S(side * 0.15f, 0.42f, 0.04f), S(side * 0.15f, 0.05f, 0.0f), 0.095f * s, 0.09f * s, armorCol * 0.85f, 8, pid, 0.0f, 0.65f, 0.85f);
        pushBox(m, S(side * 0.15f, 0.07f, 0.07f), S(0.09f, 0.065f, 0.14f), {0.14f, 0.15f, 0.18f}, pid, 0.0f, 0.45f, 0.8f);
    }

    // Tactical Chestplate + Backpack
    pushBox(m, S(0.0f, 1.18f, 0.0f), S(0.26f, 0.32f, 0.19f), armorCol, 0.0f, 0.0f, 0.72f, 0.98f);
    pushBox(m, S(0.0f, 1.24f, -0.22f), S(0.20f, 0.24f, 0.10f), trimCol, 0.0f, 0.0f, 0.6f, 0.92f);
    // Glowing backpack/reactor core (super clear from behind-squad camera!)
    pushBox(m, S(0.0f, 1.26f, -0.33f), S(0.11f, 0.10f, 0.03f), visorCol, 6.0f, 1.55f, 0.9f, 1.0f);

    // Shoulder Pads
    for (int side : {-1, 1}) {
        pushEllipsoid(m, S(side * 0.32f, 1.40f, 0.0f), S(0.14f, 0.13f, 0.15f), trimCol, 8, 6, 0.0f, 0.0f, 0.8f, 1.0f);
    }

    // Tactical Helmet + Glowing Visor
    pushEllipsoid(m, S(0.0f, 1.68f, 0.0f), S(0.19f, 0.19f, 0.20f), armorCol, 10, 7, 5.0f, 0.0f, 0.82f, 1.0f);
    pushBox(m, S(0.0f, 1.67f, 0.16f), S(0.14f, 0.06f, 0.07f), visorCol, 5.0f, 1.45f, 0.95f, 1.0f);

    // Arms + Heavy Weapon aimed forward (+Z)
    pushLimb(m, S(-0.30f, 1.36f, 0.0f), S(-0.14f, 1.16f, 0.38f), 0.085f * s, 0.072f * s, armorCol, 7, 3.0f, 0.0f, 0.6f, 0.95f);
    pushLimb(m, S( 0.30f, 1.36f, 0.0f), S( 0.18f, 1.15f, 0.32f), 0.085f * s, 0.072f * s, armorCol, 7, 4.0f, 0.0f, 0.6f, 0.95f);

    if (tier == 4) {
        // Dual Mech Autocannons!
        for (int side : {-1, 1}) {
            pushBox(m, S(side * 0.38f, 1.18f, 0.36f), S(0.10f, 0.11f, 0.34f), gunCol, 0.0f, 0.0f, 0.88f, 1.0f);
            pushLimb(m, S(side * 0.38f, 1.18f, 0.66f), S(side * 0.38f, 1.18f, 1.06f), 0.055f * s, 0.045f * s, {0.55f, 0.58f, 0.65f}, 8, 0.0f, 0.0f, 0.95f, 1.0f);
            pushEllipsoid(m, S(side * 0.38f, 1.18f, 1.08f), S(0.055f, 0.055f, 0.055f), visorCol, 6, 4, 6.0f, 1.5f, 0.9f, 1.0f);
        }
    } else {
        // Primary Assault/Heavy Rifle
        pushBox(m, S(0.12f, 1.16f, 0.38f), S(0.065f, 0.09f, 0.34f), gunCol, 0.0f, 0.0f, 0.85f, 1.0f);
        pushLimb(m, S(0.12f, 1.18f, 0.68f), S(0.12f, 1.18f, 1.02f), 0.036f * s, 0.030f * s, {0.48f, 0.52f, 0.58f}, 8, 0.0f, 0.0f, 0.95f, 1.0f);
    }

    return m;
}

// ============================================================================
// Escort Armored Vehicles (Z Route / Top War: Buggy, APC, Siege Tank)
// ============================================================================
MeshData MeshBuilder::buildVehicleHull(VehicleType type) {
    MeshData m;
    Vec3 bodyCol, trimCol, wheelCol = {0.11f, 0.11f, 0.12f}, glowCol = {1.0f, 0.95f, 0.72f};
    float w = 1.1f, l = 1.9f, h = 0.65f;

    if (type == VehicleType::BUGGY) {
        bodyCol = {0.72f, 0.56f, 0.24f}; // Desert tactical tan
        trimCol = {0.22f, 0.24f, 0.26f};
        w = 1.05f; l = 1.75f; h = 0.55f;
    } else if (type == VehicleType::APC) {
        bodyCol = {0.26f, 0.38f, 0.32f}; // Military olive armored APC
        trimCol = {0.18f, 0.20f, 0.22f};
        w = 1.28f; l = 2.25f; h = 0.78f;
    } else {
        bodyCol = {0.24f, 0.30f, 0.38f}; // Steel-blue Siege Tank
        trimCol = {0.86f, 0.62f, 0.18f};
        w = 1.52f; l = 2.45f; h = 0.76f;
    }

    // Lower armored chassis + sloped glacis + cabin
    pushBox(m, {0.0f, 0.68f, 0.0f}, {w, h * 0.55f, l}, bodyCol, 0.0f, 0.0f, 0.72f, 0.95f);
    pushBox(m, {0.0f, 1.14f, -0.22f}, {w * 0.78f, h * 0.45f, l * 0.56f}, bodyCol * 1.08f, 0.0f, 0.0f, 0.75f, 1.0f);
    // Spiked Zombie-Plow Ram Bumper on Front (+Z)
    pushBox(m, {0.0f, 0.54f, l + 0.18f}, {w * 1.08f, 0.30f, 0.22f}, trimCol, 0.0f, 0.0f, 0.88f, 0.95f, 0.25f, 0.0f);
    // Glowing armored windshield & twin headlights
    pushBox(m, {0.0f, 1.18f, l * 0.36f}, {w * 0.64f, 0.18f, 0.08f}, {0.24f, 0.86f, 1.0f}, 0.0f, 1.1f, 0.95f, 1.0f, -0.35f, 0.0f);
    for (int side : {-1, 1}) {
        pushEllipsoid(m, {side * w * 0.65f, 0.82f, l + 0.02f}, {0.16f, 0.12f, 0.08f}, glowCol, 8, 5, 6.0f, 1.8f, 0.9f, 1.0f);
        // Rear brake lights
        pushBox(m, {side * w * 0.65f, 0.84f, -l - 0.02f}, {0.18f, 0.08f, 0.05f}, {1.0f, 0.15f, 0.12f}, 6.0f, 1.5f, 0.8f, 1.0f);
    }

    // Wheels or Heavy Tank Treads
    if (type == VehicleType::TANK) {
        for (int side : {-1, 1}) {
            pushBox(m, {side * (w + 0.12f), 0.44f, 0.0f}, {0.28f, 0.42f, l * 1.04f}, wheelCol, 0.0f, 0.0f, 0.45f, 0.82f);
            pushBox(m, {side * (w + 0.18f), 0.72f, 0.0f}, {0.26f, 0.14f, l * 1.06f}, trimCol, 0.0f, 0.0f, 0.80f, 0.95f);
        }
    } else {
        int pairs = (type == VehicleType::APC) ? 3 : 2;
        for (int p = 0; p < pairs; ++p) {
            float wz = lerpf(-l * 0.68f, l * 0.68f, pairs == 1 ? 0.5f : static_cast<float>(p) / static_cast<float>(pairs - 1));
            for (int side : {-1, 1}) {
                pushLimb(m, {side * (w - 0.06f), 0.44f, wz}, {side * (w + 0.28f), 0.44f, wz},
                         0.44f, 0.44f, wheelCol, 12, 0.0f, 0.0f, 0.35f, 0.84f);
                pushLimb(m, {side * (w + 0.25f), 0.44f, wz}, {side * (w + 0.30f), 0.44f, wz},
                         0.20f, 0.20f, {0.65f, 0.68f, 0.72f}, 10, 0.0f, 0.0f, 0.9f, 1.0f);
            }
        }
    }
    return m;
}

MeshData MeshBuilder::buildVehicleTurret(VehicleType type) {
    MeshData m;
    Vec3 col = (type == VehicleType::TANK) ? Vec3{0.28f, 0.34f, 0.44f} : Vec3{0.30f, 0.33f, 0.36f};
    float y = (type == VehicleType::BUGGY) ? 1.50f : 1.62f;

    if (type == VehicleType::TANK) {
        pushBox(m, {0.0f, y, 0.0f}, {0.82f, 0.34f, 1.02f}, col, 0.0f, 0.0f, 0.82f, 1.0f);
        pushLimb(m, {0.0f, y + 0.04f, 0.95f}, {0.0f, y + 0.04f, 3.15f}, 0.14f, 0.11f, {0.42f, 0.46f, 0.52f}, 10, 0.0f, 0.0f, 0.92f, 1.0f);
        // Muzzle brake
        pushBox(m, {0.0f, y + 0.04f, 3.15f}, {0.20f, 0.16f, 0.22f}, {0.22f, 0.24f, 0.28f}, 0.0f, 0.0f, 0.9f, 1.0f);
    } else {
        pushEllipsoid(m, {0.0f, y, 0.0f}, {0.44f, 0.26f, 0.50f}, col, 10, 6, 0.0f, 0.0f, 0.8f, 1.0f);
        for (int side : {-1, 1}) {
            pushLimb(m, {side * 0.14f, y + 0.04f, 0.38f}, {side * 0.14f, y + 0.04f, 1.55f},
                     0.055f, 0.045f, {0.52f, 0.56f, 0.62f}, 8, 0.0f, 0.0f, 0.95f, 1.0f);
        }
    }
    return m;
}

// ============================================================================
// Props, Gates, Barrels, Crates, Turrets, Drones, Environment
// ============================================================================
MeshData MeshBuilder::buildBarrel() {
    MeshData m;
    // Crimson hazard drum with bright yellow warning bands
    pushLimb(m, {0, 0.0f, 0}, {0, 1.35f, 0}, 0.52f, 0.52f, {0.88f, 0.16f, 0.12f}, 14, 0.0f, 0.12f, 0.72f, 0.95f);
    pushLimb(m, {0, 0.42f, 0}, {0, 0.62f, 0}, 0.55f, 0.55f, {1.00f, 0.82f, 0.12f}, 14, 0.0f, 0.35f, 0.75f, 1.0f);
    pushLimb(m, {0, 0.92f, 0}, {0, 1.08f, 0}, 0.55f, 0.55f, {1.00f, 0.82f, 0.12f}, 14, 0.0f, 0.35f, 0.75f, 1.0f);
    return m;
}

MeshData MeshBuilder::buildCrate() {
    MeshData m;
    // Reinforced military drop crate with glowing gold trim
    pushBox(m, {0, 0.72f, 0}, {0.72f, 0.72f, 0.72f}, {0.58f, 0.38f, 0.16f}, 0.0f, 0.0f, 0.35f, 0.95f);
    pushBox(m, {0, 0.72f, 0}, {0.76f, 0.12f, 0.76f}, {0.98f, 0.80f, 0.18f}, 6.0f, 0.65f, 0.85f, 1.0f);
    pushBox(m, {0, 0.72f, 0}, {0.14f, 0.76f, 0.76f}, {0.22f, 0.24f, 0.28f}, 0.0f, 0.0f, 0.8f, 1.0f);
    pushBox(m, {0, 0.72f, 0}, {0.76f, 0.76f, 0.14f}, {0.22f, 0.24f, 0.28f}, 0.0f, 0.0f, 0.8f, 1.0f);
    return m;
}

MeshData MeshBuilder::buildTurretBase() {
    MeshData m;
    pushLimb(m, {0, 0.0f, 0}, {0, 0.95f, 0}, 0.68f, 0.38f, {0.28f, 0.32f, 0.38f}, 10, 0.0f, 0.0f, 0.8f, 0.9f);
    pushBox(m, {0, 0.95f, 0}, {0.42f, 0.12f, 0.42f}, {0.96f, 0.72f, 0.14f}, 0.0f, 0.3f, 0.85f, 1.0f);
    return m;
}

MeshData MeshBuilder::buildTurretHead() {
    MeshData m;
    pushBox(m, {0, 1.28f, 0}, {0.40f, 0.26f, 0.46f}, {0.20f, 0.56f, 0.88f}, 0.0f, 0.0f, 0.85f, 1.0f);
    pushBox(m, {0, 1.44f, 0.18f}, {0.22f, 0.10f, 0.12f}, {0.22f, 0.95f, 1.0f}, 6.0f, 1.5f, 0.95f, 1.0f);
    for (int side : {-1, 1}) {
        pushLimb(m, {side * 0.18f, 1.26f, 0.38f}, {side * 0.18f, 1.26f, 1.38f},
                 0.06f, 0.05f, {0.62f, 0.66f, 0.74f}, 8, 0.0f, 0.0f, 0.95f, 1.0f);
    }
    return m;
}

MeshData MeshBuilder::buildDrone() {
    MeshData m;
    pushEllipsoid(m, {0, 0, 0}, {0.42f, 0.22f, 0.48f}, {0.18f, 0.72f, 0.95f}, 10, 6, 0.0f, 0.2f, 0.88f, 1.0f);
    pushEllipsoid(m, {0, -0.05f, 0.38f}, {0.14f, 0.12f, 0.12f}, {0.3f, 1.0f, 1.0f}, 8, 5, 6.0f, 1.7f, 0.9f, 1.0f);
    for (int sx : {-1, 1}) {
        for (int sz : {-1, 1}) {
            pushLimb(m, {0, 0.05f, 0}, {sx * 0.65f, 0.12f, sz * 0.55f}, 0.045f, 0.04f, {0.24f, 0.28f, 0.34f}, 6, 0.0f, 0.0f, 0.8f, 0.95f);
            pushLimb(m, {sx * 0.65f, 0.12f, sz * 0.55f}, {sx * 0.65f, 0.18f, sz * 0.55f}, 0.26f, 0.26f, {0.75f, 0.92f, 1.0f}, 10, 6.0f, 0.8f, 0.9f, 1.0f);
        }
    }
    return m;
}

MeshData MeshBuilder::buildBarricadeWall() {
    MeshData m;
    // Heavy Jersey Concrete Barriers spanning the highway with hazard stripes!
    for (int i = -4; i <= 4; ++i) {
        float x = i * 2.15f;
        pushBox(m, {x, 0.55f, 0.0f}, {0.98f, 0.55f, 0.45f}, {0.42f, 0.44f, 0.46f}, 0.0f, 0.0f, 0.25f, 0.92f);
        pushBox(m, {x, 1.05f, 0.0f}, {0.96f, 0.14f, 0.30f}, {0.96f, 0.74f, 0.12f}, 0.0f, 0.45f, 0.65f, 1.0f);
    }
    return m;
}

MeshData MeshBuilder::buildWreckedCar() {
    MeshData m;
    Vec3 rust = {0.36f, 0.24f, 0.20f};
    Vec3 dark = {0.14f, 0.14f, 0.16f};
    pushBox(m, {0, 0.52f, 0}, {0.98f, 0.42f, 2.05f}, rust, 0.0f, 0.0f, 0.38f, 0.88f);
    pushBox(m, {0, 1.04f, -0.18f}, {0.84f, 0.36f, 1.05f}, rust * 0.9f, 0.0f, 0.0f, 0.35f, 0.94f);
    pushBox(m, {0, 1.04f, 0.88f}, {0.78f, 0.26f, 0.06f}, dark, 0.0f, 0.0f, 0.6f, 0.8f, -0.35f, 0.0f);
    for (int sx : {-1, 1}) {
        for (int sz : {-1, 1}) {
            pushLimb(m, {sx * 0.85f, 0.32f, sz * 1.25f}, {sx * 1.08f, 0.32f, sz * 1.25f}, 0.32f, 0.32f, dark, 8, 0.0f, 0.0f, 0.25f, 0.75f);
        }
    }
    return m;
}

MeshData MeshBuilder::buildStreetLamp() {
    MeshData m;
    Vec3 pole = {0.28f, 0.30f, 0.34f};
    pushLimb(m, {0, 0.0f, 0}, {0, 6.2f, 0}, 0.16f, 0.10f, pole, 8, 0.0f, 0.0f, 0.72f, 0.9f);
    pushLimb(m, {0, 6.1f, 0}, {1.65f, 6.1f, 0}, 0.08f, 0.07f, pole, 6, 0.0f, 0.0f, 0.72f, 0.95f);
    pushBox(m, {1.65f, 5.98f, 0}, {0.36f, 0.10f, 0.22f}, {1.0f, 0.90f, 0.62f}, 6.0f, 1.85f, 0.9f, 1.0f);
    return m;
}

MeshData MeshBuilder::buildGateFrame() {
    MeshData m;
    Vec3 frame = {0.22f, 0.26f, 0.34f};
    // Twin vertical holographic projector pylons + top arch bar (unit width = 2.0, scaled by gate.halfWidth)
    pushBox(m, {-1.0f, 1.65f, 0.0f}, {0.07f, 1.65f, 0.16f}, frame, 0.0f, 0.0f, 0.85f, 0.95f);
    pushBox(m, { 1.0f, 1.65f, 0.0f}, {0.07f, 1.65f, 0.16f}, frame, 0.0f, 0.0f, 0.85f, 0.95f);
    pushBox(m, { 0.0f, 3.28f, 0.0f}, {1.05f, 0.16f, 0.18f}, {0.88f, 0.92f, 0.98f}, 6.0f, 0.6f, 0.9f, 1.0f);
    return m;
}

MeshData MeshBuilder::buildUnitQuadXZ() {
    MeshData m;
    m.vertices = {
        {-0.5f, 0.0f, -0.5f,  0,1,0,  1,1,1,  0,0,0,1},
        { 0.5f, 0.0f, -0.5f,  0,1,0,  1,1,1,  0,0,0,1},
        { 0.5f, 0.0f,  0.5f,  0,1,0,  1,1,1,  0,0,0,1},
        {-0.5f, 0.0f,  0.5f,  0,1,0,  1,1,1,  0,0,0,1}
    };
    m.indices = {0, 2, 1, 0, 3, 2};
    return m;
}

MeshData MeshBuilder::buildProjectileMesh() {
    MeshData m;
    // Sleek glowing high-velocity tracer streak elongated along +Z
    pushEllipsoid(m, {0, 0, 0}, {0.065f, 0.065f, 0.88f}, {1.0f, 0.92f, 0.58f}, 7, 5, 0.0f, 1.9f, 0.9f, 1.0f);
    return m;
}

} // namespace hz
