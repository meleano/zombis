#include "game_engine.h"
#include <cmath>
#include <algorithm>

namespace hz {

static const BiomePalette BIOMES[5] = {
    // 0: Autopista en Ruinas (Warm sunlit apocalyptic highway)
    {
        {0.22f, 0.44f, 0.72f}, {0.82f, 0.68f, 0.50f}, {0.68f, 0.58f, 0.46f},
        normalize({0.55f, 0.85f, 0.42f}), {1.05f, 0.96f, 0.84f},
        {0.42f, 0.52f, 0.66f}, {0.26f, 0.22f, 0.18f},
        {0.19f, 0.20f, 0.23f}, {0.42f, 0.34f, 0.25f}, {0.95f, 0.78f, 0.18f},
        {0.25f, 0.78f, 1.0f}, 0.0095f
    },
    // 1: Puente Colapsado (Golden-crimson dramatic sunset)
    {
        {0.18f, 0.14f, 0.34f}, {0.92f, 0.42f, 0.22f}, {0.62f, 0.30f, 0.24f},
        normalize({-0.65f, 0.52f, 0.55f}), {1.12f, 0.68f, 0.42f},
        {0.48f, 0.32f, 0.40f}, {0.24f, 0.16f, 0.14f},
        {0.17f, 0.17f, 0.20f}, {0.32f, 0.22f, 0.20f}, {0.98f, 0.74f, 0.20f},
        {1.0f, 0.48f, 0.16f}, 0.0115f
    },
    // 2: Distrito Industrial (High-contrast twilight with neon lamps)
    {
        {0.05f, 0.09f, 0.18f}, {0.16f, 0.25f, 0.38f}, {0.10f, 0.15f, 0.24f},
        normalize({0.35f, 0.90f, -0.25f}), {0.72f, 0.86f, 1.10f},
        {0.22f, 0.32f, 0.48f}, {0.12f, 0.14f, 0.18f},
        {0.14f, 0.16f, 0.20f}, {0.20f, 0.22f, 0.26f}, {0.25f, 0.88f, 1.0f},
        {0.15f, 0.92f, 0.95f}, 0.0125f
    },
    // 3: Desierto Militar (Scorching ochre sandstorm)
    {
        {0.58f, 0.42f, 0.22f}, {0.94f, 0.72f, 0.40f}, {0.78f, 0.58f, 0.34f},
        normalize({0.68f, 0.74f, 0.30f}), {1.15f, 0.94f, 0.68f},
        {0.58f, 0.48f, 0.32f}, {0.36f, 0.26f, 0.16f},
        {0.24f, 0.22f, 0.20f}, {0.64f, 0.48f, 0.28f}, {0.96f, 0.85f, 0.40f},
        {1.0f, 0.62f, 0.15f}, 0.012f
    },
    // 4: Zona Cero (Radioactive emerald & dark violet night)
    {
        {0.06f, 0.05f, 0.14f}, {0.14f, 0.32f, 0.24f}, {0.09f, 0.20f, 0.17f},
        normalize({-0.30f, 0.88f, 0.38f}), {0.68f, 1.08f, 0.82f},
        {0.18f, 0.36f, 0.28f}, {0.12f, 0.10f, 0.18f},
        {0.13f, 0.15f, 0.15f}, {0.16f, 0.22f, 0.18f}, {0.35f, 1.0f, 0.45f},
        {0.28f, 1.0f, 0.42f}, 0.013f
    }
};

GameEngine::GameEngine() {
    rng_.seed(0x7051B1E5u);
    enemies_.reserve(4096);
    squad_.reserve(128);
    projectiles_.reserve(1024);
    particles_.reserve(2048);
    startMenuDemo();
}

void GameEngine::initAudio() { audio_.start(); }
void GameEngine::pauseAudio() { audio_.stop(); }
void GameEngine::resumeAudio() { audio_.start(); }
void GameEngine::setAudioSettings(bool sfx, bool music) {
    audio_.setSfxEnabled(sfx);
    audio_.setMusicEnabled(music);
}
void GameEngine::playAchievementSound() { audio_.play(SoundId::ACHIEVEMENT, 1.0f, 1.0f); }

const BiomePalette& GameEngine::currentBiome() const {
    int idx = (chapter_ - 1) % 5;
    if (idx < 0) idx = 0;
    return BIOMES[idx];
}

void GameEngine::configureUpgrades(const PlayerUpgrades& upg) {
    upgrades_ = upg;
    if (upgrades_.squadStartSize < 3) upgrades_.squadStartSize = 3;
    if (upgrades_.damageLevel < 1) upgrades_.damageLevel = 1;
    if (upgrades_.fireRateLevel < 1) upgrades_.fireRateLevel = 1;
    if (upgrades_.healthLevel < 1) upgrades_.healthLevel = 1;
    if (upgrades_.vehicleLevel < 1) upgrades_.vehicleLevel = 1;
    if (upgrades_.heroLevel < 1) upgrades_.heroLevel = 1;
}

void GameEngine::resetWorld() {
    enemies_.clear();
    squad_.clear();
    gates_.clear();
    barrels_.clear();
    crates_.clear();
    turrets_.clear();
    drones_.clear();
    projectiles_.clear();
    particles_.clear();
    lightningArcs_.clear();
    floatingNumbers_.clear();

    simTime_ = 0.0f;
    runDuration_ = 0.0f;
    roadScroll_ = 0.0f;
    routeDistance_ = 0.0f;
    playerX_ = 0.0f;
    targetPlayerX_ = 0.0f;
    vehicleX_ = 2.6f;
    vehicleYaw_ = 0.0f;
    vehicleTurretYaw_ = 0.0f;
    barricadeActive_ = false;
    bossSpawned_ = false;
    bossEnraged_ = false;
    bossIndex_ = -1;
    currentWave_ = 1;
    waveTimer_ = 0.0f;
    enemySpawnAccum_ = 0.0f;
    gateSpawnTimer_ = 3.2f;
    propSpawnTimer_ = 1.8f;
    ultimateCharge_ = 0.35f;
    orbitalBeamTimer_ = 0.0f;
    cryoFlashTimer_ = 0.0f;
    shieldTimer_ = 0.0f;
    screenShake_ = 0.0f;
    napalmTimer_ = 0.0f;
    napalmStrikesLeft_ = 0;
    mergeCount_ = 0;
    totalKills_ = 0;
    peakEnemies_ = 0;
    gatesPassed_ = 0;
    barrelsExploded_ = 0;
    bossesKilled_ = 0;
    scrapEarned_ = 0;
    coresEarned_ = 0;
    xpEarned_ = 0;
    damageTakenCount_ = 0;
    pendingEventFlags_ = 0;
    logicalSquadCount_ = 0;
}

void GameEngine::startMenuDemo() {
    resetWorld();
    menuDemo_ = true;
    runState_ = 0;
    mode_ = GameMode::ENDLESS;
    chapter_ = 1;
    chaosMultiplier_ = 1;
    activeWeapon_ = upgrades_.selectedWeapon;
    scrollSpeed_ = 6.5f;

    spawnSquadTroopers(10, 1);
    spawnSquadTroopers(2, 2);
    vehicleMaxHp_ = 600.0f;
    vehicleHp_ = vehicleMaxHp_;

    // Populate an immediate dramatic approaching zombie horde for the live 3D title background!
    spawnEnemyWaveBurst(120, true);
    audio_.setInCombat(false);
    audio_.setIntensity(0.2f);
}

void GameEngine::startGame(GameMode mode, int chapter, int chaosMult) {
    resetWorld();
    menuDemo_ = false;
    runState_ = 1;
    mode_ = mode;
    chapter_ = std::max(1, chapter);
    chaosMultiplier_ = std::max(1, chaosMult);
    activeWeapon_ = upgrades_.selectedWeapon;
    routeLength_ = 280.0f + static_cast<float>(chapter_ - 1) * 55.0f;
    scrollSpeed_ = 7.4f;

    int startTroops = upgrades_.squadStartSize;
    if (mode_ == GameMode::CHAOS && chaosMultiplier_ >= 5) {
        startTroops += 8; // Give player fighting chance against massive instant Chaos hordes!
    }
    spawnSquadTroopers(startTroops, 1);

    float vehBaseHp = 260.0f + upgrades_.selectedVehicle * 160.0f;
    vehicleMaxHp_ = vehBaseHp * (1.0f + (upgrades_.vehicleLevel - 1) * 0.25f) * upgrades_.achievementHpBonus;
    vehicleHp_ = vehicleMaxHp_;

    barricadeMaxHp_ = 1200.0f + chapter_ * 350.0f;
    barricadeHp_ = barricadeMaxHp_;

    // Immediate opening wave so action begins on frame 1!
    int initialHorde = (mode_ == GameMode::CHAOS) ? (55 * chaosMultiplier_) : (28 + chapter_ * 10);
    spawnEnemyWaveBurst(initialHorde, chapter_ >= 2 || mode_ != GameMode::CAMPAIGN);
    spawnGatePair();
    spawnRoadProps();

    audio_.setInCombat(true);
    audio_.setIntensity(0.45f);
}

void GameEngine::setPaused(bool paused) {
    if (menuDemo_) return;
    if (runState_ == 1 && paused) {
        runState_ = 2;
        audio_.setInCombat(false);
    } else if (runState_ == 2 && !paused) {
        runState_ = 1;
        audio_.setInCombat(true);
    }
}

void GameEngine::setTacticalCamera(bool tactical) { tacticalCamera_ = tactical; }
void GameEngine::setQuality(QualityLevel q) { quality_ = q; }

void GameEngine::setPlayerTargetNormX(float normX) {
    targetPlayerX_ = clampf(normX, -1.0f, 1.0f) * (ROAD_HALF_WIDTH - 1.5f);
}

void GameEngine::addPlayerDeltaNormX(float deltaNormX) {
    targetPlayerX_ = clampf(targetPlayerX_ + deltaNormX * (ROAD_HALF_WIDTH * 2.1f),
                            -(ROAD_HALF_WIDTH - 1.5f), ROAD_HALF_WIDTH - 1.5f);
}

void GameEngine::selectActiveWeapon(int weaponIdx) {
    if (weaponIdx >= 0 && weaponIdx < static_cast<int>(WeaponType::COUNT)) {
        activeWeapon_ = weaponIdx;
        for (auto& u : squad_) u.weapon = static_cast<uint8_t>(activeWeapon_);
    }
}

void GameEngine::reportFrameFps(int fps) {
    currentFps_ = fps;
    // Adaptive visual LOD protects framerate WITHOUT ever capping enemy count!
    if (fps < 42 && enemies_.count > 900) {
        lowFpsAccum_ += 0.1f;
        if (lowFpsAccum_ > 1.0f) autoLodLevel_ = 1;
    } else if (fps > 52) {
        lowFpsAccum_ = std::max(0.0f, lowFpsAccum_ - 0.15f);
        if (lowFpsAccum_ <= 0.0f) autoLodLevel_ = 0;
    }
}

float GameEngine::weaponBaseDamage(WeaponType w) const {
    float dmgScale = (1.0f + (upgrades_.damageLevel - 1) * 0.22f) * upgrades_.achievementDamageBonus;
    switch (w) {
        case WeaponType::RIFLE:        return 19.0f * dmgScale;
        case WeaponType::SHOTGUN:      return 15.0f * dmgScale; // x5 pellets
        case WeaponType::MINIGUN:      return 12.5f * dmgScale; // ultra fast
        case WeaponType::FLAMETHROWER: return 11.5f * dmgScale; // piercing + burn
        case WeaponType::ROCKET:       return 62.0f * dmgScale; // huge splash AoE
        case WeaponType::TESLA:        return 34.0f * dmgScale; // chain lightning x6
        default:                       return 19.0f * dmgScale;
    }
}

float GameEngine::weaponFireInterval(WeaponType w) const {
    float rateDiv = 1.0f + (upgrades_.fireRateLevel - 1) * 0.12f;
    switch (w) {
        case WeaponType::RIFLE:        return 0.24f / rateDiv;
        case WeaponType::SHOTGUN:      return 0.52f / rateDiv;
        case WeaponType::MINIGUN:      return 0.085f / rateDiv;
        case WeaponType::FLAMETHROWER: return 0.10f / rateDiv;
        case WeaponType::ROCKET:       return 0.78f / rateDiv;
        case WeaponType::TESLA:        return 0.42f / rateDiv;
        default:                       return 0.24f / rateDiv;
    }
}

void GameEngine::spawnSquadTroopers(int count, uint8_t tier) {
    if (count <= 0) return;
    float hpScale = (1.0f + (upgrades_.healthLevel - 1) * 0.20f) * upgrades_.achievementHpBonus;
    float tierHpMult = (tier == 1) ? 1.0f : (tier == 2 ? 2.6f : (tier == 3 ? 6.0f : 15.0f));
    float unitHp = 65.0f * hpScale * tierHpMult;

    int tierWeight = (tier == 1) ? 1 : (tier == 2 ? 4 : (tier == 3 ? 16 : 64));
    logicalSquadCount_ += count * tierWeight;

    for (int i = 0; i < count; ++i) {
        SquadUnit u;
        u.x = playerX_ + rng_.range(-1.8f, 1.8f);
        u.z = PLAYER_Z + rng_.range(-1.5f, 1.5f);
        u.hp = unitHp;
        u.maxHp = unitHp;
        u.fireCooldown = rng_.range(0.0f, 0.25f);
        u.animPhase = rng_.range(0.0f, TWO_PI);
        u.tier = tier;
        u.weapon = static_cast<uint8_t>(activeWeapon_);
        u.alive = true;
        squad_.push_back(u);
    }

    performAutoMergeIfCrowded();
    rebuildSquadFormation();
}

void GameEngine::removeSquadTroopers(int count) {
    if (count <= 0 || squad_.empty()) return;
    // Sort lowest tier first so basic troops are lost before Mechs
    std::sort(squad_.begin(), squad_.end(), [](const SquadUnit& a, const SquadUnit& b) {
        return a.tier < b.tier;
    });
    int removed = 0;
    while (removed < count && squad_.size() > 1) {
        SquadUnit& u = squad_.front();
        int w = (u.tier == 1) ? 1 : (u.tier == 2 ? 4 : (u.tier == 3 ? 16 : 64));
        spawnParticles(u.x, 0.8f, u.z, 5, 0.9f, 0.2f, 0.15f, 4.0f, 0.22f, 0.35f, false);
        squad_.erase(squad_.begin());
        removed += w;
    }
    rebuildSquadFormation();
}

bool GameEngine::canMergeSquad() const {
    int counts[5] = {0, 0, 0, 0, 0};
    for (const auto& u : squad_) {
        if (u.alive && u.tier >= 1 && u.tier <= 3) counts[u.tier]++;
    }
    return counts[1] >= 4 || counts[2] >= 4 || counts[3] >= 4;
}

void GameEngine::performAutoMergeIfCrowded() {
    // Keep visual squad formation crisp (<68 units) by auto-promoting 4 lower-tier units into 1 higher-tier unit!
    while (squad_.size() > 64) {
        bool merged = false;
        for (uint8_t t = 1; t <= 3; ++t) {
            int found = 0;
            for (const auto& u : squad_) if (u.alive && u.tier == t) found++;
            if (found >= 4) {
                int toRemove = 4;
                float avgX = playerX_, avgZ = PLAYER_Z;
                for (auto it = squad_.begin(); it != squad_.end() && toRemove > 0;) {
                    if (it->alive && it->tier == t) {
                        avgX = it->x; avgZ = it->z;
                        it = squad_.erase(it);
                        toRemove--;
                    } else {
                        ++it;
                    }
                }
                SquadUnit promoted;
                float hpScale = (1.0f + (upgrades_.healthLevel - 1) * 0.20f) * upgrades_.achievementHpBonus;
                uint8_t nt = static_cast<uint8_t>(t + 1);
                float tierHpMult = (nt == 2 ? 2.6f : (nt == 3 ? 6.0f : 15.0f));
                promoted.x = avgX;
                promoted.z = avgZ;
                promoted.hp = 65.0f * hpScale * tierHpMult;
                promoted.maxHp = promoted.hp;
                promoted.tier = nt;
                promoted.weapon = static_cast<uint8_t>(activeWeapon_);
                promoted.animPhase = rng_.range(0.0f, TWO_PI);
                promoted.alive = true;
                squad_.push_back(promoted);
                mergeCount_++;
                merged = true;
                break;
            }
        }
        if (!merged) break;
    }
}

void GameEngine::triggerMerge() {
    if (runState_ != 1) return;
    bool didMerge = false;
    for (uint8_t t = 1; t <= 3; ++t) {
        int found = 0;
        for (const auto& u : squad_) if (u.alive && u.tier == t) found++;
        if (found >= 4) {
            int merges = found / 4;
            int toRemove = merges * 4;
            for (auto it = squad_.begin(); it != squad_.end() && toRemove > 0;) {
                if (it->alive && it->tier == t) {
                    it = squad_.erase(it);
                    toRemove--;
                } else {
                    ++it;
                }
            }
            uint8_t nt = static_cast<uint8_t>(t + 1);
            float hpScale = (1.0f + (upgrades_.healthLevel - 1) * 0.20f) * upgrades_.achievementHpBonus;
            float tierHpMult = (nt == 2 ? 2.8f : (nt == 3 ? 6.5f : 16.5f));
            for (int m = 0; m < merges; ++m) {
                SquadUnit u;
                u.x = playerX_ + rng_.range(-1.2f, 1.2f);
                u.z = PLAYER_Z + rng_.range(-0.8f, 0.8f);
                u.hp = 65.0f * hpScale * tierHpMult;
                u.maxHp = u.hp;
                u.tier = nt;
                u.weapon = static_cast<uint8_t>(activeWeapon_);
                u.animPhase = rng_.range(0.0f, TWO_PI);
                u.alive = true;
                squad_.push_back(u);
                mergeCount_++;
                spawnParticles(u.x, 1.1f, u.z, 18, 1.0f, 0.85f, 0.2f, 6.5f, 0.35f, 0.6f, true);
            }
            didMerge = true;
            break;
        }
    }

    if (didMerge) {
        audio_.play(SoundId::MERGE, 1.0f, 1.0f);
        screenShake_ = std::max(screenShake_, 0.30f);
        pendingEventFlags_ |= (1 << 0);
        spawnFloatingNum(playerX_, 2.6f, PLAYER_Z + 0.8f, mergeCount_, 4);
        rebuildSquadFormation();
    }
}

void GameEngine::rebuildSquadFormation() {
    // Recompute logical power count & pack into a tight military wedge formation
    int logical = 0;
    // Put highest tier (Mechs / Heavies) at the front center for epic visual presence!
    std::sort(squad_.begin(), squad_.end(), [](const SquadUnit& a, const SquadUnit& b) {
        return a.tier > b.tier;
    });

    const int n = static_cast<int>(squad_.size());
    int idx = 0;
    int ring = 0;
    while (idx < n) {
        int cols = (ring == 0) ? 1 : (3 + ring * 2);
        float zOff = -ring * 0.88f;
        int rowCount = std::min(cols, n - idx);
        float spacing = 0.88f;
        float startX = -0.5f * static_cast<float>(rowCount - 1) * spacing;
        for (int c = 0; c < rowCount; ++c) {
            SquadUnit& u = squad_[idx++];
            u.targetX = startX + c * spacing;
            u.targetZ = zOff;
            int w = (u.tier == 1) ? 1 : (u.tier == 2 ? 4 : (u.tier == 3 ? 16 : 64));
            logical += w;
        }
        ring++;
    }
    logicalSquadCount_ = logical;
}

void GameEngine::triggerUltimate() {
    if (runState_ != 1 || ultimateCharge_ < 1.0f) return;
    ultimateCharge_ = 0.0f;
    audio_.play(SoundId::ULTIMATE, 1.0f, 1.0f);
    screenShake_ = std::max(screenShake_, 0.65f);

    float heroMult = 1.0f + (upgrades_.heroLevel - 1) * 0.30f;
    HeroType hero = static_cast<HeroType>(upgrades_.selectedHero);

    switch (hero) {
        case HeroType::NAPALM:
            napalmStrikesLeft_ = 7;
            napalmTimer_ = 0.01f;
            break;
        case HeroType::CRYO: {
            cryoFlashTimer_ = 1.2f;
            float dmg = 95.0f * heroMult * upgrades_.achievementDamageBonus;
            for (size_t i = 0; i < enemies_.count; ) {
                if (enemies_.z[i] < 52.0f) {
                    enemies_.freezeTimer[i] = 5.5f;
                    size_t before = enemies_.count;
                    damageEnemy(i, dmg, 1.0f, false, true);
                    if (enemies_.count == before) ++i;
                } else {
                    ++i;
                }
            }
            spawnParticles(playerX_, 1.5f, 12.0f, 70, 0.35f, 0.88f, 1.0f, 14.0f, 0.5f, 0.9f, true);
            break;
        }
        case HeroType::DRONES: {
            for (int d = 0; d < 3; ++d) {
                Drone dr;
                dr.angle = d * (TWO_PI / 3.0f);
                dr.x = playerX_ + std::cos(dr.angle) * 3.0f;
                dr.z = PLAYER_Z + 2.0f + std::sin(dr.angle) * 2.0f;
                dr.y = 3.2f;
                dr.lifetime = 9.5f + upgrades_.heroLevel * 1.0f;
                dr.alive = true;
                drones_.push_back(dr);
            }
            break;
        }
        case HeroType::ORBITAL: {
            orbitalBeamTimer_ = 3.2f;
            orbitalBeamX_ = playerX_;
            orbitalBeamZ_ = 14.0f;
            break;
        }
        default: break;
    }
}

void GameEngine::triggerChaosSurge(int extraCount) {
    if (runState_ != 1) return;
    int n = std::max(10, extraCount);
    spawnEnemyWaveBurst(n, true);
    audio_.play(SoundId::BOSS_ROAR, 0.65f, 1.25f);
    screenShake_ = std::max(screenShake_, 0.35f);
}

void GameEngine::spawnEnemy(EnemyType type, float x, float z, float hpScale) {
    float hp = 32.0f;
    float spd = 5.4f;
    float rad = 0.44f;

    switch (type) {
        case EnemyType::WALKER:
            hp = 34.0f; spd = 5.2f + rng_.range(-0.5f, 0.6f); rad = 0.44f;
            break;
        case EnemyType::RUNNER:
            hp = 22.0f; spd = 9.2f + rng_.range(-0.4f, 0.9f); rad = 0.38f;
            break;
        case EnemyType::SPITTER:
            hp = 48.0f; spd = 4.6f; rad = 0.48f;
            break;
        case EnemyType::EXPLODER:
            hp = 42.0f; spd = 6.9f; rad = 0.56f;
            break;
        case EnemyType::BRUTE:
            hp = 210.0f; spd = 3.6f; rad = 0.78f;
            break;
        case EnemyType::STALKER:
            hp = 54.0f; spd = 8.4f; rad = 0.52f;
            break;
        case EnemyType::BOSS:
            hp = 14000.0f * (1.0f + (chapter_ - 1) * 0.85f);
            spd = 2.4f;
            rad = 2.15f;
            break;
        default: break;
    }

    enemies_.add(x, z, hp * hpScale, spd, rad, rng_.range(0.0f, TWO_PI), type);
}

void GameEngine::spawnEnemyWaveBurst(int count, bool allowSpecials) {
    float hpScale = 1.0f + (chapter_ - 1) * 0.32f + (currentWave_ - 1) * 0.14f;
    if (mode_ == GameMode::CHAOS && chaosMultiplier_ >= 5) {
        // Keep massive chaos waves exhilarating to mow through
        hpScale *= 0.85f;
    }

    // Spread spawn depth smoothly proportional to burst size so thousands form a terrifying deep sea
    float depthSpan = 16.0f + std::min(44.0f, static_cast<float>(count) * 0.025f);

    for (int i = 0; i < count; ++i) {
        float x = rng_.range(-(ROAD_HALF_WIDTH - 0.8f), ROAD_HALF_WIDTH - 0.8f);
        float z = SPAWN_Z_MIN + rng_.range(0.0f, depthSpan);
        EnemyType t = EnemyType::WALKER;

        if (allowSpecials) {
            float r = rng_.nextFloat();
            if (r < 0.50f)      t = EnemyType::WALKER;
            else if (r < 0.70f) t = EnemyType::RUNNER;
            else if (r < 0.80f) t = EnemyType::SPITTER;
            else if (r < 0.88f) t = EnemyType::EXPLODER;
            else if (r < 0.94f) t = EnemyType::STALKER;
            else                t = EnemyType::BRUTE;
        } else {
            t = (rng_.nextFloat() < 0.78f) ? EnemyType::WALKER : EnemyType::RUNNER;
        }
        spawnEnemy(t, x, z, hpScale);
    }

    if (static_cast<int>(enemies_.count) > peakEnemies_) {
        peakEnemies_ = static_cast<int>(enemies_.count);
    }
}

void GameEngine::spawnBoss() {
    // Scale Colossal Boss toughness with wave AND current squad firepower so it's always an epic showdown!
    float waveScale = 1.0f + (currentWave_ - 1) * 0.35f;
    float squadPowerScale = 1.0f + std::min(6.5f, static_cast<float>(logicalSquadCount_) * 0.038f)
                            * (1.0f + (upgrades_.damageLevel - 1) * 0.14f)
                            * upgrades_.achievementDamageBonus;
    float hpScale = waveScale * squadPowerScale;
    spawnEnemy(EnemyType::BOSS, 0.0f, SPAWN_Z_MIN + 6.0f, hpScale);
    bossSpawned_ = true;
    bossEnraged_ = false;
    audio_.play(SoundId::BOSS_ROAR, 1.0f, 0.90f);
    screenShake_ = 0.80f;
    pendingEventFlags_ |= (1 << 1);

    // Escort horde with the Boss!
    int escort = (mode_ == GameMode::CHAOS) ? (80 * chaosMultiplier_) : (65 + chapter_ * 30);
    spawnEnemyWaveBurst(escort, true);
}

void GameEngine::spawnGatePair() {
    float z = SPAWN_Z_MIN + 2.0f;
    MultiplierGate left, right;
    left.x = -4.5f;  left.z = z; left.halfWidth = 4.1f;
    right.x = 4.5f;  right.z = z; right.halfWidth = 4.1f;

    bool leftGood = (rng_.nextFloat() < 0.5f);
    auto fillGood = [&](MultiplierGate& g) {
        if (rng_.nextFloat() < 0.28f && logicalSquadCount_ < 800) {
            g.op = GateOp::MUL;
            g.value = 2;
            g.hitsToUpgrade = 12;
        } else {
            g.op = GateOp::ADD;
            g.value = rng_.rangeInt(4, 10 + currentWave_ * 2);
            g.hitsToUpgrade = 4;
        }
    };
    auto fillRisk = [&](MultiplierGate& g) {
        // Starts negative (RED) — player can SHOOT it to flip it into BLUE positive!
        if (rng_.nextFloat() < 0.72f) {
            g.op = GateOp::SUB;
            g.value = rng_.rangeInt(4, 12);
            g.hitsToUpgrade = 3;
        } else {
            g.op = GateOp::ADD;
            g.value = rng_.rangeInt(2, 5);
            g.hitsToUpgrade = 4;
        }
    };

    if (leftGood) { fillGood(left); fillRisk(right); }
    else          { fillRisk(left); fillGood(right); }

    gates_.push_back(left);
    gates_.push_back(right);
}

void GameEngine::spawnRoadProps() {
    // Spawn 1-2 Explosive Barrels + occasionally a Weapon/Supply Crate
    int barrels = rng_.rangeInt(1, 2);
    for (int i = 0; i < barrels; ++i) {
        Barrel b;
        b.x = rng_.range(-7.5f, 7.5f);
        b.z = SPAWN_Z_MIN + rng_.range(4.0f, 16.0f);
        b.hp = 35.0f + currentWave_ * 8.0f;
        b.maxHp = b.hp;
        barrels_.push_back(b);
    }

    if (rng_.nextFloat() < 0.62f) {
        SupplyCrate c;
        c.x = rng_.range(-6.8f, 6.8f);
        c.z = SPAWN_Z_MIN + rng_.range(8.0f, 18.0f);
        c.hp = 80.0f + currentWave_ * 22.0f;
        c.maxHp = c.hp;
        float r = rng_.nextFloat();
        if (r < 0.44f) {
            c.rewardType = CrateRewardType::WEAPON;
            // Offer any unlocked weapon or occasional preview trial of higher weapons!
            int w = rng_.rangeInt(1, static_cast<int>(WeaponType::COUNT) - 1);
            c.rewardParam = w;
        } else if (r < 0.74f) {
            c.rewardType = CrateRewardType::TROOPS;
            c.rewardParam = rng_.rangeInt(4, 9);
        } else if (r < 0.90f) {
            c.rewardType = CrateRewardType::TURRET;
            c.rewardParam = 1;
        } else {
            c.rewardType = CrateRewardType::SHIELD;
            c.rewardParam = 1;
        }
        crates_.push_back(c);
    }
}

void GameEngine::applyGate(const MultiplierGate& gate) {
    gatesPassed_++;
    bool positive = (gate.op == GateOp::ADD || gate.op == GateOp::MUL);
    if (positive) {
        int addCount = 0;
        if (gate.op == GateOp::ADD) {
            addCount = gate.value;
        } else if (gate.op == GateOp::MUL) {
            addCount = std::min(120, std::max(4, logicalSquadCount_ * (gate.value - 1)));
        }
        spawnSquadTroopers(std::min(addCount, 48), 1);
        if (addCount > 48) {
            spawnSquadTroopers((addCount - 48) / 4, 2);
        }
        audio_.play(SoundId::GATE_GOOD, 0.95f, 1.0f);
        pendingEventFlags_ |= (1 << 4);
        spawnParticles(gate.x, 1.8f, PLAYER_Z + 1.0f, 26, 0.2f, 0.75f, 1.0f, 7.5f, 0.35f, 0.6f, true);
        spawnFloatingNum(gate.x, 2.8f, PLAYER_Z + 1.0f, gate.value, 2);
    } else {
        int loss = (gate.op == GateOp::SUB) ? gate.value : std::max(2, logicalSquadCount_ / 2);
        removeSquadTroopers(loss);
        audio_.play(SoundId::GATE_BAD, 0.95f, 1.0f);
        pendingEventFlags_ |= (1 << 5);
        spawnParticles(gate.x, 1.8f, PLAYER_Z + 1.0f, 22, 1.0f, 0.22f, 0.18f, 6.5f, 0.35f, 0.55f, true);
        spawnFloatingNum(gate.x, 2.8f, PLAYER_Z + 1.0f, -gate.value, 3);
    }
}

void GameEngine::update(float dt) {
    dt = clampf(dt, 0.001f, 0.05f);
    if (runState_ == 2 || runState_ == 3 || runState_ == 4) {
        // Still decay screen shake & gentle particles
        screenShake_ = std::max(0.0f, screenShake_ - dt * 2.5f);
        updateParticles(dt * 0.35f);
        return;
    }

    simTime_ += dt;
    if (!menuDemo_) runDuration_ += dt;

    // Menu live demo AI gently steers squad left/right to fight endlessly
    if (menuDemo_) {
        targetPlayerX_ = std::sin(simTime_ * 0.7f) * 5.2f;
        if (enemies_.count < 75) spawnEnemyWaveBurst(45, true);
        if (squad_.size() < 8) spawnSquadTroopers(6, 1);
    }

    float effectiveSpeed = barricadeActive_ ? 0.0f : scrollSpeed_;
    roadScroll_ += effectiveSpeed * dt;
    if (!menuDemo_ && !barricadeActive_) {
        routeDistance_ += effectiveSpeed * dt;
    }

    // Smooth player movement
    playerX_ = lerpf(playerX_, targetPlayerX_, std::min(1.0f, dt * 13.0f));
    playerX_ = clampf(playerX_, -(ROAD_HALF_WIDTH - 1.3f), ROAD_HALF_WIDTH - 1.3f);

    if (shieldTimer_ > 0.0f) shieldTimer_ = std::max(0.0f, shieldTimer_ - dt);
    if (cryoFlashTimer_ > 0.0f) cryoFlashTimer_ = std::max(0.0f, cryoFlashTimer_ - dt);
    screenShake_ = std::max(0.0f, screenShake_ - dt * 2.4f);

    // Wave & Horde Spawner (UNRESTRICTED enemy counts!)
    if (!menuDemo_) {
        waveTimer_ += dt;
        float waveInterval = (mode_ == GameMode::CAMPAIGN) ? 14.0f : 12.0f;
        if (waveTimer_ >= waveInterval) {
            waveTimer_ = 0.0f;
            currentWave_++;

            // Big wave surge!
            int surge = 0;
            if (mode_ == GameMode::CAMPAIGN) {
                surge = 26 + chapter_ * 14 + currentWave_ * 14;
            } else if (mode_ == GameMode::ENDLESS) {
                // Exponentially growing unrestricted horde!
                surge = static_cast<int>(38.0f * std::pow(1.24f, static_cast<float>(currentWave_ - 1)));
            } else {
                // Chaos mode: scaled by chosen Chaos Multiplier!
                surge = (34 + currentWave_ * 18) * chaosMultiplier_;
            }
            spawnEnemyWaveBurst(surge, true);

            if (mode_ != GameMode::CAMPAIGN && (currentWave_ % 3 == 0)) {
                spawnBoss();
            }
        }

        // Continuous trickle stream between big waves
        float streamRate = (mode_ == GameMode::CHAOS)
            ? (6.5f * chaosMultiplier_)
            : (3.2f + currentWave_ * 1.4f + chapter_ * 0.9f);
        enemySpawnAccum_ += streamRate * dt;
        if (enemySpawnAccum_ >= 1.0f) {
            int n = static_cast<int>(enemySpawnAccum_);
            enemySpawnAccum_ -= static_cast<float>(n);
            spawnEnemyWaveBurst(n, currentWave_ >= 2 || chapter_ >= 2);
        }

        // Campaign Barricade Last Stand + Colossal Boss at 82% route progress!
        if (mode_ == GameMode::CAMPAIGN && !barricadeActive_ && routeDistance_ >= routeLength_ * 0.82f) {
            barricadeActive_ = true;
            pendingEventFlags_ |= (1 << 7);
            // Deploy twin defensive turrets on the barricade!
            for (int side : {-1, 1}) {
                Turret tr;
                tr.x = side * 5.8f;
                tr.z = PLAYER_Z + 3.2f;
                tr.lifetime = 45.0f;
                tr.maxLifetime = 45.0f;
                tr.alive = true;
                turrets_.push_back(tr);
            }
            if (!bossSpawned_) spawnBoss();
        }

        // Gates & Road Props
        if (!barricadeActive_) {
            gateSpawnTimer_ -= dt;
            if (gateSpawnTimer_ <= 0.0f) {
                spawnGatePair();
                gateSpawnTimer_ = 7.2f;
            }
        }
        propSpawnTimer_ -= dt;
        if (propSpawnTimer_ <= 0.0f) {
            spawnRoadProps();
            propSpawnTimer_ = barricadeActive_ ? 6.0f : 4.2f;
        }
    }

    // Rebuild spatial hash grid ONCE per frame for O(1) queries
    grid_.build(enemies_.x.data(), enemies_.z.data(), enemies_.count);

    updateUltimates(dt);
    updateSquad(dt);
    updateVehicle(dt);
    updateTurretsAndDrones(dt);
    updateGatesAndProps(dt);
    updateProjectiles(dt);
    updateEnemies(dt);
    updateParticles(dt);

    // Update music intensity smoothly based on horde size & boss presence
    if (!menuDemo_) {
        float hordeInt = clampf(static_cast<float>(enemies_.count) / 450.0f, 0.25f, 1.0f);
        if (bossIndex_ >= 0) hordeInt = 1.0f;
        audio_.setIntensity(hordeInt);
    }

    // Check Victory / Defeat conditions
    if (!menuDemo_ && runState_ == 1) {
        // Count alive boss
        bossIndex_ = -1;
        for (size_t i = 0; i < enemies_.count; ++i) {
            if (enemies_.type[i] == static_cast<uint8_t>(EnemyType::BOSS)) {
                bossIndex_ = static_cast<int>(i);
                break;
            }
        }

        if (mode_ == GameMode::CAMPAIGN && barricadeActive_ && bossSpawned_ && bossIndex_ < 0) {
            // Campaign Chapter Victory!
            runState_ = 3;
            routeDistance_ = routeLength_;
            scrapEarned_ += 200 + chapter_ * 120;
            coresEarned_ += 2 + chapter_;
            xpEarned_ += 350 + chapter_ * 150;
            audio_.setInCombat(false);
            audio_.play(SoundId::VICTORY, 1.0f, 1.0f);
        } else if (squad_.empty()) {
            // Defeat!
            runState_ = 4;
            audio_.setInCombat(false);
            audio_.play(SoundId::DEFEAT, 1.0f, 1.0f);
        }
    }
}

void GameEngine::updateUltimates(float dt) {
    float heroMult = 1.0f + (upgrades_.heroLevel - 1) * 0.30f;

    // Napalm Airstrike carpet bombs
    if (napalmStrikesLeft_ > 0) {
        napalmTimer_ -= dt;
        if (napalmTimer_ <= 0.0f) {
            napalmTimer_ = 0.17f;
            float z = 8.0f + static_cast<float>(7 - napalmStrikesLeft_) * 5.8f;
            float x = rng_.range(-4.5f, 4.5f);
            explodeAt(x, z, 7.5f, 175.0f * heroMult * upgrades_.achievementDamageBonus, true);
            spawnParticles(x, 0.5f, z, 32, 1.0f, 0.42f, 0.08f, 11.0f, 0.55f, 0.75f, true);
            napalmStrikesLeft_--;
        }
    }

    // Orbital Beam sweeping laser
    if (orbitalBeamTimer_ > 0.0f) {
        orbitalBeamTimer_ = std::max(0.0f, orbitalBeamTimer_ - dt);
        orbitalBeamX_ = std::sin(simTime_ * 3.8f) * 5.8f;
        orbitalBeamZ_ = lerpf(10.0f, 36.0f, 1.0f - (orbitalBeamTimer_ / 3.2f));
        screenShake_ = std::max(screenShake_, 0.25f);

        float beamDmg = 460.0f * heroMult * upgrades_.achievementDamageBonus * dt;
        grid_.queryRadius(orbitalBeamX_, orbitalBeamZ_, 5.2f, [&](uint32_t idx) {
            if (idx < enemies_.count) {
                float dx = enemies_.x[idx] - orbitalBeamX_;
                float dz = enemies_.z[idx] - orbitalBeamZ_;
                if (dx * dx + dz * dz <= 5.2f * 5.2f) {
                    damageEnemy(idx, beamDmg, 0.3f, true, false);
                }
            }
            return true;
        });
        spawnParticles(orbitalBeamX_, 0.6f, orbitalBeamZ_, 6, 0.35f, 0.85f, 1.0f, 8.0f, 0.42f, 0.35f, true);
    }
}

void GameEngine::updateSquad(float dt) {
    bool hasTargets = !enemies_.x.empty() || !gates_.empty() || !barrels_.empty() || !crates_.empty();

    for (auto& u : squad_) {
        if (!u.alive) continue;
        float desiredX = clampf(playerX_ + u.targetX, -(ROAD_HALF_WIDTH - 0.8f), ROAD_HALF_WIDTH - 0.8f);
        float desiredZ = PLAYER_Z + u.targetZ;
        u.x = lerpf(u.x, desiredX, std::min(1.0f, dt * 14.0f));
        u.z = lerpf(u.z, desiredZ, std::min(1.0f, dt * 14.0f));
        u.animPhase += dt * (barricadeActive_ ? 4.0f : 11.5f);
        u.hitFlash = std::max(0.0f, u.hitFlash - dt * 5.0f);
        u.recoil = std::max(0.0f, u.recoil - dt * 12.0f);

        u.fireCooldown -= dt;
        if (u.fireCooldown <= 0.0f && hasTargets) {
            WeaponType w = static_cast<WeaponType>(u.weapon);
            u.fireCooldown = weaponFireInterval(w) * rng_.range(0.92f, 1.08f);
            float tierMult = (u.tier == 1) ? 1.0f : (u.tier == 2 ? 4.4f : (u.tier == 3 ? 19.5f : 92.0f));
            fireWeaponFrom(u.x, u.z + 0.65f, u.weapon, tierMult, 1.0f);
            u.recoil = 1.0f;
        }
    }

    // Prune dead soldiers
    size_t before = squad_.size();
    squad_.erase(std::remove_if(squad_.begin(), squad_.end(),
        [](const SquadUnit& u) { return !u.alive; }), squad_.end());
    if (squad_.size() != before) {
        rebuildSquadFormation();
    }
}

void GameEngine::fireWeaponFrom(float ox, float oz, int weaponIdx, float damageMult, float /*recoilBoost*/) {
    WeaponType w = static_cast<WeaponType>(weaponIdx);
    float dmg = weaponBaseDamage(w) * damageMult;

    // Smart aim: slightly angle toward nearest threat in front cone
    float aimX = ox;
    float aimZ = oz + 28.0f;
    int targetIdx = findNearestEnemy(ox, oz, 34.0f);
    if (targetIdx >= 0) {
        float ex = enemies_.x[targetIdx];
        float ez = enemies_.z[targetIdx];
        if (ez > oz - 1.0f && std::abs(ex - ox) < 7.5f) {
            aimX = ex;
            aimZ = ez;
        }
    }

    Vec2 dir = {aimX - ox, aimZ - oz};
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len < 0.01f) { dir = {0.0f, 1.0f}; }
    else { dir.x /= len; dir.y /= len; }

