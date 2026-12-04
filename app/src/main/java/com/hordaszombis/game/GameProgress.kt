package com.hordaszombis.game

import android.content.Context
import android.content.SharedPreferences

enum class AchTier { BRONZE, SILVER, GOLD, LEGEND }

enum class AchMetric {
    TOTAL_KILLS,
    PEAK_HORDE,
    CHAPTER_CLEARED,
    ENDLESS_WAVE,
    TOTAL_MERGES,
    HIGHEST_TIER,
    GATES_PASSED,
    BARRELS_EXPLODED,
    BOSSES_KILLED,
    NO_DAMAGE_CLEAR
}

data class AchievementDef(
    val id: String,
    val tier: AchTier,
    val metric: AchMetric,
    val target: Int,
    val titleEs: String,
    val titleEn: String,
    val descEs: String,
    val descEn: String,
    val rewardEs: String,
    val rewardEn: String,
    val unlockWeapon: Int = -1,
    val unlockVehicle: Int = -1,
    val unlockHero: Int = -1,
    val bonusDamagePct: Int = 0,
    val bonusHpPct: Int = 0,
    val bonusScrapPct: Int = 0,
    val scrapGift: Int = 0
)

class GameProgress(context: Context) {
    private val prefs: SharedPreferences = context.getSharedPreferences("hordas_zombis_save_v1", Context.MODE_PRIVATE)

    // Resources (100% earned through gameplay, zero IAP)
    var scrap: Int = 0
    var cores: Int = 0
    var xp: Int = 0
    var commanderLevel: Int = 1

    // Upgrades
    var squadStartSize: Int = 6
    var damageLevel: Int = 1
    var fireRateLevel: Int = 1
    var healthLevel: Int = 1
    var vehicleLevel: Int = 1
    var heroLevel: Int = 1

    // Loadout selection
    var selectedWeapon: Int = 0
    var selectedVehicle: Int = 1 // Buggy starts unlocked so Z Route convoy feel is instant!
    var selectedHero: Int = 0
    var selectedChapter: Int = 1
    var selectedChaosMult: Int = 3

    // Lifetime records
    var totalKills: Int = 0
    var peakHorde: Int = 0
    var maxChapterCleared: Int = 0
    var bestEndlessWave: Int = 0
    var totalMerges: Int = 0
    var highestTierReached: Int = 1
    var totalGatesPassed: Int = 0
    var totalBarrelsExploded: Int = 0
    var totalBossesKilled: Int = 0
    var noDamageClears: Int = 0

    // Settings
    var langEs: Boolean = true
    var qualityLevel: Int = 2 // HIGH
    var sfxEnabled: Boolean = true
    var musicEnabled: Boolean = true
    var showFps: Boolean = true

    val unlockedAchievements = mutableSetOf<String>()

