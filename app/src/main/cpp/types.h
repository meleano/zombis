#pragma once

#include "math3d.h"
#include <cstdint>
#include <vector>

namespace hz {

constexpr float ROAD_HALF_WIDTH = 9.5f;
constexpr float PLAYER_Z = 0.0f;
constexpr float SPAWN_Z_MIN = 48.0f;
constexpr float SPAWN_Z_MAX = 82.0f;
constexpr float DESPAWN_Z = -10.0f;

enum class GameMode : int {
    CAMPAIGN = 0,
    ENDLESS = 1,
    CHAOS = 2
};

enum class QualityLevel : int {
    LOW = 0,
    MEDIUM = 1,
    HIGH = 2,
    ULTRA = 3
};

enum class EnemyType : uint8_t {
    WALKER = 0,
    RUNNER = 1,
    SPITTER = 2,
    EXPLODER = 3,
    BRUTE = 4,
    STALKER = 5,
    BOSS = 6,
    COUNT = 7
};

enum class WeaponType : uint8_t {
    RIFLE = 0,
    SHOTGUN = 1,
    MINIGUN = 2,
    FLAMETHROWER = 3,
    ROCKET = 4,
    TESLA = 5,
    COUNT = 6
};

enum class VehicleType : uint8_t {
    NONE = 0,
    BUGGY = 1,
    APC = 2,
    TANK = 3,
    COUNT = 4
};

enum class HeroType : uint8_t {
    NAPALM = 0,
    CRYO = 1,
    DRONES = 2,
    ORBITAL = 3,
    COUNT = 4
};

enum class GateOp : uint8_t {
    ADD = 0,
    MUL = 1,
    SUB = 2,
    DIV = 3
};

enum class CrateRewardType : uint8_t {
    WEAPON = 0,
    TROOPS = 1,
    SHIELD = 2,
    TURRET = 3
};

struct BiomePalette {
    Vec3 skyTop;
    Vec3 skyHorizon;
    Vec3 fogColor;
    Vec3 sunDir;
    Vec3 sunColor;
    Vec3 ambientSky;
    Vec3 ambientGround;
    Vec3 roadColor;
    Vec3 shoulderColor;
    Vec3 stripeColor;
    Vec3 accentGlow;
    float fogDensity;
};

struct PlayerUpgrades {
    int squadStartSize = 6;
    int damageLevel = 1;
    int fireRateLevel = 1;
    int healthLevel = 1;
    int vehicleLevel = 1;
    int heroLevel = 1;
    int selectedWeapon = 0;
    int selectedVehicle = 1; // Buggy by default once unlocked, 0 = none
    int selectedHero = 0;
    int weaponUnlockedMask = 1; // bitmask of 6 weapons
    float achievementDamageBonus = 1.0f;
    float achievementHpBonus = 1.0f;
    float achievementScrapBonus = 1.0f;
};

struct SquadUnit {
    float x = 0.0f;
    float z = 0.0f;
    float targetX = 0.0f;
    float targetZ = 0.0f;
    float hp = 100.0f;
    float maxHp = 100.0f;
    float fireCooldown = 0.0f;
    float animPhase = 0.0f;
    float hitFlash = 0.0f;
    float recoil = 0.0f;
    uint8_t tier = 1; // 1=Trooper, 2=Elite, 3=Heavy, 4=Mech
    uint8_t weapon = 0;
    bool alive = true;
};

struct MultiplierGate {
    float x = 0.0f;
    float z = 0.0f;
    float halfWidth = 4.2f;
    GateOp op = GateOp::ADD;
    int value = 5;
    int hitsToUpgrade = 4;
    int hitAccum = 0;
    float flash = 0.0f;
    bool triggered = false;
    bool alive = true;
};

struct Barrel {
    float x = 0.0f;
    float z = 0.0f;
    float hp = 40.0f;
    float maxHp = 40.0f;
    float radius = 0.85f;
    float flash = 0.0f;
    bool alive = true;
};

struct SupplyCrate {
    float x = 0.0f;
    float z = 0.0f;
    float hp = 85.0f;
    float maxHp = 85.0f;
    CrateRewardType rewardType = CrateRewardType::WEAPON;
    int rewardParam = 1; // weapon index or troop count
    float flash = 0.0f;
    bool alive = true;
};

struct Turret {
    float x = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float fireCooldown = 0.0f;
    float lifetime = 18.0f;
    float maxLifetime = 18.0f;
    bool alive = true;
};

struct Drone {
    float x = 0.0f;
    float y = 3.2f;
    float z = 0.0f;
    float angle = 0.0f;
    float fireCooldown = 0.0f;
    float lifetime = 9.0f;
    bool alive = true;
};

struct Projectile {
    float x = 0.0f, y = 0.8f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float damage = 15.0f;
    float radius = 0.25f;
    float life = 1.6f;
    float splashRadius = 0.0f;
    uint8_t weapon = 0;
    uint8_t pierceLeft = 0;
    bool fromEnemy = false;
    bool alive = true;
};

struct Particle {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float r = 1.0f, g = 0.6f, b = 0.1f, a = 1.0f;
    float size = 0.35f;
    float life = 0.5f;
    float maxLife = 0.5f;
    float gravity = 12.0f;
    bool additive = false;
};

struct LightningArc {
    Vec3 start;
    Vec3 end;
    float life = 0.14f;
};

struct FloatingNumber {
    float worldX = 0.0f;
    float worldY = 1.8f;
    float worldZ = 0.0f;
    int value = 0;
    uint8_t style = 0; // 0=damage, 1=crit, 2=gate+, 3=gate-, 4=merge, 5=weapon
    float life = 0.7f;
};

// SoA Enemy Pool — zero artificial cap! Dynamically grows to tens of thousands.
struct EnemyPool {
    std::vector<float> x;
    std::vector<float> z;
    std::vector<float> vx;
    std::vector<float> vz;
    std::vector<float> hp;
    std::vector<float> maxHp;
    std::vector<float> speed;
    std::vector<float> radius;
    std::vector<float> animPhase;
    std::vector<float> hitFlash;
    std::vector<float> freezeTimer;
    std::vector<float> burnTimer;
    std::vector<float> attackCooldown;
    std::vector<float> yaw;
    std::vector<uint8_t> type;