    auto addProj = [&](float dx, float dz, float speed, float radius, float life,
                       float splash, uint8_t pierce) {
        if (projectiles_.size() > 1400) return;
        Projectile p;
        p.x = ox; p.y = 1.05f; p.z = oz;
        p.vx = dx * speed; p.vy = 0.0f; p.vz = dz * speed;
        p.damage = dmg;
        p.radius = radius;
        p.life = life;
        p.splashRadius = splash;
        p.weapon = static_cast<uint8_t>(weaponIdx);
        p.pierceLeft = pierce;
        p.fromEnemy = false;
        p.alive = true;
        projectiles_.push_back(p);
    };

    switch (w) {
        case WeaponType::RIFLE:
            addProj(dir.x, dir.y, 44.0f, 0.28f, 1.15f, 0.0f, 0);
            audio_.play(SoundId::RIFLE, 0.42f, rng_.range(0.95f, 1.08f));
            break;
        case WeaponType::SHOTGUN:
            for (int k = -2; k <= 2; ++k) {
                float ang = k * 0.085f + rng_.range(-0.02f, 0.02f);
                float c = std::cos(ang), s = std::sin(ang);
                addProj(dir.x * c - dir.y * s, dir.x * s + dir.y * c, 38.0f, 0.24f, 0.65f, 0.0f, 1);
            }
            audio_.play(SoundId::SHOTGUN, 0.58f, rng_.range(0.92f, 1.06f));
            break;
        case WeaponType::MINIGUN: {
            float spread = rng_.range(-0.06f, 0.06f);
            float c = std::cos(spread), s = std::sin(spread);
            addProj(dir.x * c - dir.y * s, dir.x * s + dir.y * c, 50.0f, 0.24f, 1.0f, 0.0f, 0);
            audio_.play(SoundId::MINIGUN, 0.34f, rng_.range(0.92f, 1.12f));
            break;
        }
        case WeaponType::FLAMETHROWER: {
            float spread = rng_.range(-0.14f, 0.14f);
            float c = std::cos(spread), s = std::sin(spread);
            addProj(dir.x * c - dir.y * s, dir.x * s + dir.y * c, 24.0f, 0.72f, 0.62f, 0.0f, 5);
            spawnParticles(ox, 1.05f, oz + 0.3f, 2, 1.0f, 0.52f, 0.10f, 8.0f, 0.36f, 0.28f, true);
            audio_.play(SoundId::FLAME, 0.40f, rng_.range(0.9f, 1.1f));
            break;
        }
        case WeaponType::ROCKET:
            addProj(dir.x, dir.y, 32.0f, 0.42f, 1.55f, 4.4f, 0);
            audio_.play(SoundId::ROCKET, 0.62f, rng_.range(0.95f, 1.05f));
            break;
        case WeaponType::TESLA: {
            // Instant chain lightning jumping across up to 6 zombies!
            int first = findNearestEnemy(ox, oz, 30.0f);
            if (first >= 0) {
                Vec3 prev = {ox, 1.15f, oz};
                int cur = first;
                float curDmg = dmg;
                int jumps = 0;
                uint32_t visited[6];
                int visCount = 0;
                while (cur >= 0 && cur < static_cast<int>(enemies_.count) && jumps < 6) {
                    float ex = enemies_.x[cur];
                    float ez = enemies_.z[cur];
                    Vec3 next = {ex, 1.15f, ez};
                    if (lightningArcs_.size() < 90) {
                        lightningArcs_.push_back({prev, next, 0.13f});
                    }
                    visited[visCount++] = static_cast<uint32_t>(cur);
                    damageEnemy(static_cast<size_t>(cur), curDmg, 0.5f, false, false);
                    prev = next;
                    curDmg *= 0.85f;
                    jumps++;

                    // Find next unvisited neighbor
                    int bestNext = -1;
                    float bestD2 = 36.0f;
                    grid_.queryRadius(ex, ez, 6.0f, [&](uint32_t idx) {
                        if (idx >= enemies_.count) return true;
                        for (int v = 0; v < visCount; ++v) if (visited[v] == idx) return true;
                        float ddx = enemies_.x[idx] - ex;
                        float ddz = enemies_.z[idx] - ez;
                        float d2 = ddx * ddx + ddz * ddz;
                        if (d2 < bestD2) { bestD2 = d2; bestNext = static_cast<int>(idx); }
                        return true;
                    });
                    cur = bestNext;
                }
                audio_.play(SoundId::TESLA, 0.45f, rng_.range(0.9f, 1.15f));
            } else {
                // Shoot forward electric bolt for gates/crates
                addProj(0.0f, 1.0f, 44.0f, 0.35f, 1.0f, 0.0f, 1);
            }
            break;
        }
        default: break;
    }
}

