#pragma once

#include "math3d.h"
#include "types.h"
#include <GLES3/gl3.h>
#include <vector>
#include <cstdint>

namespace hz {

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b;
    // partId (0..6 for GPU articulation), emissive (0..2), specStrength (0..1), ao (0.3..1)
    float partId, emissive, spec, ao;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

struct GpuMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;

    void upload(const MeshData& data);
    void destroy();
};

class MeshBuilder {
public:
    // High-detail sculpted LOD0 + fast LOD1 meshes for all 7 enemy archetypes
    static MeshData buildEnemyMesh(EnemyType type, bool highDetail);

    // Articulated military squad units (Tier 1 Trooper, Tier 2 Elite, Tier 3 Heavy, Tier 4 Cyber-Mech)
    static MeshData buildSquadMesh(int tier);

    // Armored escort vehicles (1=Buggy, 2=APC, 3=Tank) hull + turret
    static MeshData buildVehicleHull(VehicleType type);
    static MeshData buildVehicleTurret(VehicleType type);

    // Battlefield props & structures
    static MeshData buildBarrel();
    static MeshData buildCrate();
    static MeshData buildTurretBase();
    static MeshData buildTurretHead();
    static MeshData buildDrone();
    static MeshData buildBarricadeWall();
    static MeshData buildWreckedCar();
    static MeshData buildStreetLamp();
    static MeshData buildGateFrame();
    static MeshData buildUnitQuadXZ(); // Contact shadow / decals
    static MeshData buildProjectileMesh();
};

} // namespace hz