    size_t count = 0;

    void clear() {
        x.clear(); z.clear(); vx.clear(); vz.clear();
        hp.clear(); maxHp.clear(); speed.clear(); radius.clear();
        animPhase.clear(); hitFlash.clear(); freezeTimer.clear();
        burnTimer.clear(); attackCooldown.clear(); yaw.clear();
        type.clear();
        count = 0;
    }

    void reserve(size_t n) {
        x.reserve(n); z.reserve(n); vx.reserve(n); vz.reserve(n);
        hp.reserve(n); maxHp.reserve(n); speed.reserve(n); radius.reserve(n);
        animPhase.reserve(n); hitFlash.reserve(n); freezeTimer.reserve(n);
        burnTimer.reserve(n); attackCooldown.reserve(n); yaw.reserve(n);
        type.reserve(n);
    }

    size_t add(float px, float pz, float maxHp_, float speed_, float radius_,
               float phase_, EnemyType t) {
        x.push_back(px);
        z.push_back(pz);
        vx.push_back(0.0f);
        vz.push_back(-speed_);
        hp.push_back(maxHp_);
        maxHp.push_back(maxHp_);
        speed.push_back(speed_);
        radius.push_back(radius_);
        animPhase.push_back(phase_);
        hitFlash.push_back(0.0f);
        freezeTimer.push_back(0.0f);
        burnTimer.push_back(0.0f);
        attackCooldown.push_back(0.4f);
        yaw.push_back(PI);
        type.push_back(static_cast<uint8_t>(t));
        count = x.size();
        return count - 1;
    }

    // O(1) swap-and-pop removal keeps SoA tightly packed for cache & instancing
    void removeSwap(size_t idx) {
        size_t last = count - 1;
        if (idx != last) {
            x[idx] = x[last];
            z[idx] = z[last];
            vx[idx] = vx[last];
            vz[idx] = vz[last];
            hp[idx] = hp[last];
            maxHp[idx] = maxHp[last];
            speed[idx] = speed[last];
            radius[idx] = radius[last];
            animPhase[idx] = animPhase[last];
            hitFlash[idx] = hitFlash[last];
            freezeTimer[idx] = freezeTimer[last];
            burnTimer[idx] = burnTimer[last];
            attackCooldown[idx] = attackCooldown[last];
            yaw[idx] = yaw[last];
            type[idx] = type[last];
        }
        x.pop_back(); z.pop_back(); vx.pop_back(); vz.pop_back();
        hp.pop_back(); maxHp.pop_back(); speed.pop_back(); radius.pop_back();
        animPhase.pop_back(); hitFlash.pop_back(); freezeTimer.pop_back();
        burnTimer.pop_back(); attackCooldown.pop_back(); yaw.pop_back();
        type.pop_back();
        count = x.size();
    }
};

// Packed GPU instance attributes (32 bytes per instance -> 20,000 zombies = 640 KB!)
struct alignas(16) InstanceData {
    float posX, posY, posZ, scale;
    float yaw, animPhase, hitFlash, flags; // flags: packed freeze/burn/tier/variant
};

// HUD snapshot sent from C++ to Kotlin each frame (fixed compact struct)
struct HudState {
    int running = 0;         // 0=menu/idle, 1=playing, 2=paused, 3=victory, 4=defeat
    int activeEnemies = 0;
    int peakEnemies = 0;
    int totalKills = 0;
    int squadCount = 0;      // logical effective soldier power count
    int visualUnits = 0;     // rendered soldier models
    int highestTier = 1;
    int currentWave = 1;
    int currentChapter = 1;
    int activeWeapon = 0;
    int canMerge = 0;
    int mergeCount = 0;
    int gatesPassed = 0;
    int barrelsExploded = 0;
    int bossesKilled = 0;
    int scrapEarned = 0;
    int coresEarned = 0;
    int xpEarned = 0;
    int damageTakenCount = 0;
    int tacticalCam = 0;
    int fps = 60;
    int lodLevel = 0;        // 0=full detail, 1=auto-LOD active
    int barricadePhase = 0;
    int activeTurrets = 0;
    int chaosMultiplier = 1;

    float squadHpPct = 1.0f;
    float routeProgress = 0.0f; // 0..1
    float bossHpPct = 0.0f;     // >0 when boss active
    float ultimateCharge = 0.0f; // 0..1
    float vehicleHpPct = 1.0f;
    float runDurationSec = 0.0f;
    float barricadeHpPct = 1.0f;

    // Event flags pulsed once to Kotlin (bitmask for haptics/UI popups)
    // bit 0: merge, bit 1: boss spawn, bit 2: boss killed, bit 3: weapon pickup,
    // bit 4: gate positive, bit 5: gate negative, bit 6: barrel boom, bit 7: barricade start
    int eventFlags = 0;
};

} // namespace hz
