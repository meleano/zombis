package com.hordaszombis.game

import android.animation.ObjectAnimator
import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.VibrationEffect
import android.os.Vibrator
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import java.text.NumberFormat
import java.util.Locale

class MainActivity : AppCompatActivity() {

    private lateinit var progress: GameProgress
    private lateinit var glView: GameGLView
    private lateinit var hudOverlay: HudOverlayView
    private lateinit var rootFrame: FrameLayout
    private lateinit var menuContainer: FrameLayout
    private lateinit var combatHudContainer: FrameLayout
    private lateinit var modalContainer: FrameLayout
    private lateinit var toastContainer: LinearLayout
    private lateinit var toastTitle: TextView
    private lateinit var toastReward: TextView

    // Live combat HUD widgets
    private lateinit var tvHordeCount: TextView
    private lateinit var tvSquadCount: TextView
    private lateinit var tvWaveInfo: TextView
    private lateinit var tvFps: TextView
    private lateinit var pbRoute: ProgressBar
    private lateinit var bossBarWrap: LinearLayout
    private lateinit var pbBoss: ProgressBar
    private lateinit var barricadeWrap: LinearLayout
    private lateinit var pbBarricade: ProgressBar
    private lateinit var btnCamToggle: TextView
    private lateinit var btnMerge: TextView
    private lateinit var btnUltimate: TextView
    private lateinit var btnChaosSurge: TextView
    private lateinit var weaponStrip: LinearLayout

    private val handler = Handler(Looper.getMainLooper())
    private val numFmt = NumberFormat.getIntegerInstance(Locale("es", "ES"))
    private var activeMode = 0 // 0=Campaign, 1=Endless, 2=Chaos
    private var inCombat = false
    private var runCommitted = false
    private var tacticalCam = false
    private var lastShownWeapon = -1
    private val toastQueue = ArrayDeque<AchievementDef>()
    private var toastShowing = false

    private val uiTick = object : Runnable {
        override fun run() {
            if (inCombat) {
                hudOverlay.refreshLabels()
                val hud = NativeBridge.pollHud()
                updateCombatHud(hud)
            }
            handler.postDelayed(this, 33) // ~30 Hz UI sync (zero impact on 60 FPS C++ GL thread!)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        progress = GameProgress(this)
        NativeBridge.nativeInit()
        progress.pushToNative()

        rootFrame = FrameLayout(this).apply {
            setBackgroundColor(Color.parseColor("#0B1018"))
        }

        // Layer 1: Native OpenGL ES 3.0 3D Engine
        glView = GameGLView(this)
        rootFrame.addView(glView, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))

        // Layer 2: 3D-Projected HD Labels Canvas (Gates, Crates, Floating Numbers)
        hudOverlay = HudOverlayView(this)
        rootFrame.addView(hudOverlay, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))

