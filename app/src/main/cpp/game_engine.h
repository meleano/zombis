#pragma once

#include "types.h"
#include "spatial_grid.h"
#include "audio_engine.h"
#include <vector>

namespace hz {

class GameEngine {
public:
    GameEngine();

    void initAudio();
    void pauseAudio();
    void resumeAudio();
    void setAudioSettings(bool sfx, bool music);
    void playAchievementSound();

    void configureUpgrades(const PlayerUpgrades& upg);
    void startGame(GameMode mode, int chapter, int chaosMult);
    void startMenuDemo();
    void setPaused(bool paused);
    void setTacticalCamera(bool tactical);
    void setQuality(QualityLevel q);

    // Controls
    void setPlayerTargetNormX(float normX); // -1..+1 across road
    void addPlayerDeltaNormX(float deltaNormX);
    void triggerMerge();
    void triggerUltimate();
    void triggerChaosSurge(int extraCount);
    void selectActiveWeapon(int weaponIdx);

    void update(float dt);
    void consumeHudState(HudState& out);

    // Read-only access for Renderer
    const EnemyPool& enemies() const { return enemies_; }
    const std::vector<SquadUnit>& squad() const { return squad_; }
    const std::vector<MultiplierGate>& gates() const { return gates_; }
    const std::vector<Barrel>& barrels() const { return barrels_; }
    const std::vector<SupplyCrate>& crates() const { return crates_; }
    const std::vector<Turret>& turrets() const { return turrets_; }
    const std::vector<Drone>& drones() const { return drones_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    const std::vector<Particle>& particles() const { return particles_; }
    const std::vector<LightningArc>& lightningArcs() const { return lightningArcs_; }
    const std::vector<FloatingNumber>& floatingNumbers() const { return floatingNumbers_; }

    const BiomePalette& currentBiome() const;
    float roadScroll() const { return roadScroll_; }
    float playerCenterX() const { return playerX_; }
    float vehicleX() const { return vehicleX_; }
    float vehicleYaw() const { return vehicleYaw_; }
    float vehicleTurretYaw() const { return vehicleTurretYaw_; }
    bool vehicleAlive() const { return upgrades_.selectedVehicle > 0 && vehicleHp_ > 0.0f; }
    VehicleType vehicleType() const { return static_cast<VehicleType>(upgrades_.selectedVehicle); }
    float screenShake() const { return screenShake_; }
    float orbitalBeamTimer() const { return orbitalBeamTimer_; }
    float orbitalBeamX() const { return orbitalBeamX_; }
    float orbitalBeamZ() const { return orbitalBeamZ_; }
    float cryoFlashTimer() const { return cryoFlashTimer_; }
    float shieldTimer() const { return shieldTimer_; }
    bool tacticalCamera() const { return tacticalCamera_; }
    bool barricadeActive() const { return barricadeActive_; }
    float barricadeHpPct() const { return barricadeMaxHp_ > 0 ? clampf(barricadeHp_ / barricadeMaxHp_, 0.0f, 1.0f) : 0.0f; }
    QualityLevel quality() const { return quality_; }
    int effectiveLodLevel() const { return autoLodLevel_; }
    float simTime() const { return simTime_; }
    bool isMenuDemo() const { return menuDemo_; }
    int currentChapter() const { return chapter_; }
    void reportFrameFps(int fps);

private:
    AudioEngine audio_;
    FastRng rng_;
    SpatialGrid grid_;
    PlayerUpgrades upgrades_;

    GameMode mode_ = GameMode::CAMPAIGN;
    QualityLevel quality_ = QualityLevel::HIGH;
    int chapter_ = 1;
    int chaosMultiplier_ = 1;
    bool menuDemo_ = true;
    int runState_ = 0; // 0=menu, 1=playing, 2=paused, 3=victory, 4=defeat
    bool tacticalCamera_ = false;
    int currentFps_ = 60;
    int autoLodLevel_ = 0;
    float lowFpsAccum_ = 0.0f;

    float simTime_ = 0.0f;
    float runDuration_ = 0.0f;
    float roadScroll_ = 0.0f;
    float routeDistance_ = 0.0f;
    float routeLength_ = 320.0f;
    float scrollSpeed_ = 7.5f;

    // Player / Squad
    float playerX_ = 0.0f;
    float targetPlayerX_ = 0.0f;
    int logicalSquadCount_ = 6;
    int activeWeapon_ = 0;
    int mergeCount_ = 0;
    float shieldTimer_ = 0.0f;

    // Escort Vehicle (Z Route)
    float vehicleX_ = 0.0f;
    float vehicleYaw_ = 0.0f;
    float vehicleTurretYaw_ = 0.0f;
    float vehicleHp_ = 300.0f;
    float vehicleMaxHp_ = 300.0f;
    float vehicleFireCd_ = 0.0f;

    // Barricade Defense
    bool barricadeActive_ = false;
    float barricadeHp_ = 1000.0f;
    float barricadeMaxHp_ = 1000.0f;

    // Waves & Spawners
    int currentWave_ = 1;
    float waveTimer_ = 0.0f;
    float enemySpawnAccum_ = 0.0f;
    float gateSpawnTimer_ = 4.5f;
    float propSpawnTimer_ = 2.5f;
    bool bossSpawned_ = false;
    bool bossEnraged_ = false;
    int bossIndex_ = -1;

    // Ultimates & FX
    float ultimateCharge_ = 0.25f;
    float orbitalBeamTimer_ = 0.0f;
    float orbitalBeamX_ = 0.0f;
    float orbitalBeamZ_ = 16.0f;
    float cryoFlashTimer_ = 0.0f;
    float screenShake_ = 0.0f;
    float napalmTimer_ = 0.0f;
    int napalmStrikesLeft_ = 0;

    // Run stats
    int totalKills_ = 0;
    int peakEnemies_ = 0;
    int gatesPassed_ = 0;
    int barrelsExploded_ = 0;
    int bossesKilled_ = 0;
    int scrapEarned_ = 0;
    int coresEarned_ = 0;
    int xpEarned_ = 0;
    int damageTakenCount_ = 0;
    int pendingEventFlags_ = 0;

    // World Entities
    EnemyPool enemies_;
    std::vector<SquadUnit> squad_;
    std::vector<MultiplierGate> gates_;
    std::vector<Barrel> barrels_;
    std::vector<SupplyCrate> crates_;
    std::vector<Turret> turrets_;
    std::vector<Drone> drones_;
    std::vector<Projectile> projectiles_;
    std::vector<Particle> particles_;
    std::vector<LightningArc> lightningArcs_;
    std::vector<FloatingNumber> floatingNumbers_;

    // Helpers
    void resetWorld();
    void spawnSquadTroopers(int count, uint8_t tier = 1);
    void removeSquadTroopers(int count);
    void rebuildSquadFormation();
    bool canMergeSquad() const;
    void performAutoMergeIfCrowded();
    void applyGate(const MultiplierGate& gate);
    void spawnEnemyWaveBurst(int count, bool allowSpecials);
    void spawnEnemy(EnemyType type, float x, float z, float hpScale);
    void spawnBoss();
    void spawnGatePair();
    void spawnRoadProps();

    void updateSquad(float dt);
    void updateVehicle(float dt);
    void updateTurretsAndDrones(float dt);
    void updateUltimates(float dt);
    void updateGatesAndProps(float dt);
    void updateProjectiles(float dt);
    void updateEnemies(float dt);
    void updateParticles(float dt);

    void fireWeaponFrom(float ox, float oz, int weaponIdx, float damageMult, float recoilBoost);
    void explodeAt(float x, float z, float radius, float damage, bool chainBarrels);
    void damageEnemy(size_t idx, float dmg, float knockback, bool burn, bool freeze);
    void spawnParticles(float x, float y, float z, int count, float r, float g, float b,
                        float speed, float size, float life, bool additive);
    void spawnFloatingNum(float x, float y, float z, int val, uint8_t style);
    int findNearestEnemy(float x, float z, float maxRange) const;
    float weaponBaseDamage(WeaponType w) const;
    float weaponFireInterval(WeaponType w) const;
};

} // namespace hz