void GameEngine::updateVehicle(float dt) {
    if (!vehicleAlive()) return;

    float offset = (playerX_ > 0.0f) ? -3.1f : 3.1f;
    float desiredX = clampf(playerX_ + offset, -(ROAD_HALF_WIDTH - 1.8f), ROAD_HALF_WIDTH - 1.8f);
    float prevX = vehicleX_;
    vehicleX_ = lerpf(vehicleX_, desiredX, std::min(1.0f, dt * 4.5f));
    float velX = (vehicleX_ - prevX) / dt;
    vehicleYaw_ = clampf(velX * 0.045f, -0.32f, 0.32f);

    float vehZ = PLAYER_Z + 2.35f;
    int tgt = findNearestEnemy(vehicleX_, vehZ, 38.0f);
    if (tgt >= 0) {
        float dx = enemies_.x[tgt] - vehicleX_;
        float dz = enemies_.z[tgt] - vehZ;
        vehicleTurretYaw_ = std::atan2(dx, dz);
    } else {
        vehicleTurretYaw_ = lerpf(vehicleTurretYaw_, 0.0f, dt * 4.0f);
    }

    vehicleFireCd_ -= dt;
    if (vehicleFireCd_ <= 0.0f && tgt >= 0) {
        float lvlMult = 1.0f + (upgrades_.vehicleLevel - 1) * 0.28f;
        VehicleType vt = static_cast<VehicleType>(upgrades_.selectedVehicle);
        float dx = std::sin(vehicleTurretYaw_);
        float dz = std::cos(vehicleTurretYaw_);
        Projectile p;
        p.x = vehicleX_; p.y = 1.65f; p.z = vehZ + 0.6f;
        p.fromEnemy = false; p.alive = true;

        if (vt == VehicleType::BUGGY) {
            vehicleFireCd_ = 0.16f;
            p.vx = dx * 48.0f; p.vz = dz * 48.0f;
            p.damage = 28.0f * lvlMult * upgrades_.achievementDamageBonus;
            p.radius = 0.32f; p.life = 1.1f; p.weapon = static_cast<uint8_t>(WeaponType::MINIGUN);
            audio_.play(SoundId::MINIGUN, 0.36f, 0.85f);
        } else if (vt == VehicleType::APC) {
            vehicleFireCd_ = 0.26f;
            p.vx = dx * 44.0f; p.vz = dz * 44.0f;
            p.damage = 55.0f * lvlMult * upgrades_.achievementDamageBonus;
            p.radius = 0.42f; p.life = 1.2f; p.splashRadius = 2.0f; p.weapon = static_cast<uint8_t>(WeaponType::SHOTGUN);
            audio_.play(SoundId::SHOTGUN, 0.45f, 0.85f);
        } else { // TANK
            vehicleFireCd_ = 0.68f;
            p.vx = dx * 40.0f; p.vz = dz * 40.0f;
            p.damage = 165.0f * lvlMult * upgrades_.achievementDamageBonus;
            p.radius = 0.55f; p.life = 1.5f; p.splashRadius = 5.4f; p.weapon = static_cast<uint8_t>(WeaponType::ROCKET);
            audio_.play(SoundId::EXPLOSION, 0.55f, 1.35f);
        }
        if (projectiles_.size() < 1500) projectiles_.push_back(p);
    }

    // Ramming / crushing enemies in front of the vehicle bumper!
    float ramRadius = (upgrades_.selectedVehicle == 3) ? 2.1f : 1.6f;
    float ramDmg = (70.0f + upgrades_.selectedVehicle * 45.0f) * (1.0f + upgrades_.vehicleLevel * 0.2f);
    grid_.queryRadius(vehicleX_, vehZ, ramRadius, [&](uint32_t idx) {
        if (idx >= enemies_.count) return true;
        float dx = enemies_.x[idx] - vehicleX_;
        float dz = enemies_.z[idx] - vehZ;
        if (dx * dx + dz * dz < ramRadius * ramRadius) {
            damageEnemy(idx, ramDmg * dt * 8.0f, 3.2f, false, false);
            if (!menuDemo_ && shieldTimer_ <= 0.0f) {
                vehicleHp_ = std::max(0.0f, vehicleHp_ - 12.0f * dt);
            }
        }
        return true;
    });
}