    companion object {
        val ALL_ACHIEVEMENTS: List<AchievementDef> = listOf(
            // --- KILLS LINE (Unlocks all 6 weapons progressively!) ---
            AchievementDef("kills_50", AchTier.BRONZE, AchMetric.TOTAL_KILLS, 50,
                "Primera Limpieza", "First Sweep",
                "Elimina 50 zombis en total", "Eliminate 50 zombies total",
                "Desbloquea: Escopeta Sweeper + 120 Chatarra", "Unlocks: Sweeper Shotgun + 120 Scrap",
                unlockWeapon = 1, scrapGift = 120),
            AchievementDef("kills_300", AchTier.BRONZE, AchMetric.TOTAL_KILLS, 300,
                "Cazador de Oleadas", "Wave Hunter",
                "Elimina 300 zombis en total", "Eliminate 300 zombies total",
                "Desbloquea: Minigun Vulcan + 5% Daño", "Unlocks: Vulcan Minigun + 5% Damage",
                unlockWeapon = 2, bonusDamagePct = 5, scrapGift = 220),
            AchievementDef("kills_1500", AchTier.SILVER, AchMetric.TOTAL_KILLS, 1500,
                "Muro de Plomo", "Wall of Lead",
                "Elimina 1.500 zombis en total", "Eliminate 1,500 zombies total",
                "Desbloquea: Lanzallamas + 8% Daño", "Unlocks: Flamethrower + 8% Damage",
                unlockWeapon = 3, bonusDamagePct = 8, scrapGift = 400),
            AchievementDef("kills_5000", AchTier.GOLD, AchMetric.TOTAL_KILLS, 5000,
                "Exterminador Masivo", "Mass Exterminator",
                "Elimina 5.000 zombis en total", "Eliminate 5,000 zombies total",
                "Desbloquea: Lanzacohetes Hydra + 10% Daño", "Unlocks: Hydra Rocket Launcher + 10% Damage",
                unlockWeapon = 4, bonusDamagePct = 10, scrapGift = 750),
            AchievementDef("kills_15000", AchTier.GOLD, AchMetric.TOTAL_KILLS, 15000,
                "Tormenta Eléctrica", "Electric Storm",
                "Elimina 15.000 zombis en total", "Eliminate 15,000 zombies total",
                "Desbloquea: Cañón Tesla + 12% Daño", "Unlocks: Tesla Cannon + 12% Damage",
                unlockWeapon = 5, bonusDamagePct = 12, scrapGift = 1200),
            AchievementDef("kills_50000", AchTier.LEGEND, AchMetric.TOTAL_KILLS, 50000,
                "Leyenda del Apocalipsis", "Apocalypse Legend",
                "Elimina 50.000 zombis en total", "Eliminate 50,000 zombies total",
                "+25% Daño y +20% Chatarra permanentes", "+25% Damage & +20% Scrap permanently",
                bonusDamagePct = 25, bonusScrapPct = 20, scrapGift = 2500),

            // --- SIMULTANEOUS HORDE LINE (Rewards embracing massive unrestricted hordes!) ---
            AchievementDef("horde_100", AchTier.BRONZE, AchMetric.PEAK_HORDE, 100,
                "Marea Creciente", "Rising Tide",
                "Enfrenta 100 zombis simultáneos en pantalla", "Face 100 simultaneous zombies on screen",
                "+5% Salud de Escuadrón + 100 Chatarra", "+5% Squad HP + 100 Scrap",
                bonusHpPct = 5, scrapGift = 100),
            AchievementDef("horde_300", AchTier.SILVER, AchMetric.PEAK_HORDE, 300,
                "Avalancha Zombi", "Zombie Avalanche",
                "Enfrenta 300 zombis simultáneos en pantalla", "Face 300 simultaneous zombies on screen",
                "Desbloquea: APC Blindado + 8% Salud", "Unlocks: Armored APC + 8% HP",
                unlockVehicle = 2, bonusHpPct = 8, scrapGift = 300),
            AchievementDef("horde_1000", AchTier.GOLD, AchMetric.PEAK_HORDE, 1000,
                "Mar de Muertos", "Sea of the Dead",
                "Enfrenta 1.000 zombis simultáneos en pantalla", "Face 1,000 simultaneous zombies on screen",
                "Desbloquea: Tanque Titán + 12% Salud", "Unlocks: Titan Siege Tank + 12% HP",
                unlockVehicle = 3, bonusHpPct = 12, scrapGift = 650),
            AchievementDef("horde_3000", AchTier.GOLD, AchMetric.PEAK_HORDE, 3000,
                "Tsunami Sin Fin", "Endless Tsunami",
                "Enfrenta 3.000 zombis simultáneos en pantalla", "Face 3,000 simultaneous zombies on screen",
                "+15% Daño y +15% Chatarra", "+15% Damage & +15% Scrap",
                bonusDamagePct = 15, bonusScrapPct = 15, scrapGift = 1000),
            AchievementDef("horde_10000", AchTier.LEGEND, AchMetric.PEAK_HORDE, 10000,
                "Horda Sin Restricciones", "Unrestricted Horde",
                "Desata 10.000 zombis simultáneos en pantalla", "Unleash 10,000 simultaneous zombies on screen",
                "+30% Daño y +30% Salud permanentes", "+30% Damage & +30% HP permanently",
                bonusDamagePct = 30, bonusHpPct = 30, scrapGift = 2500),

            // --- CAMPAIGN CHAPTERS (Unlocks Heroes!) ---
            AchievementDef("chap_1", AchTier.BRONZE, AchMetric.CHAPTER_CLEARED, 1,
                "Autopista Despejada", "Highway Cleared",
                "Completa la Ruta 1: Autopista en Ruinas", "Clear Route 1: Ruined Highway",
                "Desbloquea Héroe: Dra. Frost (Criopulso)", "Unlocks Hero: Dr. Frost (Cryo Pulse)",
                unlockHero = 1, bonusScrapPct = 5, scrapGift = 250),
            AchievementDef("chap_2", AchTier.SILVER, AchMetric.CHAPTER_CLEARED, 2,
                "Superviviente del Puente", "Bridge Survivor",
                "Completa la Ruta 2: Puente Colapsado", "Clear Route 2: Collapsed Bridge",
                "Desbloquea Héroe: Ing. Kael (Drones)", "Unlocks Hero: Eng. Kael (Drones)",
                unlockHero = 2, bonusDamagePct = 6, scrapGift = 400),
            AchievementDef("chap_3", AchTier.SILVER, AchMetric.CHAPTER_CLEARED, 3,
                "Fuego Industrial", "Industrial Fire",
                "Completa la Ruta 3: Distrito Industrial", "Clear Route 3: Industrial District",
                "+10% Chatarra y +8% Salud", "+10% Scrap & +8% HP",
                bonusHpPct = 8, bonusScrapPct = 10, scrapGift = 600),
            AchievementDef("chap_4", AchTier.GOLD, AchMetric.CHAPTER_CLEARED, 4,
                "Tormenta en el Desierto", "Desert Storm",
                "Completa la Ruta 4: Desierto Militar", "Clear Route 4: Military Desert",
                "Desbloquea Héroe: Gral. Nova (Orbital)", "Unlocks Hero: Gen. Nova (Orbital)",
                unlockHero = 3, bonusDamagePct = 10, scrapGift = 850),
            AchievementDef("chap_5", AchTier.LEGEND, AchMetric.CHAPTER_CLEARED, 5,
                "Redención de Zona Cero", "Ground Zero Redemption",
                "Completa la Ruta 5: Zona Cero", "Clear Route 5: Ground Zero",
                "+20% Daño, +20% Salud, +20% Chatarra", "+20% Damage, +20% HP, +20% Scrap",
                bonusDamagePct = 20, bonusHpPct = 20, bonusScrapPct = 20, scrapGift = 2000),

            // --- TOP WAR MERGE MASTERY ---
            AchievementDef("merge_1", AchTier.BRONZE, AchMetric.TOTAL_MERGES, 1,
                "Primera Fusión", "First Merge",
                "Realiza tu primera fusión de tropas", "Perform your first squad merge",
                "+5% Daño + 100 Chatarra", "+5% Damage + 100 Scrap",
                bonusDamagePct = 5, scrapGift = 100),
            AchievementDef("merge_15", AchTier.SILVER, AchMetric.TOTAL_MERGES, 15,
                "Comandante de Élite", "Elite Commander",
                "Realiza 15 fusiones de tropas", "Perform 15 squad merges",
                "+8% Salud + 250 Chatarra", "+8% HP + 250 Scrap",
                bonusHpPct = 8, scrapGift = 250),
            AchievementDef("merge_60", AchTier.GOLD, AchMetric.TOTAL_MERGES, 60,
                "Maestro de Fusión", "Merge Master",
                "Realiza 60 fusiones de tropas", "Perform 60 squad merges",
                "+12% Daño + 600 Chatarra", "+12% Damage + 600 Scrap",
                bonusDamagePct = 12, scrapGift = 600),
            AchievementDef("tier_3", AchTier.SILVER, AchMetric.HIGHEST_TIER, 3,
                "Armadura Pesada", "Heavy Armor",
                "Despliega una unidad Pesada (Rango 3)", "Deploy a Heavy unit (Tier 3)",
                "+6% Daño y +6% Salud", "+6% Damage & +6% HP",
                bonusDamagePct = 6, bonusHpPct = 6, scrapGift = 300),
            AchievementDef("tier_4", AchTier.GOLD, AchMetric.HIGHEST_TIER, 4,
                "Protocolo Cyber-Mech", "Cyber-Mech Protocol",
                "Fusiona hasta desplegar un Cyber-Mech (Rango 4)", "Merge up to deploy a Cyber-Mech (Tier 4)",
                "+15% Daño + 800 Chatarra", "+15% Damage + 800 Scrap",
                bonusDamagePct = 15, scrapGift = 800),

            // --- GATES, BARRELS, BOSSES & ENDLESS ---
            AchievementDef("gates_10", AchTier.BRONZE, AchMetric.GATES_PASSED, 10,
                "Táctico de Carretera", "Highway Tactician",
                "Cruza 10 puertas multiplicadoras", "Cross 10 multiplier gates",
                "+5% Chatarra + 100 Chatarra", "+5% Scrap + 100 Scrap",
                bonusScrapPct = 5, scrapGift = 100),
            AchievementDef("gates_50", AchTier.SILVER, AchMetric.GATES_PASSED, 50,
                "Multiplicador Experto", "Multiplier Expert",
                "Cruza 50 puertas multiplicadoras", "Cross 50 multiplier gates",
                "+10% Chatarra + 350 Chatarra", "+10% Scrap + 350 Scrap",
                bonusScrapPct = 10, scrapGift = 350),
            AchievementDef("barrels_10", AchTier.BRONZE, AchMetric.BARRELS_EXPLODED, 10,
                "Pirómano Táctico", "Tactical Pyro",
                "Detona 10 barriles explosivos", "Detonate 10 explosive barrels",
                "+5% Daño + 120 Chatarra", "+5% Damage + 120 Scrap",
                bonusDamagePct = 5, scrapGift = 120),
            AchievementDef("barrels_60", AchTier.SILVER, AchMetric.BARRELS_EXPLODED, 60,
                "Reacción en Cadena", "Chain Reaction",
                "Detona 60 barriles explosivos", "Detonate 60 explosive barrels",
                "+10% Daño + 400 Chatarra", "+10% Damage + 400 Scrap",
                bonusDamagePct = 10, scrapGift = 400),
            AchievementDef("boss_1", AchTier.BRONZE, AchMetric.BOSSES_KILLED, 1,
                "Matagigantes", "Giant Slayer",
                "Derrota a tu primer Jefe Colosal", "Defeat your first Colossal Boss",
                "+8% Daño + 250 Chatarra", "+8% Damage + 250 Scrap",
                bonusDamagePct = 8, scrapGift = 250),
            AchievementDef("boss_5", AchTier.SILVER, AchMetric.BOSSES_KILLED, 5,
                "Cazador de Colosos", "Colossus Hunter",
                "Derrota a 5 Jefes Colosales", "Defeat 5 Colossal Bosses",
                "+12% Salud + 500 Chatarra", "+12% HP + 500 Scrap",
                bonusHpPct = 12, scrapGift = 500),
            AchievementDef("boss_20", AchTier.LEGEND, AchMetric.BOSSES_KILLED, 20,
                "Némesis Titánica", "Titan Nemesis",
                "Derrota a 20 Jefes Colosales", "Defeat 20 Colossal Bosses",
                "+20% Daño y +20% Salud", "+20% Damage & +20% HP",
                bonusDamagePct = 20, bonusHpPct = 20, scrapGift = 1500),
            AchievementDef("endless_5", AchTier.BRONZE, AchMetric.ENDLESS_WAVE, 5,
                "Resistencia Infinita", "Endless Resistance",
                "Alcanza la Oleada 5 en Modo Infinito", "Reach Wave 5 in Endless Mode",
                "+8% Chatarra + 200 Chatarra", "+8% Scrap + 200 Scrap",
                bonusScrapPct = 8, scrapGift = 200),
            AchievementDef("endless_12", AchTier.GOLD, AchMetric.ENDLESS_WAVE, 12,
                "Bastión Inquebrantable", "Unbreakable Bastion",
                "Alcanza la Oleada 12 en Modo Infinito", "Reach Wave 12 in Endless Mode",
                "+15% Salud + 700 Chatarra", "+15% HP + 700 Scrap",
                bonusHpPct = 15, scrapGift = 700),
            AchievementDef("endless_25", AchTier.LEGEND, AchMetric.ENDLESS_WAVE, 25,
                "Inmortal de la Carretera", "Highway Immortal",
                "Alcanza la Oleada 25 en Modo Infinito", "Reach Wave 25 in Endless Mode",
                "+25% Daño y +25% Chatarra", "+25% Damage & +25% Scrap",
                bonusDamagePct = 25, bonusScrapPct = 25, scrapGift = 2000),
            AchievementDef("nodmg_1", AchTier.GOLD, AchMetric.NO_DAMAGE_CLEAR, 1,
                "Intocable", "Untouchable",
                "Completa una Ruta de Campaña sin recibir daño", "Clear a Campaign Route without taking damage",
                "+15% Daño y +15% Salud", "+15% Damage & +15% HP",
                bonusDamagePct = 15, bonusHpPct = 15, scrapGift = 900)
        )
    }