        // Layer 3: Combat HUD
        combatHudContainer = FrameLayout(this).apply { visibility = View.GONE }
        buildCombatHud()
        rootFrame.addView(combatHudContainer, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))

        // Layer 4: Main Menu over live 3D highway battle
        menuContainer = FrameLayout(this)
        rootFrame.addView(menuContainer, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))

        // Layer 5: Modal screens (Arsenal, Achievements, Settings, Pause, Post-Run)
        modalContainer = FrameLayout(this).apply {
            visibility = View.GONE
            setBackgroundColor(Color.argb(215, 8, 12, 20))
            isClickable = true
        }
        rootFrame.addView(modalContainer, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))

        // Layer 6: Animated Achievement Unlocked Toast Banner
        buildAchievementToast()
        rootFrame.addView(toastContainer, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP
        ).apply {
            topMargin = dp(38)
            leftMargin = dp(16)
            rightMargin = dp(16)
        })

        setContentView(rootFrame)
        hideSystemBars()
        rebuildMainMenu()
        NativeBridge.nativeStartMenuDemo()
    }

    override fun onResume() {
        super.onResume()
        hideSystemBars()
        glView.onResume()
        NativeBridge.nativeResumeAudio()
        handler.post(uiTick)
    }

    override fun onPause() {
        super.onPause()
        handler.removeCallbacks(uiTick)
        glView.onPause()
        NativeBridge.nativePauseAudio()
        progress.save()
    }

    private fun hideSystemBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.insetsController?.let {
                it.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
                it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = (
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or
                    View.SYSTEM_UI_FLAG_FULLSCREEN or
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                )
        }
    }

    // ========================================================================
    // UI Styling Helpers (Sleek Tactical Glassmorphism — Last Z / Top War vibe)
    // ========================================================================
    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()

    private fun pillBg(fillColor: Int, strokeColor: Int = Color.TRANSPARENT, radiusDp: Int = 12, strokeDp: Int = 1): GradientDrawable {
        return GradientDrawable().apply {
            setColor(fillColor)
            cornerRadius = dp(radiusDp).toFloat()
            if (strokeColor != Color.TRANSPARENT) setStroke(dp(strokeDp), strokeColor)
        }
    }

    private fun gradientBg(startColor: Int, endColor: Int, strokeColor: Int = Color.TRANSPARENT, radiusDp: Int = 14): GradientDrawable {
        return GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(startColor, endColor)).apply {
            cornerRadius = dp(radiusDp).toFloat()
            if (strokeColor != Color.TRANSPARENT) setStroke(dp(2), strokeColor)
        }
    }

    private fun makeBtn(
        label: String,
        bgStart: Int,
        bgEnd: Int,
        textColor: Int = Color.WHITE,
        textSp: Float = 14f,
        stroke: Int = Color.argb(90, 255, 255, 255),
        onClick: () -> Unit
    ): TextView {
        return TextView(this).apply {
            text = label
            textSize = textSp
            setTextColor(textColor)
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
            background = gradientBg(bgStart, bgEnd, stroke, 12)
            setPadding(dp(14), dp(11), dp(14), dp(11))
            setOnClickListener { onClick() }
        }
    }

    private fun vibratePulse(ms: Long) {
        try {
            @Suppress("DEPRECATION")
            val vib = getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator ?: return
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                vib.vibrate(VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE))
            } else {
                @Suppress("DEPRECATION")
                vib.vibrate(ms)
            }
        } catch (_: Throwable) {}
    }

    // ========================================================================
    // Main Menu (Rendered cleanly over the live 3D zombie highway skirmish!)
    // ========================================================================
    private fun rebuildMainMenu() {
        menuContainer.removeAllViews()
        val outer = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(28), dp(16), dp(18))
            // Subtle top/bottom vignette so text pops while keeping center 3D battle visible!
            background = GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                intArrayOf(Color.argb(215, 9, 14, 24), Color.argb(55, 9, 14, 24), Color.argb(235, 9, 14, 24))
            )
        }

        // Top Resource Strip (Commander Level, Scrap, Mutant Cores, Achievements)
        val resBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        fun addResPill(txt: String, stroke: Int) {
            resBar.addView(TextView(this).apply {
                text = txt
                textSize = 11.5f
                setTextColor(Color.WHITE)
                typeface = Typeface.DEFAULT_BOLD
                background = pillBg(Color.argb(200, 16, 24, 38), stroke, 20, 1)
                setPadding(dp(10), dp(5), dp(10), dp(5))
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                rightMargin = dp(6)
            })
        }
        addResPill("★ NV ${progress.commanderLevel}", Color.parseColor("#38BDF8"))
        addResPill("⚙ ${numFmt.format(progress.scrap)}", Color.parseColor("#FACC15"))
        addResPill("☢ ${progress.cores}", Color.parseColor("#4ADE80"))
        addResPill("🏆 ${progress.unlockedAchievements.size}/${GameProgress.ALL_ACHIEVEMENTS.size}", Color.parseColor("#FB923C"))
        outer.addView(resBar)

        // Heroic Game Title: HORDAS ZOMBIS
        val titleWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER_HORIZONTAL
            setPadding(0, dp(16), 0, dp(8))
        }
        titleWrap.addView(TextView(this).apply {
            text = Strings.appTitle
            textSize = 36f
            setTextColor(Color.parseColor("#FFF7ED"))
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
            letterSpacing = 0.08f
            setShadowLayer(16f, 0f, 5f, Color.parseColor("#DC2626"))
        })
        titleWrap.addView(TextView(this).apply {
            text = Strings.subtitle
            textSize = 11.5f
            setTextColor(Color.parseColor("#FDBA74"))
            typeface = Typeface.DEFAULT_BOLD
            letterSpacing = 0.06f
        })
        outer.addView(titleWrap)

        // Spacer leaves the live 3D highway battle proudly visible in the center!
        outer.addView(View(this), LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        // Active Loadout Summary Bar
        val loadoutCard = TextView(this).apply {
            text = "${Strings.t("Equipo", "Loadout")}: ${Strings.weaponName(progress.selectedWeapon)}  ·  " +
                "${Strings.vehicleName(progress.selectedVehicle)}  ·  ${Strings.heroSkillShort(progress.selectedHero)}"
            textSize = 11.5f
            setTextColor(Color.parseColor("#BAE6FD"))
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
            background = pillBg(Color.argb(190, 14, 24, 42), Color.parseColor("#0284C7"), 10, 1)
            setPadding(dp(10), dp(7), dp(10), dp(7))
            setOnClickListener { openArsenalModal() }
        }
        outer.addView(loadoutCard, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            bottomMargin = dp(10)
        })

        // Mode 1: CAMPAIGN Card with Chapter Selector (1..5)
        val campCard = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = pillBg(Color.argb(215, 17, 24, 39), Color.parseColor("#EA580C"), 14, 2)
            setPadding(dp(12), dp(10), dp(12), dp(10))
        }
        val campTop = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        val maxSelectableChap = (progress.maxChapterCleared + 1).coerceAtMost(5)
        if (progress.selectedChapter > maxSelectableChap) progress.selectedChapter = maxSelectableChap

        val btnPrevChap = makeBtn("◀", Color.parseColor("#334155"), Color.parseColor("#1E293B"), textSp = 13f) {
            progress.selectedChapter = if (progress.selectedChapter <= 1) maxSelectableChap else progress.selectedChapter - 1
            progress.save()
            rebuildMainMenu()
        }
        val tvChap = TextView(this).apply {
            text = Strings.chapterName(progress.selectedChapter)
            textSize = 13.5f
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
        }
        val btnNextChap = makeBtn("▶", Color.parseColor("#334155"), Color.parseColor("#1E293B"), textSp = 13f) {
            progress.selectedChapter = if (progress.selectedChapter >= maxSelectableChap) 1 else progress.selectedChapter + 1
            progress.save()
            rebuildMainMenu()
        }
        campTop.addView(btnPrevChap, LinearLayout.LayoutParams(dp(42), dp(36)))
        campTop.addView(tvChap, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        campTop.addView(btnNextChap, LinearLayout.LayoutParams(dp(42), dp(36)))
        campCard.addView(campTop)

        val btnPlayCamp = makeBtn(
            "▶  ${Strings.t("JUGAR CAMPAÑA", "PLAY CAMPAIGN")}",
            Color.parseColor("#F97316"), Color.parseColor("#DC2626"), textSp = 16f
        ) { startCombat(0, progress.selectedChapter, 1) }
        campCard.addView(btnPlayCamp, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            topMargin = dp(8)
        })
        outer.addView(campCard, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            bottomMargin = dp(9)
        })

        // Mode 2 & Mode 3 side by side: HORDA INFINITA + MODO CAOS
        val modeRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }

        // Endless Mode Card
        val endBtn = makeBtn(
            "♾ ${Strings.t("HORDA INFINITA", "ENDLESS HORDE")}\n" +
                "${Strings.t("Récord Oleada", "Best Wave")}: ${progress.bestEndlessWave} · ${Strings.t("Pico", "Peak")}: ${numFmt.format(progress.peakHorde)}",
            Color.parseColor("#7C3AED"), Color.parseColor("#4C1D95"), textSp = 12f
        ) { startCombat(1, ((progress.bestEndlessWave) % 5) + 1, 1) }
        modeRow.addView(endBtn, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f).apply {
            rightMargin = dp(6)
        })

        // Chaos Mode Card (with multiplier cycle x1, x2, x5, x10, x25!)
        val chaosWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = pillBg(Color.argb(215, 24, 16, 26), Color.parseColor("#EF4444"), 12, 2)
            setPadding(dp(8), dp(7), dp(8), dp(7))
        }
        val chaosMultipliers = intArrayOf(1, 2, 5, 10, 25)
        val btnChaosStart = makeBtn(
            "🔥 ${Strings.t("MODO CAOS", "CHAOS MODE")} ×${progress.selectedChaosMult}",
            Color.parseColor("#DC2626"), Color.parseColor("#991B1B"), textSp = 12.5f
        ) { startCombat(2, progress.selectedChapter, progress.selectedChaosMult) }
        val btnChaosCycle = TextView(this).apply {
            text = "${Strings.t("Multiplicador", "Multiplier")}: ×${progress.selectedChaosMult} (${Strings.t("tocar para cambiar", "tap to cycle")})"
            textSize = 10f
            setTextColor(Color.parseColor("#FCA5A5"))
            gravity = Gravity.CENTER
            setPadding(0, dp(4), 0, 0)
            setOnClickListener {
                val curIdx = chaosMultipliers.indexOf(progress.selectedChaosMult).let { if (it < 0) 0 else it }
                progress.selectedChaosMult = chaosMultipliers[(curIdx + 1) % chaosMultipliers.size]
                progress.save()
                rebuildMainMenu()
            }
        }
        chaosWrap.addView(btnChaosStart)
        chaosWrap.addView(btnChaosCycle)
        modeRow.addView(chaosWrap, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        outer.addView(modeRow, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            bottomMargin = dp(10)
        })

        // Bottom Tactical Bar: ARSENAL, LOGROS, AJUSTES
        val navRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        navRow.addView(makeBtn("🔫 ${Strings.t("ARSENAL", "ARSENAL")}",
            Color.parseColor("#0284C7"), Color.parseColor("#1D4ED8"), textSp = 13f) { openArsenalModal() },
            LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply { rightMargin = dp(6) })
        navRow.addView(makeBtn("🏆 ${Strings.t("LOGROS", "ACHIEVEMENTS")}",
            Color.parseColor("#D97706"), Color.parseColor("#B45309"), textSp = 13f) { openAchievementsModal() },
            LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply { rightMargin = dp(6) })
        navRow.addView(makeBtn("⚙ ${Strings.t("AJUSTES", "SETTINGS")}",
            Color.parseColor("#334155"), Color.parseColor("#1E293B"), textSp = 13f) { openSettingsModal() },
            LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 0.85f))
        outer.addView(navRow)

        menuContainer.addView(outer, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))
    }

    // ========================================================================
    // Combat HUD (Unrestricted Horde Counter, Boss Bar, Camera Toggle, Merge, Ultimate, Chaos Surge!)
    // ========================================================================
    private fun buildCombatHud() {
        val topWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(12), dp(22), dp(12), dp(6))
        }

        // Row 1: Live Horde Counter + Squad Counter + Camera Toggle + Pause
        val topRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }

        tvHordeCount = TextView(this).apply {
            text = "💀 0"
            textSize = 13.5f
            setTextColor(Color.parseColor("#FEE2E2"))
            typeface = Typeface.DEFAULT_BOLD
            background = pillBg(Color.argb(215, 127, 29, 29), Color.parseColor("#F87171"), 18, 1)
            setPadding(dp(10), dp(6), dp(10), dp(6))
        }
        tvSquadCount = TextView(this).apply {
            text = "🛡 ×6"
            textSize = 13.5f
            setTextColor(Color.parseColor("#E0F2FE"))
            typeface = Typeface.DEFAULT_BOLD
            background = pillBg(Color.argb(215, 12, 74, 110), Color.parseColor("#38BDF8"), 18, 1)
            setPadding(dp(10), dp(6), dp(10), dp(6))
        }
        btnCamToggle = TextView(this).apply {
            text = "🎥 3/4"
            textSize = 11.5f
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            background = pillBg(Color.argb(200, 30, 41, 59), Color.parseColor("#94A3B8"), 16, 1)
            setPadding(dp(9), dp(6), dp(9), dp(6))
            setOnClickListener {
                tacticalCam = !tacticalCam
                NativeBridge.nativeSetTacticalCamera(tacticalCam)
                text = if (tacticalCam) "🛰 TOP" else "🎥 3/4"
            }
        }
        val btnPause = TextView(this).apply {
            text = "⏸"
            textSize = 14f
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
            background = pillBg(Color.argb(200, 30, 41, 59), Color.parseColor("#94A3B8"), 16, 1)
            setPadding(dp(10), dp(5), dp(10), dp(5))
            setOnClickListener { openPauseModal() }
        }

        topRow.addView(tvHordeCount, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { rightMargin = dp(6) })
        topRow.addView(tvSquadCount, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { rightMargin = dp(6) })
        topRow.addView(View(this), LinearLayout.LayoutParams(0, 1, 1f))
        topRow.addView(btnCamToggle, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { rightMargin = dp(6) })
        topRow.addView(btnPause)
        topWrap.addView(topRow)

        // Row 2: Wave / Route Progress + FPS badge
        val midRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, dp(6), 0, 0)
        }
        tvWaveInfo = TextView(this).apply {
            text = "RUTA 1 · OLEADA 1"
            textSize = 11.5f
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            setShadowLayer(4f, 0f, 1f, Color.BLACK)
        }
        tvFps = TextView(this).apply {
            text = "60 FPS"
            textSize = 10.5f
            setTextColor(Color.parseColor("#86EFAC"))
            typeface = Typeface.MONOSPACE
            background = pillBg(Color.argb(170, 15, 23, 42), Color.TRANSPARENT, 8)
            setPadding(dp(6), dp(2), dp(6), dp(2))
        }
        midRow.addView(tvWaveInfo, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        midRow.addView(tvFps)
        topWrap.addView(midRow)

        pbRoute = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 1000
            progress = 0
            progressDrawable.setTint(Color.parseColor("#F97316"))
        }
        topWrap.addView(pbRoute, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(8)).apply {
            topMargin = dp(3)
        })

        // Colossal Boss Health Bar (dynamically visible!)
        bossBarWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            visibility = View.GONE
            background = pillBg(Color.argb(215, 69, 10, 10), Color.parseColor("#EF4444"), 10, 2)
            setPadding(dp(10), dp(5), dp(10), dp(6))
        }
        bossBarWrap.addView(TextView(this).apply {
            text = "☠ ${Strings.t("JEFE COLOSAL", "COLOSSAL BOSS")} ☠"
            textSize = 11.5f
            setTextColor(Color.parseColor("#FEF08A"))
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
        })
        pbBoss = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 1000
            progress = 1000
            progressDrawable.setTint(Color.parseColor("#EF4444"))
        }
        bossBarWrap.addView(pbBoss, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(10)).apply {
            topMargin = dp(2)
        })
        topWrap.addView(bossBarWrap, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            topMargin = dp(6)
        })

        // Barricade Last Stand Health Bar
        barricadeWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            visibility = View.GONE
            background = pillBg(Color.argb(190, 30, 41, 59), Color.parseColor("#FACC15"), 8, 1)
            setPadding(dp(8), dp(4), dp(8), dp(4))
        }
        barricadeWrap.addView(TextView(this).apply {
            text = "🧱 ${Strings.t("DEFENSA DE BARRICADA", "BARRICADE DEFENSE")}"
            textSize = 10.5f
            setTextColor(Color.parseColor("#FDE047"))
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
        })
        pbBarricade = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 1000
            progress = 1000
            progressDrawable.setTint(Color.parseColor("#FACC15"))
        }
        barricadeWrap.addView(pbBarricade, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(7)))
        topWrap.addView(barricadeWrap, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            topMargin = dp(4)
        })

        combatHudContainer.addView(topWrap, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP
        ))

        // Bottom Tactical Controls (Merge, Ultimate, Chaos +500 Surge, Weapon Switch Strip)
        val bottomWrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(12), dp(4), dp(12), dp(18))
        }

        val actionRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.BOTTOM
        }

        btnMerge = makeBtn("⚡ FUSIONAR", Color.parseColor("#F59E0B"), Color.parseColor("#B45309"), textSp = 13f) {
            NativeBridge.nativeTriggerMerge()
            vibratePulse(35)
        }
        btnChaosSurge = makeBtn("+500\nHORDA", Color.parseColor("#DC2626"), Color.parseColor("#7F1D1D"), textSp = 11.5f) {
            NativeBridge.nativeTriggerChaosSurge(500)
            vibratePulse(40)
        }.apply { visibility = View.GONE }

        btnUltimate = makeBtn("🔥 NAPALM\n35%", Color.parseColor("#0284C7"), Color.parseColor("#1E3A8A"), textSp = 12.5f) {
            NativeBridge.nativeTriggerUltimate()
            vibratePulse(65)
        }

        actionRow.addView(btnMerge, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        actionRow.addView(View(this), LinearLayout.LayoutParams(0, 1, 1f))
        actionRow.addView(btnChaosSurge, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            rightMargin = dp(8)
        })
        actionRow.addView(btnUltimate, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        bottomWrap.addView(actionRow)

        // Quick Weapon Selector Strip (shows unlocked weapons for instant mid-run switching!)
        weaponStrip = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
            setPadding(0, dp(8), 0, 0)
        }
        bottomWrap.addView(weaponStrip)

        combatHudContainer.addView(bottomWrap, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM
        ))
    }

    private fun rebuildWeaponStrip(activeWeapon: Int) {
        weaponStrip.removeAllViews()
        for (i in 0..5) {
            val unlocked = progress.isWeaponUnlocked(i) || i == activeWeapon
            if (!unlocked) continue
            val selected = (i == activeWeapon)
            val chip = TextView(this).apply {
                text = Strings.weaponShort(i)
                textSize = 10.5f
                setTextColor(if (selected) Color.BLACK else Color.WHITE)
                typeface = Typeface.DEFAULT_BOLD
                background = pillBg(
                    if (selected) Color.parseColor("#FACC15") else Color.argb(185, 15, 23, 42),
                    if (selected) Color.WHITE else Color.parseColor("#475569"),
                    10, 1
                )
                setPadding(dp(8), dp(5), dp(8), dp(5))
                setOnClickListener {
                    NativeBridge.nativeSelectWeapon(i)
                }
            }
            weaponStrip.addView(chip, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                leftMargin = dp(3)
                rightMargin = dp(3)
            })
        }
        lastShownWeapon = activeWeapon
    }

    private fun startCombat(mode: Int, chapter: Int, chaosMult: Int) {
        activeMode = mode
        inCombat = true
        runCommitted = false
        tacticalCam = false
        lastShownWeapon = -1

        progress.pushToNative()
        NativeBridge.nativeSetTacticalCamera(false)
        NativeBridge.nativeStartGame(mode, chapter, chaosMult)

        menuContainer.visibility = View.GONE
        modalContainer.visibility = View.GONE
        combatHudContainer.visibility = View.VISIBLE
        btnCamToggle.text = "🎥 3/4"
        btnChaosSurge.visibility = if (mode == 2) View.VISIBLE else View.GONE
        btnChaosSurge.text = "+500\n${Strings.t("HORDA", "HORDE")}"
        glView.touchEnabled = true
        hudOverlay.showLabels = true
        rebuildWeaponStrip(progress.selectedWeapon)
    }

    private fun returnToMainMenu() {
        inCombat = false
        glView.touchEnabled = false
        hudOverlay.showLabels = false
        hudOverlay.refreshLabels()
        combatHudContainer.visibility = View.GONE
        modalContainer.visibility = View.GONE
        menuContainer.visibility = View.VISIBLE
        progress.pushToNative()
        NativeBridge.nativeStartMenuDemo()
        rebuildMainMenu()
    }

    private fun updateCombatHud(hud: HudSnapshot) {
        tvHordeCount.text = "💀 ${numFmt.format(hud.activeEnemies)}"
        tvSquadCount.text = "🛡 ×${numFmt.format(hud.squadCount)} · ${Strings.tierName(hud.highestTier)}"

        tvWaveInfo.text = when (activeMode) {
            0 -> "${Strings.chapterName(hud.currentChapter)} · ${Strings.t("Oleada", "Wave")} ${hud.currentWave} · 💀${numFmt.format(hud.totalKills)}"
            1 -> "♾ ${Strings.t("HORDA INFINITA", "ENDLESS")} · ${Strings.t("Oleada", "Wave")} ${hud.currentWave} · 💀${numFmt.format(hud.totalKills)}"
            else -> "🔥 ${Strings.t("CAOS", "CHAOS")} ×${hud.chaosMultiplier} · ${Strings.t("Oleada", "Wave")} ${hud.currentWave} · 💀${numFmt.format(hud.totalKills)}"
        }
        pbRoute.progress = (hud.routeProgress * 1000f).toInt().coerceIn(0, 1000)

        tvFps.visibility = if (progress.showFps) View.VISIBLE else View.GONE
        if (progress.showFps) {
            val lodTag = if (hud.lodLevel > 0) " LOD" else ""
            tvFps.text = "${hud.fps} FPS$lodTag"
            tvFps.setTextColor(if (hud.fps >= 45) Color.parseColor("#86EFAC") else Color.parseColor("#FDE047"))
        }

        // Boss bar
        if (hud.bossHpPct > 0.001f) {
            bossBarWrap.visibility = View.VISIBLE
            pbBoss.progress = (hud.bossHpPct * 1000f).toInt().coerceIn(0, 1000)
        } else {
            bossBarWrap.visibility = View.GONE
        }

        // Barricade bar
        if (hud.barricadePhase && hud.barricadeHpPct > 0.001f) {
            barricadeWrap.visibility = View.VISIBLE
            pbBarricade.progress = (hud.barricadeHpPct * 1000f).toInt().coerceIn(0, 1000)
        } else {
            barricadeWrap.visibility = View.GONE
        }

        // Top War Merge button availability glow
        btnMerge.alpha = if (hud.canMerge) 1.0f else 0.42f
        btnMerge.isEnabled = hud.canMerge
        btnMerge.text = if (hud.canMerge) "⚡ ${Strings.t("FUSIONAR!", "MERGE!")}" else "⚡ ${Strings.t("FUSIONAR", "MERGE")}"

        // Hero Ultimate Charge
        val ultPct = (hud.ultimateCharge * 100f).toInt().coerceIn(0, 100)
        val ultReady = ultPct >= 100
        btnUltimate.isEnabled = ultReady
        btnUltimate.alpha = if (ultReady) 1.0f else 0.62f
        btnUltimate.text = if (ultReady) {
            "★ ${Strings.heroSkillShort(progress.selectedHero)}!\n${Strings.t("LISTA", "READY")}"
        } else {
            "${Strings.heroSkillShort(progress.selectedHero)}\n$ultPct%"
        }
        btnUltimate.background = if (ultReady) {
            gradientBg(Color.parseColor("#06B6D4"), Color.parseColor("#2563EB"), Color.parseColor("#FEF08A"), 12)
        } else {
            gradientBg(Color.parseColor("#1E293B"), Color.parseColor("#0F172A"), Color.parseColor("#475569"), 12)
        }

        if (hud.activeWeapon != lastShownWeapon) {
            rebuildWeaponStrip(hud.activeWeapon)
        }

        // Subtle haptics on boss/explosion events
        if ((hud.eventFlags and (1 shl 1)) != 0 || (hud.eventFlags and (1 shl 2)) != 0) {
            vibratePulse(90)
        } else if ((hud.eventFlags and (1 shl 6)) != 0) {
            vibratePulse(28)
        }

        // Live Real-Time Achievement Evaluation while playing!
        val unlockedNow = progress.evaluateAchievements(hud, activeMode)
        if (unlockedNow.isNotEmpty()) {
            progress.pushToNative()
            unlockedNow.forEach { enqueueAchievementToast(it) }
        }

        // Check End of Run (Victory = 3, Defeat = 4)
        if (!runCommitted && (hud.running == 3 || hud.running == 4)) {
            runCommitted = true
            val victory = (hud.running == 3)
            val endUnlocked = progress.commitRun(hud, activeMode, victory)
            endUnlocked.forEach { enqueueAchievementToast(it) }
            glView.touchEnabled = false
            hudOverlay.showLabels = false
            openPostRunModal(hud, victory)
        }
    }

    // ========================================================================
    // Animated Achievement Toast Notification
    // ========================================================================
    private fun buildAchievementToast() {
        toastContainer = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = gradientBg(Color.parseColor("#92400E"), Color.parseColor("#78350F"), Color.parseColor("#FACC15"), 14)
            setPadding(dp(14), dp(10), dp(14), dp(10))
            visibility = View.GONE
            elevation = dp(12).toFloat()
        }
        toastTitle = TextView(this).apply {
            textSize = 14f
            setTextColor(Color.parseColor("#FEF08A"))
            typeface = Typeface.DEFAULT_BOLD
        }
        toastReward = TextView(this).apply {
            textSize = 12f
            setTextColor(Color.WHITE)
        }
        toastContainer.addView(toastTitle)
        toastContainer.addView(toastReward)
    }

    private fun enqueueAchievementToast(ach: AchievementDef) {
        toastQueue.addLast(ach)
        if (!toastShowing) showNextToast()
    }

    private fun showNextToast() {
        val next = toastQueue.removeFirstOrNull() ?: run {
            toastShowing = false
            return
        }
        toastShowing = true
        NativeBridge.nativePlayAchievementSound()
        vibratePulse(55)

        val title = if (Strings.langEs) next.titleEs else next.titleEn
        val rew = if (Strings.langEs) next.rewardEs else next.rewardEn
        toastTitle.text = "🏆 ${Strings.t("LOGRO DESBLOQUEADO", "ACHIEVEMENT UNLOCKED")}: $title"
        toastReward.text = rew
        toastContainer.visibility = View.VISIBLE
        toastContainer.translationY = -dp(90).toFloat()
        ObjectAnimator.ofFloat(toastContainer, "translationY", -dp(90).toFloat(), 0f).apply {
            duration = 320
            start()
        }

        handler.postDelayed({
            ObjectAnimator.ofFloat(toastContainer, "translationY", 0f, -dp(110).toFloat()).apply {
                duration = 280
                start()
            }
            handler.postDelayed({
                toastContainer.visibility = View.GONE
                showNextToast()
            }, 300)
        }, 3100)
    }

    // ========================================================================
    // Modal Helpers + Pause / Post-Run / Arsenal / Achievements / Settings
    // ========================================================================
    private fun showModal(title: String, onClose: (() -> Unit)? = null, buildContent: (LinearLayout) -> Unit) {
        modalContainer.removeAllViews()
        val wrap = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(32), dp(16), dp(18))
        }
        val header = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, 0, 0, dp(10))
        }
        header.addView(TextView(this).apply {
            text = title
            textSize = 21f
            setTextColor(Color.parseColor("#FEF08A"))
            typeface = Typeface.DEFAULT_BOLD
        }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        if (onClose != null) {
            header.addView(makeBtn("✕", Color.parseColor("#475569"), Color.parseColor("#1E293B"), textSp = 14f) {
                modalContainer.visibility = View.GONE
                onClose()
            })
        }
        wrap.addView(header)

        val scroll = ScrollView(this)
        val content = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        buildContent(content)
        scroll.addView(content)
        wrap.addView(scroll, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        modalContainer.addView(wrap, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
        ))
        modalContainer.visibility = View.VISIBLE
    }

    private fun openPauseModal() {
        NativeBridge.nativeSetPaused(true)
        glView.touchEnabled = false
        showModal("⏸ ${Strings.t("PAUSA", "PAUSED")}") { c ->
            c.addView(makeBtn("▶ ${Strings.t("REANUDAR", "RESUME")}",
                Color.parseColor("#16A34A"), Color.parseColor("#15803D"), textSp = 16f) {
                modalContainer.visibility = View.GONE
                NativeBridge.nativeSetPaused(false)
                glView.touchEnabled = true
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(10) })

            c.addView(makeBtn("🔄 ${Strings.t("REINICIAR RUTA", "RESTART RUN")}",
                Color.parseColor("#D97706"), Color.parseColor("#B45309"), textSp = 15f) {
                startCombat(activeMode, progress.selectedChapter, if (activeMode == 2) progress.selectedChaosMult else 1)
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(10) })

            c.addView(makeBtn("🏠 ${Strings.t("VOLVER AL MENÚ", "MAIN MENU")}",
                Color.parseColor("#DC2626"), Color.parseColor("#991B1B"), textSp = 15f) {
                returnToMainMenu()
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
    }

    private fun openPostRunModal(hud: HudSnapshot, victory: Boolean) {
        val headline = if (victory) "🏆 ${Strings.t("¡RUTA COMPLETADA!", "ROUTE CLEARED!")}"
                       else "☠ ${Strings.t("ESCUADRÓN CAÍDO", "SQUAD OVERRUN")}"
        showModal(headline) { c ->
            val card = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                background = pillBg(Color.argb(220, 15, 23, 42),
                    if (victory) Color.parseColor("#22C55E") else Color.parseColor("#EF4444"), 14, 2)
                setPadding(dp(16), dp(14), dp(16), dp(14))
            }
            fun statLine(k: String, v: String, col: Int = Color.WHITE) {
                val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; setPadding(0, dp(4), 0, dp(4)) }
                row.addView(TextView(this).apply { text = k; textSize = 14f; setTextColor(Color.parseColor("#CBD5E1")) },
                    LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
                row.addView(TextView(this).apply { text = v; textSize = 15f; setTextColor(col); typeface = Typeface.DEFAULT_BOLD })
                card.addView(row)
            }
            statLine(Strings.t("Zombis eliminados", "Zombies eliminated"), numFmt.format(hud.totalKills), Color.parseColor("#F87171"))
            statLine(Strings.t("Pico simultáneo en pantalla", "Peak simultaneous horde"), numFmt.format(hud.peakEnemies), Color.parseColor("#FB923C"))
            statLine(Strings.t("Oleada alcanzada", "Wave reached"), "${hud.currentWave}")
            statLine(Strings.t("Fusiones realizadas", "Squad merges"), "${hud.mergeCount}", Color.parseColor("#FACC15"))
            statLine(Strings.t("Jefes colosales vencidos", "Colossal bosses slain"), "${hud.bossesKilled}")
            statLine(Strings.t("Chatarra obtenida", "Scrap earned"), "+${numFmt.format(hud.scrapEarned)}", Color.parseColor("#FDE047"))
            statLine(Strings.t("Núcleos mutantes", "Mutant cores"), "+${hud.coresEarned}", Color.parseColor("#4ADE80"))
            statLine(Strings.t("XP de Comandante", "Commander XP"), "+${numFmt.format(hud.xpEarned)}", Color.parseColor("#38BDF8"))
            c.addView(card, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(14) })

            if (victory && activeMode == 0 && hud.currentChapter < 5) {
                c.addView(makeBtn("▶ ${Strings.t("SIGUIENTE RUTA", "NEXT ROUTE")} (${hud.currentChapter + 1})",
                    Color.parseColor("#16A34A"), Color.parseColor("#15803D"), textSp = 15f) {
                    progress.selectedChapter = hud.currentChapter + 1
                    progress.save()
                    startCombat(0, progress.selectedChapter, 1)
                }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(9) })
            }

            c.addView(makeBtn("🔄 ${Strings.t("JUGAR DE NUEVO", "PLAY AGAIN")}",
                Color.parseColor("#F97316"), Color.parseColor("#EA580C"), textSp = 15f) {
                startCombat(activeMode, hud.currentChapter, if (activeMode == 2) progress.selectedChaosMult else 1)
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(9) })

            c.addView(makeBtn("🔫 ${Strings.t("IR AL ARSENAL", "GO TO ARSENAL")}",
                Color.parseColor("#0284C7"), Color.parseColor("#1D4ED8"), textSp = 14f) {
                returnToMainMenu()
                openArsenalModal()
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(9) })

            c.addView(makeBtn("🏠 ${Strings.t("MENÚ PRINCIPAL", "MAIN MENU")}",
                Color.parseColor("#334155"), Color.parseColor("#1E293B"), textSp = 14f) {
                returnToMainMenu()
            }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
    }

    // ========================================================================
    // Arsenal & Free Progression Upgrades Modal (Zero IAP!)
    // ========================================================================
    private fun openArsenalModal() {
        showModal("🔫 ${Strings.t("ARSENAL Y MEJORAS", "ARSENAL & UPGRADES")}  ·  ⚙ ${numFmt.format(progress.scrap)}", onClose = { rebuildMainMenu() }) { c ->
            fun sectionTitle(txt: String) {
                c.addView(TextView(this).apply {
                    text = txt
                    textSize = 14f
                    setTextColor(Color.parseColor("#38BDF8"))
                    typeface = Typeface.DEFAULT_BOLD
                    setPadding(0, dp(10), 0, dp(6))
                })
            }

            // Active Achievement Bonuses Summary
            val dmgBonus = ((progress.achievementDamageMult() - 1f) * 100f).toInt()
            val hpBonus = ((progress.achievementHpMult() - 1f) * 100f).toInt()
            val scrapBonus = ((progress.achievementScrapMult() - 1f) * 100f).toInt()
            c.addView(TextView(this).apply {
                text = "🏆 ${Strings.t("Bonos por Logros", "Achievement Bonuses")}:  +$dmgBonus% ${Strings.t("Daño", "DMG")}  ·  +$hpBonus% HP  ·  +$scrapBonus% ${Strings.t("Chatarra", "Scrap")}"
                textSize = 12f
                setTextColor(Color.parseColor("#FEF08A"))
                typeface = Typeface.DEFAULT_BOLD
                background = pillBg(Color.argb(210, 66, 32, 6), Color.parseColor("#D97706"), 10, 1)
                setPadding(dp(10), dp(7), dp(10), dp(7))
            })

            sectionTitle(Strings.t("MEJORAS DE ESCUADRÓN (100% CHATARRA JUGABLE)", "SQUAD UPGRADES (100% EARNED SCRAP)"))

            fun addUpgradeRow(name: String, level: Int, detail: String, onUpgrade: () -> Unit) {
                val cost = progress.upgradeCost(level)
                val canAfford = progress.scrap >= cost
                val row = LinearLayout(this).apply {
                    orientation = LinearLayout.HORIZONTAL
                    gravity = Gravity.CENTER_VERTICAL
                    background = pillBg(Color.argb(220, 17, 24, 39), Color.parseColor("#334155"), 10, 1)
                    setPadding(dp(12), dp(9), dp(10), dp(9))
                }
                val info = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
                info.addView(TextView(this).apply {
                    text = "$name  (Nv.$level)"
                    textSize = 13.5f
                    setTextColor(Color.WHITE)
                    typeface = Typeface.DEFAULT_BOLD
                })
                info.addView(TextView(this).apply {
                    text = detail
                    textSize = 11.5f
                    setTextColor(Color.parseColor("#94A3B8"))
                })
                row.addView(info, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
                row.addView(makeBtn(
                    "⚙ $cost",
                    if (canAfford) Color.parseColor("#16A34A") else Color.parseColor("#334155"),
                    if (canAfford) Color.parseColor("#15803D") else Color.parseColor("#1E293B"),
                    textSp = 12.5f
                ) {
                    if (progress.scrap >= cost) {
                        progress.scrap -= cost
                        onUpgrade()
                        progress.save()
                        progress.pushToNative()
                        NativeBridge.nativePlayAchievementSound()
                        openArsenalModal()
                    }
                })
                c.addView(row, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(6) })
            }

            addUpgradeRow(Strings.t("Escuadrón Inicial", "Starting Squad"), progress.squadStartSize - 5,
                "${Strings.t("Empiezas con", "Start with")} ${progress.squadStartSize} ${Strings.t("soldados", "soldiers")}") {
                progress.squadStartSize = (progress.squadStartSize + 2).coerceAtMost(30)
            }
            addUpgradeRow(Strings.t("Potencia de Fuego", "Firepower"), progress.damageLevel,
                "+${(progress.damageLevel - 1) * 22}% ${Strings.t("daño base", "base damage")}") {
                progress.damageLevel++
            }
            addUpgradeRow(Strings.t("Cadencia de Disparo", "Fire Rate"), progress.fireRateLevel,
                "+${(progress.fireRateLevel - 1) * 12}% ${Strings.t("velocidad de tiro", "fire speed")}") {
                progress.fireRateLevel++
            }
            addUpgradeRow(Strings.t("Blindaje de Tropas", "Troop Armor"), progress.healthLevel,
                "+${(progress.healthLevel - 1) * 20}% ${Strings.t("salud de tropas", "troop HP")}") {
                progress.healthLevel++
            }
            addUpgradeRow(Strings.t("Blindaje del Convoy", "Convoy Upgrade"), progress.vehicleLevel,
                "+${(progress.vehicleLevel - 1) * 28}% ${Strings.t("potencia de vehículo", "vehicle power")}") {
                progress.vehicleLevel++
            }
            addUpgradeRow(Strings.t("Poder de Héroe", "Hero Ultimate"), progress.heroLevel,
                "+${(progress.heroLevel - 1) * 30}% ${Strings.t("daño de habilidad", "ultimate power")}") {
                progress.heroLevel++
            }

            // Weapons (6)
            sectionTitle(Strings.t("ARMAS PRINCIPALES (DESBLOQUEABLES POR LOGROS)", "PRIMARY WEAPONS (UNLOCKED BY ACHIEVEMENTS)"))
            for (i in 0..5) {
                val unlocked = progress.isWeaponUnlocked(i)
                val selected = progress.selectedWeapon == i
                val req = GameProgress.ALL_ACHIEVEMENTS.find { it.unlockWeapon == i }
                val sub = if (unlocked) {
                    if (selected) Strings.t("✓ Equipada", "✓ Equipped") else Strings.t("Desbloqueada — tocar para equipar", "Unlocked — tap to equip")
                } else {
                    "🔒 ${if (Strings.langEs) req?.descEs else req?.descEn}"
                }
                c.addView(makeSelectableCard(Strings.weaponName(i), sub, unlocked, selected) {
                    progress.selectedWeapon = i
                    progress.save()
                    progress.pushToNative()
                    openArsenalModal()
                }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(6) })
            }

            // Vehicles (1..3)
            sectionTitle(Strings.t("VEHÍCULOS BLINDADOS DE CONVOY", "ARMORED CONVOY VEHICLES"))
            for (v in 1..3) {
                val unlocked = progress.isVehicleUnlocked(v)
                val selected = progress.selectedVehicle == v
                val req = GameProgress.ALL_ACHIEVEMENTS.find { it.unlockVehicle == v }
                val sub = if (unlocked) {
                    if (selected) Strings.t("✓ En convoy", "✓ Active in convoy") else Strings.t("Listo — tocar para desplegar", "Ready — tap to deploy")
                } else {
                    "🔒 ${if (Strings.langEs) req?.descEs else req?.descEn}"
                }
                c.addView(makeSelectableCard(Strings.vehicleName(v), sub, unlocked, selected) {
                    progress.selectedVehicle = v
                    progress.save()
                    progress.pushToNative()
                    openArsenalModal()
                }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(6) })
            }

            // Heroes (0..3)
            sectionTitle(Strings.t("HÉROES Y HABILIDADES ULTIMATE", "HEROES & ULTIMATE ABILITIES"))
            for (h in 0..3) {
                val unlocked = progress.isHeroUnlocked(h)
                val selected = progress.selectedHero == h
                val req = GameProgress.ALL_ACHIEVEMENTS.find { it.unlockHero == h }
                val sub = if (unlocked) {
                    if (selected) Strings.t("✓ Comandante activo", "✓ Active commander") else Strings.t("Listo — tocar para elegir", "Ready — tap to select")
                } else {
                    "🔒 ${if (Strings.langEs) req?.descEs else req?.descEn}"
                }
                c.addView(makeSelectableCard(Strings.heroName(h), sub, unlocked, selected) {
                    progress.selectedHero = h
                    progress.save()
                    progress.pushToNative()
                    openArsenalModal()
                }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(6) })
            }
        }
    }

    private fun makeSelectableCard(title: String, sub: String, unlocked: Boolean, selected: Boolean, onSelect: () -> Unit): LinearLayout {
        return LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = pillBg(
                when {
                    selected -> Color.argb(230, 12, 74, 110)
                    unlocked -> Color.argb(215, 17, 24, 39)
                    else -> Color.argb(170, 15, 18, 26)
                },
                when {
                    selected -> Color.parseColor("#38BDF8")
                    unlocked -> Color.parseColor("#475569")
                    else -> Color.parseColor("#1E293B")
                },
                10, if (selected) 2 else 1
            )
            setPadding(dp(12), dp(9), dp(12), dp(9))
            addView(TextView(context).apply {
                text = title
                textSize = 14f
                setTextColor(if (unlocked) Color.WHITE else Color.parseColor("#64748B"))
                typeface = Typeface.DEFAULT_BOLD
            })
            addView(TextView(context).apply {
                text = sub
                textSize = 11.5f
                setTextColor(if (selected) Color.parseColor("#7DD3FC") else if (unlocked) Color.parseColor("#94A3B8") else Color.parseColor("#F59E0B"))
            })
            if (unlocked && !selected) setOnClickListener { onSelect() }
        }
    }

    // ========================================================================
    // Progressive Achievements Screen (32 Milestones, Bronze -> Legend)
    // ========================================================================
    private fun openAchievementsModal() {
        val count = progress.unlockedAchievements.size
        val total = GameProgress.ALL_ACHIEVEMENTS.size
        showModal("🏆 ${Strings.t("LOGROS", "ACHIEVEMENTS")} ($count/$total)", onClose = { rebuildMainMenu() }) { c ->
            for (ach in GameProgress.ALL_ACHIEVEMENTS) {
                val done = progress.unlockedAchievements.contains(ach.id)
                val cur = progress.metricValue(ach.metric).coerceAtMost(ach.target)
                val tierCol = when (ach.tier) {
                    AchTier.BRONZE -> Color.parseColor("#D97706")
                    AchTier.SILVER -> Color.parseColor("#94A3B8")
                    AchTier.GOLD -> Color.parseColor("#FACC15")
                    AchTier.LEGEND -> Color.parseColor("#C084FC")
                }
                val tierLabel = when (ach.tier) {
                    AchTier.BRONZE -> Strings.t("BRONCE", "BRONZE")
                    AchTier.SILVER -> Strings.t("PLATA", "SILVER")
                    AchTier.GOLD -> Strings.t("ORO", "GOLD")
                    AchTier.LEGEND -> Strings.t("LEYENDA", "LEGEND")
                }

                val card = LinearLayout(this).apply {
                    orientation = LinearLayout.VERTICAL
                    background = pillBg(
                        if (done) Color.argb(225, 20, 44, 34) else Color.argb(215, 17, 24, 39),
                        if (done) Color.parseColor("#22C55E") else tierCol,
                        12, if (done) 2 else 1
                    )
                    setPadding(dp(12), dp(9), dp(12), dp(9))
                }

                val head = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
                head.addView(TextView(this).apply {
                    text = "${if (done) "✅ " else ""}${if (Strings.langEs) ach.titleEs else ach.titleEn}"
                    textSize = 14f
                    setTextColor(Color.WHITE)
                    typeface = Typeface.DEFAULT_BOLD
                }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
                head.addView(TextView(this).apply {
                    text = tierLabel
                    textSize = 10.5f
                    setTextColor(tierCol)
                    typeface = Typeface.DEFAULT_BOLD
                })
                card.addView(head)

                card.addView(TextView(this).apply {
                    text = "${if (Strings.langEs) ach.descEs else ach.descEn}  (${numFmt.format(cur)} / ${numFmt.format(ach.target)})"
                    textSize = 11.5f
                    setTextColor(Color.parseColor("#CBD5E1"))
                })
                card.addView(TextView(this).apply {
                    text = "🎁 ${if (Strings.langEs) ach.rewardEs else ach.rewardEn}"
                    textSize = 11.5f
                    setTextColor(if (done) Color.parseColor("#86EFAC") else Color.parseColor("#FDE047"))
                    typeface = Typeface.DEFAULT_BOLD
                })

                val pb = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
                    max = ach.target
                    progress = cur
                    progressDrawable.setTint(if (done) Color.parseColor("#22C55E") else tierCol)
                }
                card.addView(pb, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(6)).apply { topMargin = dp(4) })

                c.addView(card, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(7) })
            }
        }
    }

    // ========================================================================
    // Settings Screen (Language ES/EN, Graphics Quality w/ Zero Enemy Cap, Audio, FPS)
    // ========================================================================
    private fun openSettingsModal() {
        showModal("⚙ ${Strings.t("AJUSTES", "SETTINGS")}", onClose = { rebuildMainMenu() }) { c ->
            fun addToggleRow(label: String, valueText: String, onTap: () -> Unit) {
                val row = LinearLayout(this).apply {
                    orientation = LinearLayout.HORIZONTAL
                    gravity = Gravity.CENTER_VERTICAL
                    background = pillBg(Color.argb(220, 17, 24, 39), Color.parseColor("#334155"), 12, 1)
                    setPadding(dp(14), dp(11), dp(12), dp(11))
                }
                row.addView(TextView(this).apply {
                    text = label
                    textSize = 14f
                    setTextColor(Color.WHITE)
                    typeface = Typeface.DEFAULT_BOLD
                }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
                row.addView(makeBtn(valueText, Color.parseColor("#0284C7"), Color.parseColor("#1D4ED8"), textSp = 12.5f) {
                    onTap()
                })
                c.addView(row, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(8) })
            }

            addToggleRow(Strings.t("Idioma / Language", "Language / Idioma"), if (progress.langEs) "ESPAÑOL" else "ENGLISH") {
                progress.langEs = !progress.langEs
                Strings.langEs = progress.langEs
                progress.save()
                openSettingsModal()
            }

            addToggleRow(Strings.t("Calidad Gráfica (nunca limita enemigos)", "Graphics Quality (never caps enemies)"),
                Strings.qualityName(progress.qualityLevel)) {
                progress.qualityLevel = (progress.qualityLevel + 1) % 4
                progress.save()
                progress.pushToNative()
                openSettingsModal()
            }

            addToggleRow(Strings.t("Efectos de Sonido (SFX)", "Sound Effects (SFX)"),
                if (progress.sfxEnabled) Strings.t("SÍ", "ON") else Strings.t("NO", "OFF")) {
                progress.sfxEnabled = !progress.sfxEnabled
                progress.save()
                progress.pushToNative()
                openSettingsModal()
            }

            addToggleRow(Strings.t("Música Dinámica", "Dynamic Music"),
                if (progress.musicEnabled) Strings.t("SÍ", "ON") else Strings.t("NO", "OFF")) {
                progress.musicEnabled = !progress.musicEnabled
                progress.save()
                progress.pushToNative()
                openSettingsModal()
            }

            addToggleRow(Strings.t("Mostrar contador FPS / LOD", "Show FPS / LOD Counter"),
                if (progress.showFps) Strings.t("SÍ", "ON") else Strings.t("NO", "OFF")) {
                progress.showFps = !progress.showFps
                progress.save()
                openSettingsModal()
            }

            c.addView(TextView(this).apply {
                text = Strings.t(
                    "Motor nativo C++20 + OpenGL ES 3.0 Instancing.\nSin restricciones de enemigos · Sin compras integradas.",
                    "Native C++20 + OpenGL ES 3.0 Instancing Engine.\nUnrestricted enemy hordes · Zero in-app purchases."
                )
                textSize = 11.5f
                setTextColor(Color.parseColor("#94A3B8"))
                gravity = Gravity.CENTER
                setPadding(0, dp(14), 0, dp(14))
            })

            c.addView(makeBtn("🗑 ${Strings.t("REINICIAR PROGRESO", "RESET PROGRESS")}",
                Color.parseColor("#991B1B"), Color.parseColor("#7F1D1D"), textSp = 13f) {
                AlertDialog.Builder(this)
                    .setTitle(Strings.t("¿Reiniciar todo el progreso?", "Reset all progress?"))
                    .setMessage(Strings.t("Se borrarán tus mejoras, récords y logros.", "All upgrades, records, and achievements will be reset."))
                    .setPositiveButton(Strings.t("Sí, reiniciar", "Yes, reset")) { _, _ ->
                        progress.resetAll()
                        progress.pushToNative()
                        openSettingsModal()
                    }
                    .setNegativeButton(Strings.t("Cancelar", "Cancel"), null)
                    .show()
            })
        }
    }
}
