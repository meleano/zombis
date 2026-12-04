#include <jni.h>
#include "game_engine.h"
#include "renderer.h"
#include <mutex>
#include <chrono>

using namespace hz;

namespace {
    GameEngine* gEngine = nullptr;
    Renderer* gRenderer = nullptr;
    std::mutex gMutex;
    std::chrono::steady_clock::time_point gLastFrameTime;
    bool gHasTime = false;
    int gFpsFrames = 0;
    float gFpsAccum = 0.0f;
    int gMeasuredFps = 60;
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeInit(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine) {
        gEngine = new GameEngine();
        gEngine->initAudio();
    }
    if (!gRenderer) {
        gRenderer = new Renderer();
    }
    gHasTime = false;
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeOnSurfaceCreated(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine) {
        gEngine = new GameEngine();
        gEngine->initAudio();
    }
    if (!gRenderer) gRenderer = new Renderer();
    gRenderer->onSurfaceCreated();
    gHasTime = false;
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeOnSurfaceChanged(JNIEnv*, jclass, jint w, jint h) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gRenderer) gRenderer->onSurfaceChanged(w, h);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeRenderFrame(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine || !gRenderer) return;

    auto now = std::chrono::steady_clock::now();
    float dt = 0.0166f;
    if (gHasTime) {
        dt = std::chrono::duration<float>(now - gLastFrameTime).count();
    }
    gLastFrameTime = now;
    gHasTime = true;

    // Smooth FPS counter
    gFpsFrames++;
    gFpsAccum += clampf(dt, 0.001f, 0.25f);
    if (gFpsAccum >= 0.45f) {
        gMeasuredFps = static_cast<int>(static_cast<float>(gFpsFrames) / gFpsAccum + 0.5f);
        gEngine->reportFrameFps(gMeasuredFps);
        gFpsFrames = 0;
        gFpsAccum = 0.0f;
    }

    gEngine->update(dt);
    gRenderer->render(*gEngine, dt);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeConfigureUpgrades(
    JNIEnv*, jclass,
    jint squadStart, jint dmgLv, jint rateLv, jint hpLv, jint vehLv, jint heroLv,
    jint selWeapon, jint selVehicle, jint selHero, jint weaponMask,
    jfloat achDmg, jfloat achHp, jfloat achScrap) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine) return;
    PlayerUpgrades u;
    u.squadStartSize = squadStart;
    u.damageLevel = dmgLv;
    u.fireRateLevel = rateLv;
    u.healthLevel = hpLv;
    u.vehicleLevel = vehLv;
    u.heroLevel = heroLv;
    u.selectedWeapon = selWeapon;
    u.selectedVehicle = selVehicle;
    u.selectedHero = selHero;
    u.weaponUnlockedMask = weaponMask;
    u.achievementDamageBonus = achDmg;
    u.achievementHpBonus = achHp;
    u.achievementScrapBonus = achScrap;
    gEngine->configureUpgrades(u);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeStartGame(JNIEnv*, jclass, jint mode, jint chapter, jint chaosMult) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->startGame(static_cast<GameMode>(mode), chapter, chaosMult);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeStartMenuDemo(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->startMenuDemo();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSetPaused(JNIEnv*, jclass, jboolean paused) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->setPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSetTacticalCamera(JNIEnv*, jclass, jboolean tactical) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->setTacticalCamera(tactical == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSetQuality(JNIEnv*, jclass, jint q) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->setQuality(static_cast<QualityLevel>(q));
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSetAudioSettings(JNIEnv*, jclass, jboolean sfx, jboolean music) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->setAudioSettings(sfx == JNI_TRUE, music == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativePauseAudio(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->pauseAudio();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeResumeAudio(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->resumeAudio();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativePlayAchievementSound(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->playAchievementSound();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeAddDragDeltaX(JNIEnv*, jclass, jfloat deltaNormX) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->addPlayerDeltaNormX(deltaNormX);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSetTargetX(JNIEnv*, jclass, jfloat normX) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->setPlayerTargetNormX(normX);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeTriggerMerge(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->triggerMerge();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeTriggerUltimate(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->triggerUltimate();
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeTriggerChaosSurge(JNIEnv*, jclass, jint extraCount) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->triggerChaosSurge(extraCount);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativeSelectWeapon(JNIEnv*, jclass, jint weaponIdx) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->selectActiveWeapon(weaponIdx);
}

JNIEXPORT void JNICALL
Java_com_hordaszombis_game_NativeBridge_nativePollHud(JNIEnv* env, jclass, jintArray intsOut, jfloatArray floatsOut) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine) return;
    HudState h;
    gEngine->consumeHudState(h);

    jint iv[26] = {
        h.running, h.activeEnemies, h.peakEnemies, h.totalKills,
        h.squadCount, h.visualUnits, h.highestTier, h.currentWave,
        h.currentChapter, h.activeWeapon, h.canMerge, h.mergeCount,
        h.gatesPassed, h.barrelsExploded, h.bossesKilled, h.scrapEarned,
        h.coresEarned, h.xpEarned, h.damageTakenCount, h.tacticalCam,
        h.fps, h.lodLevel, h.barricadePhase, h.activeTurrets,
        h.chaosMultiplier, h.eventFlags
    };
    jfloat fv[7] = {
        h.squadHpPct, h.routeProgress, h.bossHpPct, h.ultimateCharge,
        h.vehicleHpPct, h.runDurationSec, h.barricadeHpPct
    };

    if (intsOut && env->GetArrayLength(intsOut) >= 26) {
        env->SetIntArrayRegion(intsOut, 0, 26, iv);
    }
    if (floatsOut && env->GetArrayLength(floatsOut) >= 7) {
        env->SetFloatArrayRegion(floatsOut, 0, 7, fv);
    }
}

// Returns number of active 3D->2D projected labels packed as 6 floats per label:
// [normX, normY, scale, kind, param1, param2]
JNIEXPORT jint JNICALL
Java_com_hordaszombis_game_NativeBridge_nativePollLabels(JNIEnv* env, jclass, jfloatArray outBuf) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gRenderer || !outBuf) return 0;
    const auto& labels = gRenderer->screenLabels();
    int maxLabels = env->GetArrayLength(outBuf) / 6;
    int count = std::min(static_cast<int>(labels.size()), maxLabels);
    if (count <= 0) return 0;

    float temp[6 * 64];
    count = std::min(count, 64);
    for (int i = 0; i < count; ++i) {
        temp[i * 6 + 0] = labels[i].normX;
        temp[i * 6 + 1] = labels[i].normY;
        temp[i * 6 + 2] = labels[i].scale;
        temp[i * 6 + 3] = static_cast<float>(labels[i].kind);
        temp[i * 6 + 4] = static_cast<float>(labels[i].param1);
        temp[i * 6 + 5] = static_cast<float>(labels[i].param2);
    }
    env->SetFloatArrayRegion(outBuf, 0, count * 6, temp);
    return count;
}

} // extern "C"