    init {
        load()
    }

    fun load() {
        scrap = prefs.getInt("scrap", 150)
        cores = prefs.getInt("cores", 0)
        xp = prefs.getInt("xp", 0)
        commanderLevel = prefs.getInt("commanderLevel", 1)

        squadStartSize = prefs.getInt("squadStartSize", 6)
        damageLevel = prefs.getInt("damageLevel", 1)
        fireRateLevel = prefs.getInt("fireRateLevel", 1)
        healthLevel = prefs.getInt("healthLevel", 1)
        vehicleLevel = prefs.getInt("vehicleLevel", 1)
        heroLevel = prefs.getInt("heroLevel", 1)

        selectedWeapon = prefs.getInt("selectedWeapon", 0)
        selectedVehicle = prefs.getInt("selectedVehicle", 1)
        selectedHero = prefs.getInt("selectedHero", 0)
        selectedChapter = prefs.getInt("selectedChapter", 1)
        selectedChaosMult = prefs.getInt("selectedChaosMult", 3)

        totalKills = prefs.getInt("totalKills", 0)
        peakHorde = prefs.getInt("peakHorde", 0)
        maxChapterCleared = prefs.getInt("maxChapterCleared", 0)
        bestEndlessWave = prefs.getInt("bestEndlessWave", 0)
        totalMerges = prefs.getInt("totalMerges", 0)
        highestTierReached = prefs.getInt("highestTierReached", 1)
        totalGatesPassed = prefs.getInt("totalGatesPassed", 0)
        totalBarrelsExploded = prefs.getInt("totalBarrelsExploded", 0)
        totalBossesKilled = prefs.getInt("totalBossesKilled", 0)
        noDamageClears = prefs.getInt("noDamageClears", 0)

        langEs = prefs.getBoolean("langEs", true)
        qualityLevel = prefs.getInt("qualityLevel", 2)
        sfxEnabled = prefs.getBoolean("sfxEnabled", true)
        musicEnabled = prefs.getBoolean("musicEnabled", true)
        showFps = prefs.getBoolean("showFps", true)

        unlockedAchievements.clear()
        val saved = prefs.getStringSet("unlockedAch", emptySet()) ?: emptySet()
        unlockedAchievements.addAll(saved)
        Strings.langEs = langEs
    }