void GameEngine::updateTurretsAndDrones(float dt) {
    for (auto& tr : turrets_) {
        if (!tr.alive) continue;
        tr.lifetime -= dt;
        if (tr.lifetime <= 0.0f) { tr.alive = false; continue; }

        int tgt = findNearestEnemy(tr.x, tr.z, 36.0f);
        if (tgt >= 0) {
            float dx = enemies_.x[tgt] - tr.x;
            float dz = enemies_.z[tgt] - tr.z;
            tr.yaw = std::atan2(dx, dz);
            tr.fireCooldown -= dt;
            if (tr.fireCooldown <= 0.0f) {
                tr.fireCooldown = 0.14f;
                Projectile p;
                p.x = tr.x; p.y = 1.35f; p.z = tr.z;
                p.vx = std::sin(tr.yaw) * 48.0f;
                p.vz = std::cos(tr.yaw) * 48.0f;
                p.damage = 34.0f * (1.0f + (upgrades_.damageLevel - 1) * 0.2f);
                p.radius = 0.30f; p.life = 1.1f; p.weapon = static_cast<uint8_t>(WeaponType::MINIGUN);
                if (projectiles_.size() < 1500) projectiles_.push_back(p);
            }
        }
    }
    turrets_.erase(std::remove_if(turrets_.begin(), turrets_.end(),
        [](const Turret& t) { return !t.alive; }), turrets_.end());

    float heroMult = 1.0f + (upgrades_.heroLevel - 1) * 0.3f;
    for (auto& dr : drones_) {
        if (!dr.alive) continue;
        dr.lifetime -= dt;
        if (dr.lifetime <= 0.0f) { dr.alive = false; continue; }
        dr.angle += dt * 2.4f;
        dr.x = lerpf(dr.x, playerX_ + std::cos(dr.angle) * 3.8f, dt * 6.0f);
        dr.z = lerpf(dr.z, PLAYER_Z + 3.2f + std::sin(dr.angle) * 2.4f, dt * 6.0f);
        dr.y = 3.2f + std::sin(simTime_ * 5.0f + dr.angle) * 0.35f;

        dr.fireCooldown -= dt;
        if (dr.fireCooldown <= 0.0f) {
            int tgt = findNearestEnemy(dr.x, dr.z, 34.0f);
            if (tgt >= 0) {
                dr.fireCooldown = 0.09f;
                float dx = enemies_.x[tgt] - dr.x;
                float dz = enemies_.z[tgt] - dr.z;
                float l = std::sqrt(dx * dx + dz * dz) + 0.001f;
                Projectile p;
                p.x = dr.x; p.y = dr.y - 0.3f; p.z = dr.z;
                p.vx = (dx / l) * 52.0f; p.vz = (dz / l) * 52.0f;
                p.damage = 36.0f * heroMult * upgrades_.achievementDamageBonus;
                p.radius = 0.30f; p.life = 1.0f; p.weapon = static_cast<uint8_t>(WeaponType::MINIGUN);
                if (projectiles_.size() < 1500) projectiles_.push_back(p);
            }
        }
    }
    drones_.erase(std::remove_if(drones_.begin(), drones_.end(),
        [](const Drone& d) { return !d.alive; }), drones_.end());
}

