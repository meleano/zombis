package com.hordaszombis.game

object Strings {
    var langEs: Boolean = true

    fun t(es: String, en: String): String = if (langEs) es else en

    val appTitle: String get() = "HORDAS ZOMBIS"
    val subtitle: String get() = t("SUPERVIVENCIA SIN LÍMITES · 0% PAGOS", "UNRESTRICTED HORDE SURVIVAL · ZERO PAYWALL")

    fun chapterName(chapter: Int): String = when (chapter) {
        1 -> t("Ruta 1: Autopista en Ruinas", "Route 1: Ruined Highway")
        2 -> t("Ruta 2: Puente Colapsado", "Route 2: Collapsed Bridge")
        3 -> t("Ruta 3: Distrito Industrial", "Route 3: Industrial District")
        4 -> t("Ruta 4: Desierto Militar", "Route 4: Military Desert")
        5 -> t("Ruta 5: Zona Cero", "Route 5: Ground Zero")
        else -> t("Ruta $chapter: Sector Extremo", "Route $chapter: Extreme Sector")
    }

    fun weaponName(idx: Int): String = when (idx) {
        0 -> t("Rifle Táctico", "Tactical Rifle")
        1 -> t("Escopeta Sweeper", "Sweeper Shotgun")
        2 -> t("Minigun Vulcan", "Vulcan Minigun")
        3 -> t("Lanzallamas", "Flamethrower")
        4 -> t("Lanzacohetes", "Rocket Launcher")
        5 -> t("Cañón Tesla", "Tesla Cannon")
        else -> "Rifle"
    }

    fun weaponShort(idx: Int): String = when (idx) {
        0 -> "RIFLE"
        1 -> t("ESCOPETA", "SHOTGUN")
        2 -> "MINIGUN"
        3 -> t("LLAMAS", "FLAME")
        4 -> t("COHETES", "ROCKET")
        5 -> "TESLA"
        else -> "RIFLE"
    }

    fun vehicleName(idx: Int): String = when (idx) {
        0 -> t("Sin Vehículo", "No Vehicle")
        1 -> t("Buggy Artillado", "Gun Buggy")
        2 -> t("APC Blindado", "Armored APC")
        3 -> t("Tanque Titán", "Titan Siege Tank")
        else -> "Buggy"
    }

    fun heroName(idx: Int): String = when (idx) {
        0 -> t("Cmdte. Vega (Napalm)", "Cmdr. Vega (Napalm)")
        1 -> t("Dra. Frost (Criopulso)", "Dr. Frost (Cryo Pulse)")
        2 -> t("Ing. Kael (Drones)", "Eng. Kael (Drones)")
        3 -> t("Gral. Nova (Orbital)", "Gen. Nova (Orbital)")
        else -> "Vega"
    }

    fun heroSkillShort(idx: Int): String = when (idx) {
        0 -> "NAPALM"
        1 -> t("CRIO", "CRYO")
        2 -> "DRONES"
        3 -> "ORBITAL"
        else -> "ULTI"
    }

    fun tierName(tier: Int): String = when (tier) {
        1 -> t("Tropa", "Trooper")
        2 -> t("Élite", "Elite")
        3 -> t("Pesado", "Heavy")
        4 -> "MECH"
        else -> "T$tier"
    }

    fun qualityName(q: Int): String = when (q) {
        0 -> t("Bajo", "Low")
        1 -> t("Medio", "Medium")
        2 -> t("Alto", "High")
        3 -> "Ultra"
        else -> t("Alto", "High")
    }
}