    fun save() {
        prefs.edit()
            .putInt("scrap", scrap)
            .putInt("cores", cores)
            .putInt("xp", xp)
            .putInt("commanderLevel", commanderLevel)
            .putInt("squadStartSize", squadStartSize)
            .putInt("damageLevel", damageLevel)
            .putInt("fireRateLevel", fireRateLevel)
            .putInt("healthLevel", healthLevel)
            .putInt("vehicleLevel", vehicleLevel)
            .putInt("heroLevel", heroLevel)
            .putInt("selectedWeapon", selectedWeapon)
            .putInt("selectedVehicle", selectedVehicle)
            .putInt("selectedHero", selectedHero)
            .putInt("selectedChapter", selectedChapter)
            .putInt("selectedChaosMult", selectedChaosMult)
            .putInt("totalKills", totalKills)
            .putInt("peakHorde", peakHorde)
            .putInt("maxChapterCleared", maxChapterCleared)
            .putInt("bestEndlessWave", bestEndlessWave)
            .putInt("totalMerges", totalMerges)
            .putInt("highestTierReached", highestTierReached)
            .putInt("totalGatesPassed", totalGatesPassed)
            .putInt("totalBarrelsExploded", totalBarrelsExploded)
            .putInt("totalBossesKilled", totalBossesKilled)
            .putInt("noDamageClears", noDamageClears)
            .putBoolean("langEs", langEs)
            .putInt("qualityLevel", qualityLevel)
            .putBoolean("sfxEnabled", sfxEnabled)
            .putBoolean("musicEnabled", musicEnabled)
            .putBoolean("showFps", showFps)
            .putStringSet("unlockedAch", unlockedAchievements.toSet())
            .apply()
    }