void GameEngine::updateGatesAndProps(float dt) {
    float moveZ = (barricadeActive_ ? 0.0f : scrollSpeed_) * dt;

    for (auto& g : gates_) {
        if (!g.alive) continue;
        g.z -= moveZ;
        g.flash = std::max(0.0f, g.flash - dt * 5.0f);
        if (!g.triggered && g.z <= PLAYER_Z + 0.6f && g.z >= PLAYER_Z - 1.5f) {
            if (std::abs(playerX_ - g.x) <= g.halfWidth) {
                g.triggered = true;
                g.alive = false;
                // Disable the twin gate in the same row so player only picks one side!
                for (auto& other : gates_) {
                    if (&other != &g && std::abs(other.z - g.z) < 1.5f) {
                        other.triggered = true;
                        other.alive = false;
                    }
                }
                applyGate(g);
            }
        }
        if (g.z < DESPAWN_Z) g.alive = false;
    }
    gates_.erase(std::remove_if(gates_.begin(), gates_.end(),
        [](const MultiplierGate& g) { return !g.alive; }), gates_.end());

    for (auto& b : barrels_) {
        if (!b.alive) continue;
        b.z -= moveZ;
        b.flash = std::max(0.0f, b.flash - dt * 6.0f);
        if (b.z < DESPAWN_Z) b.alive = false;
    }
    barrels_.erase(std::remove_if(barrels_.begin(), barrels_.end(),
        [](const Barrel& b) { return !b.alive; }), barrels_.end());

    for (auto& c : crates_) {
        if (!c.alive) continue;
        c.z -= moveZ;
        c.flash = std::max(0.0f, c.flash - dt * 6.0f);
        if (c.z < DESPAWN_Z) c.alive = false;
    }
    crates_.erase(std::remove_if(crates_.begin(), crates_.end(),
        [](const SupplyCrate& c) { return !c.alive; }), crates_.end());
}

