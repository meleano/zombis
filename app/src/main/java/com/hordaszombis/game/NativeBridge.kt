package com.hordaszombis.game

data class HudSnapshot(
    val running: Int = 0,
    val activeEnemies: Int = 0,
    val peakEnemies: Int = 0,
    val totalKills: Int = 0,
    val squadCount: Int = 0,
    val visualUnits: Int = 0,
    val highestTier: Int = 1,
    val currentWave: Int = 1,
    val currentChapter: Int = 1,
    val activeWeapon: Int = 0,
    val canMerge: Boolean = false,
    val mergeCount: Int = 0,
    val gatesPassed: Int = 0,
    val barrelsExploded: Int = 0,
    val bossesKilled: Int = 0,
    val scrapEarned: Int = 0,
    val coresEarned: Int = 0,
    val xpEarned: Int = 0,
    val damageTakenCount: Int = 0,
    val tacticalCam: Boolean = false,
    val fps: Int = 60,
    val lodLevel: Int = 0,
    val barricadePhase: Boolean = false,
    val activeTurrets: Int = 0,
    val chaosMultiplier: Int = 1,
    val eventFlags: Int = 0,
    val squadHpPct: Float = 1f,
    val routeProgress: Float = 0f,
    val bossHpPct: Float = 0f,
    val ultimateCharge: Float = 0f,
    val vehicleHpPct: Float = 1f,
    val runDurationSec: Float = 0f,
    val barricadeHpPct: Float = 1f
)

object NativeBridge {
    init {
        System.loadLibrary("hordaszombis")
    }

    @JvmStatic external fun nativeInit()
    @JvmStatic external fun nativeOnSurfaceCreated()
    @JvmStatic external fun nativeOnSurfaceChanged(width: Int, height: Int)
    @JvmStatic external fun nativeRenderFrame()

    @JvmStatic external fun nativeConfigureUpgrades(
        squadStart: Int, dmgLv: Int, rateLv: Int, hpLv: Int, vehLv: Int, heroLv: Int,
        selWeapon: Int, selVehicle: Int, selHero: Int, weaponMask: Int,
        achDmg: Float, achHp: Float, achScrap: Float
    )

    @JvmStatic external fun nativeStartGame(mode: Int, chapter: Int, chaosMult: Int)
    @JvmStatic external fun nativeStartMenuDemo()
    @JvmStatic external fun nativeSetPaused(paused: Boolean)
    @JvmStatic external fun nativeSetTacticalCamera(tactical: Boolean)
    @JvmStatic external fun nativeSetQuality(quality: Int)
    @JvmStatic external fun nativeSetAudioSettings(sfx: Boolean, music: Boolean)
    @JvmStatic external fun nativePauseAudio()
    @JvmStatic external fun nativeResumeAudio()
    @JvmStatic external fun nativePlayAchievementSound()

    @JvmStatic external fun nativeAddDragDeltaX(deltaNormX: Float)
    @JvmStatic external fun nativeSetTargetX(normX: Float)
    @JvmStatic external fun nativeTriggerMerge()
    @JvmStatic external fun nativeTriggerUltimate()
    @JvmStatic external fun nativeTriggerChaosSurge(extraCount: Int)
    @JvmStatic external fun nativeSelectWeapon(weaponIdx: Int)

    @JvmStatic external fun nativePollHud(intsOut: IntArray, floatsOut: FloatArray)
    @JvmStatic external fun nativePollLabels(outBuf: FloatArray): Int

    private val intBuf = IntArray(26)
    private val floatBuf = FloatArray(7)

    fun pollHud(): HudSnapshot {
        nativePollHud(intBuf, floatBuf)
        return HudSnapshot(
            running = intBuf[0],
            activeEnemies = intBuf[1],
            peakEnemies = intBuf[2],
            totalKills = intBuf[3],
            squadCount = intBuf[4],
            visualUnits = intBuf[5],
            highestTier = intBuf[6],
            currentWave = intBuf[7],
            currentChapter = intBuf[8],
            activeWeapon = intBuf[9],
            canMerge = intBuf[10] != 0,
            mergeCount = intBuf[11],
            gatesPassed = intBuf[12],
            barrelsExploded = intBuf[13],
            bossesKilled = intBuf[14],
            scrapEarned = intBuf[15],
            coresEarned = intBuf[16],
            xpEarned = intBuf[17],
            damageTakenCount = intBuf[18],
            tacticalCam = intBuf[19] != 0,
            fps = intBuf[20],
            lodLevel = intBuf[21],
            barricadePhase = intBuf[22] != 0,
            activeTurrets = intBuf[23],
            chaosMultiplier = intBuf[24],
            eventFlags = intBuf[25],
            squadHpPct = floatBuf[0],
            routeProgress = floatBuf[1],
            bossHpPct = floatBuf[2],
            ultimateCharge = floatBuf[3],
            vehicleHpPct = floatBuf[4],
            runDurationSec = floatBuf[5],
            barricadeHpPct = floatBuf[6]
        )
    }
}