    fun resetAll() {
        prefs.edit().clear().apply()
        load()
    }

    fun isWeaponUnlocked(idx: Int): Boolean {
        if (idx == 0) return true
        return ALL_ACHIEVEMENTS.any { it.unlockWeapon == idx && unlockedAchievements.contains(it.id) }
    }

    fun isVehicleUnlocked(idx: Int): Boolean {
        if (idx <= 1) return true // None & Gun Buggy available immediately
        return ALL_ACHIEVEMENTS.any { it.unlockVehicle == idx && unlockedAchievements.contains(it.id) }
    }

    fun isHeroUnlocked(idx: Int): Boolean {
        if (idx == 0) return true // Cmdr Vega Napalm available immediately
        return ALL_ACHIEVEMENTS.any { it.unlockHero == idx && unlockedAchievements.contains(it.id) }
    }

    fun weaponUnlockMask(): Int {
        var mask = 1
        for (i in 1..5) if (isWeaponUnlocked(i)) mask = mask or (1 shl i)
        return mask
    }

    fun achievementDamageMult(): Float {
        val pct = ALL_ACHIEVEMENTS.filter { unlockedAchievements.contains(it.id) }.sumOf { it.bonusDamagePct }
        return 1.0f + pct / 100.0f
    }

    fun achievementHpMult(): Float {
        val pct = ALL_ACHIEVEMENTS.filter { unlockedAchievements.contains(it.id) }.sumOf { it.bonusHpPct }
        return 1.0f + pct / 100.0f
    }