void GameEngine::updateProjectiles(float dt) {
    for (auto& p : projectiles_) {
        if (!p.alive) continue;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.z += p.vz * dt;
        p.life -= dt;
        if (p.life <= 0.0f || p.z > SPAWN_Z_MAX + 10.0f || p.z < DESPAWN_Z) {
            p.alive = false;
            continue;
        }

        if (p.fromEnemy) {
            // Enemy spitter acid glob hits front squad
            if (std::abs(p.z - PLAYER_Z) < 1.6f && std::abs(p.x - playerX_) < 2.2f) {
                p.alive = false;
                spawnParticles(p.x, 0.9f, p.z, 8, 0.35f, 1.0f, 0.18f, 4.5f, 0.25f, 0.35f, true);
                if (!menuDemo_ && shieldTimer_ <= 0.0f && !squad_.empty()) {
                    squad_.back().hp -= p.damage;
                    squad_.back().hitFlash = 1.0f;
                    damageTakenCount_++;
                    if (squad_.back().hp <= 0.0f) squad_.back().alive = false;
                }
            }
            continue;
        }

        // 1. Check Barrels
        bool consumed = false;
        for (auto& b : barrels_) {
            if (!b.alive) continue;
            float dx = p.x - b.x;
            float dz = p.z - b.z;
            if (dx * dx + dz * dz < (b.radius + p.radius) * (b.radius + p.radius)) {
                b.hp -= p.damage;
                b.flash = 1.0f;
                if (b.hp <= 0.0f) {
                    b.alive = false;
                    barrelsExploded_++;
                    pendingEventFlags_ |= (1 << 6);
                    explodeAt(b.x, b.z, 7.2f, 240.0f * (1.0f + upgrades_.damageLevel * 0.22f), true);
                }
                if (p.pierceLeft == 0) { p.alive = false; consumed = true; break; }
                else p.pierceLeft--;
            }
        }
        if (consumed) continue;

        // 2. Check Supply Crates
        for (auto& c : crates_) {
            if (!c.alive) continue;
            if (std::abs(p.x - c.x) < 1.15f && std::abs(p.z - c.z) < 1.15f) {
                c.hp -= p.damage;
                c.flash = 1.0f;
                if (c.hp <= 0.0f) {
                    c.alive = false;
                    audio_.play(SoundId::CRATE_OPEN, 0.9f, 1.0f);
                    spawnParticles(c.x, 1.1f, c.z, 22, 1.0f, 0.82f, 0.22f, 6.5f, 0.32f, 0.55f, true);
                    if (c.rewardType == CrateRewardType::WEAPON) {
                        selectActiveWeapon(c.rewardParam);
                        pendingEventFlags_ |= (1 << 3);
                        spawnFloatingNum(c.x, 2.4f, c.z, c.rewardParam, 5);
                    } else if (c.rewardType == CrateRewardType::TROOPS) {
                        spawnSquadTroopers(c.rewardParam, 1);
                        spawnFloatingNum(c.x, 2.4f, c.z, c.rewardParam, 2);
                    } else if (c.rewardType == CrateRewardType::TURRET) {
                        Turret tr;
                        tr.x = clampf(c.x, -6.8f, 6.8f);
                        tr.z = PLAYER_Z + 3.0f;
                        tr.lifetime = 22.0f;
                        tr.maxLifetime = 22.0f;
                        tr.alive = true;
                        turrets_.push_back(tr);
                    } else if (c.rewardType == CrateRewardType::SHIELD) {
                        shieldTimer_ = 7.5f;
                    }
                }
                if (p.pierceLeft == 0) { p.alive = false; consumed = true; break; }
                else p.pierceLeft--;
            }
        }
        if (consumed) continue;

        // 3. Check Shootable Multiplier Gates (shooting turns RED negative -> BLUE positive!)
        for (auto& g : gates_) {
            if (!g.alive) continue;
            if (std::abs(p.z - g.z) < 0.85f && std::abs(p.x - g.x) < g.halfWidth) {
                g.flash = 1.0f;
                g.hitAccum++;
                if (g.hitAccum >= g.hitsToUpgrade) {
                    g.hitAccum = 0;
                    if (g.op == GateOp::SUB) {
                        g.value--;
                        if (g.value <= 0) { g.op = GateOp::ADD; g.value = 1; }
                    } else if (g.op == GateOp::DIV) {
                        g.op = GateOp::ADD; g.value = 2;
                    } else if (g.op == GateOp::ADD) {
                        g.value++;
                    } else if (g.op == GateOp::MUL && g.value < 4) {
                        g.value++;
                    }
                    audio_.play(SoundId::GATE_UPGRADE, 0.35f, 1.05f);
                }
                p.alive = false;
                consumed = true;
                break;
            }
        }
        if (consumed) continue;

        // 4. O(1) Spatial Hash Grid Enemy Hit Detection
        grid_.queryRadius(p.x, p.z, p.radius + 1.2f, [&](uint32_t idx) {
            if (idx >= enemies_.count || !p.alive) return false;
            float dx = p.x - enemies_.x[idx];
            float dz = p.z - enemies_.z[idx];
            float r = p.radius + enemies_.radius[idx];
            if (dx * dx + dz * dz <= r * r) {
                if (p.splashRadius > 0.1f) {
                    explodeAt(p.x, p.z, p.splashRadius, p.damage, true);
                    p.alive = false;
                    return false;
                } else {
                    bool isFlame = (p.weapon == static_cast<uint8_t>(WeaponType::FLAMETHROWER));
                    float kb = (p.weapon == static_cast<uint8_t>(WeaponType::SHOTGUN)) ? 1.8f : 0.35f;
                    damageEnemy(idx, p.damage, kb, isFlame, false);
                    if (p.pierceLeft == 0) {
                        p.alive = false;
                        return false;
                    }
                    p.pierceLeft--;
                }
            }
            return true;
        });
    }

    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
        [](const Projectile& p) { return !p.alive; }), projectiles_.end());
}