    fun achievementScrapMult(): Float {
        val pct = ALL_ACHIEVEMENTS.filter { unlockedAchievements.contains(it.id) }.sumOf { it.bonusScrapPct }
        return 1.0f + pct / 100.0f
    }

    fun metricValue(metric: AchMetric, liveRun: HudSnapshot? = null, mode: Int = 0): Int {
        val runKills = liveRun?.totalKills ?: 0
        val runPeak = liveRun?.peakEnemies ?: 0
        val runMerges = liveRun?.mergeCount ?: 0
        val runTier = liveRun?.highestTier ?: 1
        val runGates = liveRun?.gatesPassed ?: 0
        val runBarrels = liveRun?.barrelsExploded ?: 0
        val runBosses = liveRun?.bossesKilled ?: 0
        val runWave = if (mode == 1) (liveRun?.currentWave ?: 0) else 0

        return when (metric) {
            AchMetric.TOTAL_KILLS -> totalKills + runKills
            AchMetric.PEAK_HORDE -> maxOf(peakHorde, runPeak)
            AchMetric.CHAPTER_CLEARED -> maxChapterCleared
            AchMetric.ENDLESS_WAVE -> maxOf(bestEndlessWave, runWave)
            AchMetric.TOTAL_MERGES -> totalMerges + runMerges
            AchMetric.HIGHEST_TIER -> maxOf(highestTierReached, runTier)
            AchMetric.GATES_PASSED -> totalGatesPassed + runGates
            AchMetric.BARRELS_EXPLODED -> totalBarrelsExploded + runBarrels
            AchMetric.BOSSES_KILLED -> totalBossesKilled + runBosses
            AchMetric.NO_DAMAGE_CLEAR -> noDamageClears
        }
    }