void GameEngine::explodeAt(float x, float z, float radius, float damage, bool chainBarrels) {
    audio_.play(SoundId::EXPLOSION, 0.85f, rng_.range(0.88f, 1.12f));
    screenShake_ = std::max(screenShake_, 0.42f);
    spawnParticles(x, 0.9f, z, 28, 1.0f, 0.55f, 0.12f, 10.5f, 0.55f, 0.65f, true);
    spawnParticles(x, 0.6f, z, 14, 0.25f, 0.22f, 0.22f, 5.5f, 0.65f, 0.85f, false);

    float r2 = radius * radius;
    // Collect hit targets first so swap-remove doesn't corrupt spatial grid indices!
    std::vector<uint32_t> hits;
    hits.reserve(64);
    grid_.queryRadius(x, z, radius, [&](uint32_t idx) {
        if (idx < enemies_.count) {
            float dx = enemies_.x[idx] - x;
            float dz = enemies_.z[idx] - z;
            if (dx * dx + dz * dz <= r2) hits.push_back(idx);
        }
        return true;
    });
    // Sort descending so swap-pop removal preserves smaller indices!
    std::sort(hits.begin(), hits.end(), std::greater<uint32_t>());
    hits.erase(std::unique(hits.begin(), hits.end()), hits.end());
    for (uint32_t idx : hits) {
        if (idx < enemies_.count) {
            damageEnemy(idx, damage, 2.8f, true, false);
        }
    }

    if (chainBarrels) {
        for (auto& b : barrels_) {
            if (!b.alive) continue;
            float dx = b.x - x;
            float dz = b.z - z;
            if (dx * dx + dz * dz <= r2) {
                b.hp = 0.0f;
                b.alive = false;
                barrelsExploded_++;
                pendingEventFlags_ |= (1 << 6);
                explodeAt(b.x, b.z, radius * 0.92f, damage * 0.9f, false);
            }
        }
    }
}

void GameEngine::damageEnemy(size_t idx, float dmg, float knockback, bool burn, bool freeze) {
    if (idx >= enemies_.count) return;
    EnemyType t = static_cast<EnemyType>(enemies_.type[idx]);

    // Colossal Boss heavy carapace armor (35% damage mitigation + CC resistance!)
    float effectiveDmg = (t == EnemyType::BOSS) ? (dmg * 0.65f) : dmg;
    enemies_.hp[idx] -= effectiveDmg;
    enemies_.hitFlash[idx] = 1.0f;
    if (burn) enemies_.burnTimer[idx] = std::max(enemies_.burnTimer[idx], (t == EnemyType::BOSS) ? 1.5f : 2.5f);
    if (freeze) enemies_.freezeTimer[idx] = std::max(enemies_.freezeTimer[idx], (t == EnemyType::BOSS) ? 1.8f : 4.5f);

    float kbResist = (t == EnemyType::BOSS) ? 0.01f : (t == EnemyType::BRUTE ? 0.25f : 1.0f);
    enemies_.z[idx] += knockback * kbResist * 0.35f;

    // Boss Enraged Phase at 50% HP: roars, accelerates, and summons fresh reinforcements!
    if (t == EnemyType::BOSS && !bossEnraged_ && enemies_.hp[idx] > 0.0f &&
        enemies_.hp[idx] <= enemies_.maxHp[idx] * 0.50f) {
        bossEnraged_ = true;
        enemies_.speed[idx] *= 1.32f;
        audio_.play(SoundId::BOSS_ROAR, 1.0f, 0.78f);
        screenShake_ = std::max(screenShake_, 0.85f);
        spawnParticles(enemies_.x[idx], 2.5f, enemies_.z[idx], 45, 1.0f, 0.22f, 0.08f, 12.0f, 0.65f, 0.85f, true);
        int rageWave = (mode_ == GameMode::CHAOS) ? (45 * chaosMultiplier_) : (35 + chapter_ * 18);
        spawnEnemyWaveBurst(rageWave, true);
    }

    if (enemies_.hp[idx] <= 0.0f) {
        float ex = enemies_.x[idx];
        float ez = enemies_.z[idx];
        enemies_.removeSwap(idx);

        totalKills_++;
        ultimateCharge_ = std::min(1.0f, ultimateCharge_ + (t == EnemyType::BOSS ? 0.5f : 0.0085f));

        int scrapGain = 2;
        int xpGain = 3;
        if (t == EnemyType::BRUTE) { scrapGain = 10; xpGain = 15; }
        else if (t == EnemyType::BOSS) {
            scrapGain = 320;
            xpGain = 420;
            coresEarned_ += 4;
            bossesKilled_++;
            bossEnraged_ = false;
            pendingEventFlags_ |= (1 << 2);
            screenShake_ = 0.90f;
            audio_.play(SoundId::EXPLOSION, 1.0f, 0.62f);
            spawnParticles(ex, 2.2f, ez, 75, 1.0f, 0.35f, 0.10f, 15.0f, 0.78f, 1.1f, true);
        } else if (t == EnemyType::EXPLODER) {
            // Volatile Exploder blows up nearby zombies too!
            explodeAt(ex, ez, 4.2f, 85.0f, false);
        }

        if (!menuDemo_) {
            scrapEarned_ += static_cast<int>(scrapGain * upgrades_.achievementScrapBonus);
            xpEarned_ += xpGain;
        }

        // Crisp ichor/blood pop (throttled when thousands die at once)
        if (particles_.size() < (autoLodLevel_ == 0 ? 1800 : 700)) {
            float cr = (t == EnemyType::SPITTER) ? 0.25f : 0.78f;
            float cg = (t == EnemyType::SPITTER) ? 0.98f : 0.14f;
            float cb = (t == EnemyType::SPITTER) ? 0.20f : 0.12f;
            spawnParticles(ex, 0.9f, ez, (t == EnemyType::BRUTE ? 10 : 4), cr, cg, cb, 5.2f, 0.24f, 0.42f, false);
        }
        if (rng_.nextFloat() < 0.25f) {
            audio_.play(SoundId::ZOMBIE_POP, 0.32f, rng_.range(0.85f, 1.25f));
        }
        if (floatingNumbers_.size() < 40 && (t == EnemyType::BRUTE || t == EnemyType::BOSS || rng_.nextFloat() < 0.18f)) {
            spawnFloatingNum(ex, 1.8f, ez, static_cast<int>(dmg), (t == EnemyType::BOSS || dmg > 90.0f) ? 1 : 0);
        }
    }
}

void GameEngine::updateEnemies(float dt) {
    // High-performance SoA crowd simulation:
    // - Front-line enemies (<30m) get full neighbor separation & steering so individual monsters
    //   never stack into a blob and stay sharply readable in the front ranks!
    // - Distant thousands (>30m) use lightweight flow-field marching to keep 20,000+ zombies at 60 FPS!
    const float attackLineZ = barricadeActive_ ? (PLAYER_Z + 3.4f) : (PLAYER_Z + 1.2f);
    const size_t n = enemies_.count;

    for (size_t i = 0; i < n; ) {
        float ex = enemies_.x[i];
        float ez = enemies_.z[i];
        EnemyType t = static_cast<EnemyType>(enemies_.type[i]);

        enemies_.hitFlash[i] = std::max(0.0f, enemies_.hitFlash[i] - dt * 6.5f);
        float slowFactor = 1.0f;
        if (enemies_.freezeTimer[i] > 0.0f) {
            enemies_.freezeTimer[i] = std::max(0.0f, enemies_.freezeTimer[i] - dt);
            slowFactor = (t == EnemyType::BOSS) ? 0.65f : 0.22f;
        }
        if (enemies_.burnTimer[i] > 0.0f) {
            enemies_.burnTimer[i] = std::max(0.0f, enemies_.burnTimer[i] - dt);
            size_t before = enemies_.count;
            damageEnemy(i, 22.0f * dt, 0.0f, false, false);
            if (enemies_.count != before) continue;
        }

        // Steering toward player squad center
        float targetX = playerX_;
        float dx = targetX - ex;
        float dz = attackLineZ - ez;
        float dist = std::sqrt(dx * dx + dz * dz) + 0.001f;

        float spd = enemies_.speed[i] * slowFactor;
        float dirX = (ez < 26.0f) ? (dx / dist) : (dx * 0.025f);
        float dirZ = (ez < 26.0f) ? (dz / dist) : -1.0f;

        // Stalkers weave sinuously across the highway!
        if (t == EnemyType::STALKER) {
            dirX += std::sin(simTime_ * 5.2f + enemies_.animPhase[i]) * 0.65f;
        }

        // Neighbor separation for front-line readability (capped neighbor checks for O(1) cost)
        if (ez < 32.0f && ez > -2.0f) {
            float sepX = 0.0f, sepZ = 0.0f;
            int checked = 0;
            float myR = enemies_.radius[i];
            int cid = grid_.cellIndex(ex, ez);
            int start = grid_.cellStart[cid];
            int end = grid_.cellStart[cid + 1];
            for (int k = start; k < end && checked < 6; ++k) {
                uint32_t j = grid_.indices[k];
                if (j == i || j >= enemies_.count) continue;
                float ox = ex - enemies_.x[j];
                float oz = ez - enemies_.z[j];
                float d2 = ox * ox + oz * oz;
                float minD = myR + enemies_.radius[j];
                if (d2 > 0.0001f && d2 < minD * minD) {
                    float d = std::sqrt(d2);
                    float push = (minD - d) / minD;
                    sepX += (ox / d) * push * 3.8f;
                    sepZ += (oz / d) * push * 2.4f;
                }
                checked++;
            }
            dirX += sepX;
            dirZ += sepZ;
        }

        float newX = clampf(ex + dirX * spd * dt, -(ROAD_HALF_WIDTH - 0.6f), ROAD_HALF_WIDTH - 0.6f);
        float newZ = ez + dirZ * spd * dt;

        // Barricade wall stop
        if (barricadeActive_ && newZ < attackLineZ) {
            newZ = attackLineZ;
        }

        enemies_.x[i] = newX;
        enemies_.z[i] = newZ;
        enemies_.yaw[i] = std::atan2(dirX, dirZ);
        enemies_.animPhase[i] += dt * (spd * 1.45f);

        // Spitter ranged acid attack!
        if (t == EnemyType::SPITTER && ez < 22.0f && ez > 6.0f && slowFactor > 0.5f) {
            enemies_.attackCooldown[i] -= dt;
            if (enemies_.attackCooldown[i] <= 0.0f) {
                enemies_.attackCooldown[i] = 2.6f;
                if (projectiles_.size() < 1500) {
                    Projectile acid;
                    acid.x = newX; acid.y = 1.2f; acid.z = newZ;
                    float ax = playerX_ - newX;
                    float az = PLAYER_Z - newZ;
                    float al = std::sqrt(ax * ax + az * az) + 0.01f;
                    acid.vx = (ax / al) * 14.0f;
                    acid.vz = (az / al) * 14.0f;
                    acid.damage = 14.0f + chapter_ * 3.0f;
                    acid.radius = 0.35f; acid.life = 2.0f;
                    acid.fromEnemy = true; acid.alive = true;
                    projectiles_.push_back(acid);
                }
            }
        }

        // Melee attack against Barricade or Squad!
        if (newZ <= attackLineZ + 0.5f) {
            enemies_.attackCooldown[i] -= dt;
            if (enemies_.attackCooldown[i] <= 0.0f) {
                enemies_.attackCooldown[i] = 0.65f;
                float bossDmg = bossEnraged_ ? 145.0f : 105.0f;
                float biteDmg = (t == EnemyType::BOSS) ? bossDmg : (t == EnemyType::BRUTE ? 34.0f : 15.0f);
                if (barricadeActive_ && barricadeHp_ > 0.0f) {
                    barricadeHp_ = std::max(0.0f, barricadeHp_ - biteDmg * 0.65f);
                    if (barricadeHp_ <= 0.0f) barricadeActive_ = false;
                } else if (!menuDemo_ && shieldTimer_ <= 0.0f && !squad_.empty()) {
                    // Damage nearest soldier
                    int bestU = -1;
                    float bestD = 999.0f;
                    for (int u = 0; u < static_cast<int>(squad_.size()); ++u) {
                        if (!squad_[u].alive) continue;
                        float d = std::abs(squad_[u].x - newX) + std::abs(squad_[u].z - newZ);
                        if (d < bestD) { bestD = d; bestU = u; }
                    }
                    if (bestU >= 0 && bestD < 3.4f) {
                        squad_[bestU].hp -= biteDmg;
                        squad_[bestU].hitFlash = 1.0f;
                        damageTakenCount_++;
                        screenShake_ = std::max(screenShake_, 0.16f);
                        if (squad_[bestU].hp <= 0.0f) {
                            squad_[bestU].alive = false;
                            spawnParticles(squad_[bestU].x, 0.9f, squad_[bestU].z, 8, 1.0f, 0.25f, 0.15f, 5.0f, 0.25f, 0.4f, false);
                        }
                        // Exploder suicides on squad impact
                        if (t == EnemyType::EXPLODER) {
                            size_t before = enemies_.count;
                            damageEnemy(i, 9999.0f, 0.0f, false, false);
                            if (enemies_.count != before) continue;
                        }
                    }
                }
            }
        }

        if (newZ < DESPAWN_Z) {
            enemies_.removeSwap(i);
            continue;
        }
        ++i;
    }

    if (static_cast<int>(enemies_.count) > peakEnemies_) {
        peakEnemies_ = static_cast<int>(enemies_.count);
    }
}

void GameEngine::updateParticles(float dt) {
    for (auto& pt : particles_) {
        pt.x += pt.vx * dt;
        pt.y += pt.vy * dt;
        pt.z += pt.vz * dt;
        pt.vy -= pt.gravity * dt;
        if (pt.y < 0.05f) {
            pt.y = 0.05f;
            pt.vy *= -0.25f;
            pt.vx *= 0.65f;
            pt.vz *= 0.65f;
        }
        pt.life -= dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
        [](const Particle& p) { return p.life <= 0.0f; }), particles_.end());

    for (auto& arc : lightningArcs_) arc.life -= dt;
    lightningArcs_.erase(std::remove_if(lightningArcs_.begin(), lightningArcs_.end(),
        [](const LightningArc& a) { return a.life <= 0.0f; }), lightningArcs_.end());

    for (auto& fn : floatingNumbers_) {
        fn.worldY += dt * 2.2f;
        fn.life -= dt;
    }
    floatingNumbers_.erase(std::remove_if(floatingNumbers_.begin(), floatingNumbers_.end(),
        [](const FloatingNumber& f) { return f.life <= 0.0f; }), floatingNumbers_.end());
}

void GameEngine::spawnParticles(float x, float y, float z, int count,
                                float r, float g, float b, float speed,
                                float size, float life, bool additive) {
    int cap = (quality_ == QualityLevel::LOW || autoLodLevel_ > 0) ? 550 : 1800;
    for (int i = 0; i < count; ++i) {
        if (static_cast<int>(particles_.size()) >= cap) return;
        Particle pt;
        pt.x = x + rng_.range(-0.35f, 0.35f);
        pt.y = y + rng_.range(-0.2f, 0.35f);
        pt.z = z + rng_.range(-0.35f, 0.35f);
        float a = rng_.range(0.0f, TWO_PI);
        float spd = speed * rng_.range(0.35f, 1.15f);
        pt.vx = std::cos(a) * spd;
        pt.vy = rng_.range(0.35f, 1.25f) * speed * 0.7f;
        pt.vz = std::sin(a) * spd;
        pt.r = r; pt.g = g; pt.b = b; pt.a = 1.0f;
        pt.size = size * rng_.range(0.75f, 1.3f);
        pt.life = life * rng_.range(0.65f, 1.15f);
        pt.maxLife = pt.life;
        pt.gravity = additive ? 3.5f : 14.0f;
        pt.additive = additive;
        particles_.push_back(pt);
    }
}

void GameEngine::spawnFloatingNum(float x, float y, float z, int val, uint8_t style) {
    if (floatingNumbers_.size() >= 48) return;
    FloatingNumber fn;
    fn.worldX = x; fn.worldY = y; fn.worldZ = z;
    fn.value = val; fn.style = style; fn.life = 0.75f;
    floatingNumbers_.push_back(fn);
}

int GameEngine::findNearestEnemy(float x, float z, float maxRange) const {
    int best = -1;
    float bestD2 = maxRange * maxRange;
    grid_.queryRadius(x, z, maxRange, [&](uint32_t idx) {
        if (idx >= enemies_.count) return true;
        float dx = enemies_.x[idx] - x;
        float dz = enemies_.z[idx] - z;
        float d2 = dx * dx + dz * dz;
        if (d2 < bestD2) {
            bestD2 = d2;
            best = static_cast<int>(idx);
        }
        return true;
    });
    return best;
}

void GameEngine::consumeHudState(HudState& out) {
    out.running = runState_;
    out.activeEnemies = static_cast<int>(enemies_.count);
    out.peakEnemies = peakEnemies_;
    out.totalKills = totalKills_;
    out.squadCount = logicalSquadCount_;
    out.visualUnits = static_cast<int>(squad_.size());
    out.highestTier = squad_.empty() ? 1 : squad_.front().tier;
    out.currentWave = currentWave_;
    out.currentChapter = chapter_;
    out.activeWeapon = activeWeapon_;
    out.canMerge = canMergeSquad() ? 1 : 0;
    out.mergeCount = mergeCount_;
    out.gatesPassed = gatesPassed_;
    out.barrelsExploded = barrelsExploded_;
    out.bossesKilled = bossesKilled_;
    out.scrapEarned = scrapEarned_;
    out.coresEarned = coresEarned_;
    out.xpEarned = xpEarned_;
    out.damageTakenCount = damageTakenCount_;
    out.tacticalCam = tacticalCamera_ ? 1 : 0;
    out.fps = currentFps_;
    out.lodLevel = autoLodLevel_;
    out.barricadePhase = barricadeActive_ ? 1 : 0;
    out.activeTurrets = static_cast<int>(turrets_.size());
    out.chaosMultiplier = chaosMultiplier_;

    float hpSum = 0.0f, maxHpSum = 0.0f;
    for (const auto& u : squad_) { hpSum += u.hp; maxHpSum += u.maxHp; }
    out.squadHpPct = maxHpSum > 0.0f ? clampf(hpSum / maxHpSum, 0.0f, 1.0f) : 0.0f;
    out.routeProgress = (mode_ == GameMode::CAMPAIGN)
        ? clampf(routeDistance_ / routeLength_, 0.0f, 1.0f)
        : clampf(waveTimer_ / 12.0f, 0.0f, 1.0f);

    out.bossHpPct = 0.0f;
    if (bossIndex_ >= 0 && bossIndex_ < static_cast<int>(enemies_.count)) {
        out.bossHpPct = clampf(enemies_.hp[bossIndex_] / enemies_.maxHp[bossIndex_], 0.0f, 1.0f);
    }

    out.ultimateCharge = ultimateCharge_;
    out.vehicleHpPct = vehicleMaxHp_ > 0.0f ? clampf(vehicleHp_ / vehicleMaxHp_, 0.0f, 1.0f) : 0.0f;
    out.runDurationSec = runDuration_;
    out.barricadeHpPct = barricadeHpPct();
    out.eventFlags = pendingEventFlags_;
    pendingEventFlags_ = 0;
}

} // namespace hz