    // Evaluates all 32 achievements and returns newly unlocked ones!
    fun evaluateAchievements(liveRun: HudSnapshot? = null, mode: Int = 0): List<AchievementDef> {
        val newlyUnlocked = mutableListOf<AchievementDef>()
        for (ach in ALL_ACHIEVEMENTS) {
            if (unlockedAchievements.contains(ach.id)) continue
            if (metricValue(ach.metric, liveRun, mode) >= ach.target) {
                unlockedAchievements.add(ach.id)
                scrap += ach.scrapGift
                newlyUnlocked.add(ach)
            }
        }
        if (newlyUnlocked.isNotEmpty()) save()
        return newlyUnlocked
    }

    // Commit end-of-run totals cleanly
    fun commitRun(hud: HudSnapshot, mode: Int, victory: Boolean): List<AchievementDef> {
        totalKills += hud.totalKills
        peakHorde = maxOf(peakHorde, hud.peakEnemies)
        totalMerges += hud.mergeCount
        highestTierReached = maxOf(highestTierReached, hud.highestTier)
        totalGatesPassed += hud.gatesPassed
        totalBarrelsExploded += hud.barrelsExploded
        totalBossesKilled += hud.bossesKilled
        if (mode == 1) bestEndlessWave = maxOf(bestEndlessWave, hud.currentWave)
        if (mode == 0 && victory) {
            maxChapterCleared = maxOf(maxChapterCleared, hud.currentChapter)
            if (hud.damageTakenCount == 0) noDamageClears++
        }

        scrap += hud.scrapEarned
        cores += hud.coresEarned
        xp += hud.xpEarned
        while (xp >= commanderLevel * 300) {
            xp -= commanderLevel * 300
            commanderLevel++
        }
        save()
        return evaluateAchievements(null, mode)
    }

    fun upgradeCost(level: Int): Int = 80 + level * level * 45

    fun pushToNative() {
        NativeBridge.nativeConfigureUpgrades(
            squadStartSize, damageLevel, fireRateLevel, healthLevel, vehicleLevel, heroLevel,
            selectedWeapon, selectedVehicle, selectedHero, weaponUnlockMask(),
            achievementDamageMult(), achievementHpMult(), achievementScrapMult()
        )
        NativeBridge.nativeSetQuality(qualityLevel)
        NativeBridge.nativeSetAudioSettings(sfxEnabled, musicEnabled)
    }
}
