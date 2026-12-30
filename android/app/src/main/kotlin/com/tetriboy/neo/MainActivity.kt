package com.tetriboy.neo

import android.content.Context
import android.os.Build
import android.os.Bundle
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.view.KeyEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.net.HttpURLConnection
import java.net.URL
import kotlin.math.PI
import kotlin.math.floor
import kotlin.math.sin
import kotlin.random.Random

private data class BgBrick(
    var xFrac: Float,
    var yFrac: Float,
    var speed: Float,
    var type: Int,
    var rot: Int,
    var scale: Float,
    var alpha: Float
)

class MainActivity : ComponentActivity() {
    private val game = TetrisGame()
    private val cpuGame = TetrisGame()
    private val cpu = CpuPlayer()
    private val net = NetworkManager()
    private val sound by lazy { SoundEngine(applicationContext) }

    private var vsCpu by mutableStateOf(false)
    private var cpuDiff by mutableStateOf(CpuDifficulty.MEDIUM)
    private var themeIdx by mutableIntStateOf(0)
    private var showGhost by mutableStateOf(true)
    private var sfxEnabled by mutableStateOf(true)
    private var bgmMode by mutableStateOf(BgmMode.CHIPTUNE1)
    private var startLevel by mutableIntStateOf(1)
    private var hapticsEnabled by mutableStateOf(true)
    private var swapRotate by mutableStateOf(false)
    private var lanIp by mutableStateOf("127.0.0.1")

    private var optionsOpen by mutableStateOf(false)
    private var cpuMenuOpen by mutableStateOf(false)
    private var soloMenuOpen by mutableStateOf(false)
    private var selectedSoloMode by mutableStateOf(SoloMode.MARATHON)
    private var lanMenuOpen by mutableStateOf(false)
    private var aboutOpen by mutableStateOf(false)
    private var statsOpen by mutableStateOf(false)
    private var achievementsOpen by mutableStateOf(false)
    private var achResetStage by mutableIntStateOf(0)
    private var updateTag by mutableStateOf("")
    private var tick by mutableLongStateOf(0L)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        loadPrefs()
        sound.start()

        setContent {
            TetriboyApp()
        }
    }

    override fun onDestroy() {
        savePrefs()
        sound.stop()
        if (net.status == NetStatus.Connected) net.sendQuit()
        net.disconnect()
        super.onDestroy()
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen && !statsOpen && !achievementsOpen) {
            when (keyCode) {
                KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_A -> { game.moveLeft(); return true }
                KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_D -> { game.moveRight(); return true }
                KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_S -> { game.softDrop(); return true }
                KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_SPACE -> { game.hardDrop(); return true }
                KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_X -> { rotatePrimary(); return true }
                KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_Z -> { rotateSecondary(); return true }
                KeyEvent.KEYCODE_BUTTON_Y, KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_C -> {
                    game.holdPiece(); return true
                }
                KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_P -> { game.togglePause(); return true }
            }
        }
        return super.onKeyDown(keyCode, event)
    }

    private fun rotatePrimary() {
        if (swapRotate) game.rotateCcw() else game.rotateCw()
    }

    private fun rotateSecondary() {
        if (swapRotate) game.rotateCw() else game.rotateCcw()
    }

    @Suppress("DEPRECATION")
    private fun vibrateMs(ms: Long, amplitude: Int = 180) {
        if (!hapticsEnabled) return
        val vibrator: Vibrator? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            val vm = getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as? VibratorManager
            vm?.defaultVibrator
        } else {
            getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
        }
        vibrator?.vibrate(VibrationEffect.createOneShot(ms, amplitude.coerceIn(1, 255)))
    }

    private fun loadPrefs() {
        val p = getSharedPreferences("tetriboy_prefs", Context.MODE_PRIVATE)
        themeIdx = p.getInt("theme_idx", 0).coerceIn(0, THEMES.lastIndex)
        showGhost = p.getBoolean("show_ghost", true)
        sfxEnabled = p.getBoolean("sfx_enabled", true)
        val mIdx = p.getInt("bgm_mode", if (p.getBoolean("bgm_enabled", true)) 0 else 4)
        bgmMode = BgmMode.entries.getOrElse(mIdx) { BgmMode.CHIPTUNE1 }
        startLevel = p.getInt("start_level", 1).coerceIn(1, 15)
        hapticsEnabled = p.getBoolean("haptics_enabled", true)
        swapRotate = p.getBoolean("swap_rotate", false)
        lanIp = p.getString("lan_ip", "127.0.0.1") ?: "127.0.0.1"
        game.highScore = p.getInt("high_score", 0)
        game.bestSprintTime = p.getFloat("best_sprint", 0f).toDouble()
        game.bestUltraScore = p.getInt("best_ultra", 0)
        game.bestSurvivalTime = p.getFloat("best_survival", 0f).toDouble()
        game.gamesPlayed = p.getInt("games_played", 0)
        game.totalLines = p.getInt("total_lines", 0)
        game.totalTetrises = p.getInt("total_tetrises", 0)
        game.totalTSpins = p.getInt("total_tspins", 0)
        game.maxCombo = p.getInt("max_combo", 0)
        game.totalWins = p.getInt("total_wins", 0)
        game.achievementsMask = p.getInt("achievements_mask", 0)
        game.startLevel = startLevel
        sound.sfxEnabled = sfxEnabled
        sound.setMusicMode(bgmMode)
    }

    private fun savePrefs() {
        getSharedPreferences("tetriboy_prefs", Context.MODE_PRIVATE).edit()
            .putInt("theme_idx", themeIdx)
            .putBoolean("show_ghost", showGhost)
            .putBoolean("sfx_enabled", sfxEnabled)
            .putInt("bgm_mode", bgmMode.ordinal)
            .putInt("start_level", startLevel)
            .putBoolean("haptics_enabled", hapticsEnabled)
            .putBoolean("swap_rotate", swapRotate)
            .putString("lan_ip", lanIp)
            .putInt("high_score", game.highScore)
            .putFloat("best_sprint", game.bestSprintTime.toFloat())
            .putInt("best_ultra", game.bestUltraScore)
            .putFloat("best_survival", game.bestSurvivalTime.toFloat())
            .putInt("games_played", game.gamesPlayed)
            .putInt("total_lines", game.totalLines)
            .putInt("total_tetrises", game.totalTetrises)
            .putInt("total_tspins", game.totalTSpins)
            .putInt("max_combo", game.maxCombo)
            .putInt("total_wins", game.totalWins)
            .putInt("achievements_mask", game.achievementsMask)
            .apply()
    }

    private fun startMatch(withCpu: Boolean) {
        vsCpu = withCpu
        net.resetOpponentState()
        game.startLevel = startLevel
        game.startNewGame(if (withCpu) SoloMode.MARATHON else selectedSoloMode)
        if (vsCpu) {
            cpuGame.startLevel = startLevel
            cpuGame.startNewGame()
            cpu.reset(cpuDiff)
        } else if (net.status == NetStatus.Connected) {
            net.sendStart()
        }
    }

    @Composable
    fun TetriboyApp() {
        val theme = THEMES[themeIdx]
        var oppState by remember { mutableStateOf(OpponentState()) }
        var netStatus by remember { mutableStateOf(NetStatus.Offline) }
        var netMsg by remember { mutableStateOf("") }
        var prevState by remember { mutableStateOf(GameState.Title) }
        var prevNetStatus by remember { mutableStateOf(NetStatus.Offline) }

        val bgBricks = remember {
            List(16) {
                BgBrick(
                    xFrac = Random.nextFloat() * 0.86f + 0.04f,
                    yFrac = Random.nextFloat() * 1.15f - 0.15f,
                    speed = Random.nextFloat() * 0.07f + 0.06f,
                    type = Random.nextInt(7),
                    rot = Random.nextInt(4),
                    scale = Random.nextFloat() * 0.22f + 0.56f,
                    alpha = Random.nextFloat() * 0.14f + 0.22f
                )
            }
        }

        LaunchedEffect(Unit) {
            withContext(Dispatchers.IO) {
                try {
                    val conn = URL("https://api.github.com/repos/darkside281/Tetriboy/releases/latest")
                        .openConnection() as HttpURLConnection
                    conn.connectTimeout = 4000
                    conn.readTimeout = 4000
                    conn.setRequestProperty("User-Agent", "TetriboyNeo")
                    if (conn.responseCode == 200) {
                        val body = conn.inputStream.bufferedReader().use { it.readText() }
                        val m = Regex("\"tag_name\"\\s*:\\s*\"([^\"]+)\"").find(body)
                        val tag = m?.groupValues?.getOrNull(1) ?: ""
                        if (tag.isNotEmpty() && tag != "v1.0.2") {
                            updateTag = tag
                        }
                    }
                    conn.disconnect()
                } catch (_: Exception) {
                }
            }
        }

        LaunchedEffect(Unit) {
            var lastNs = System.nanoTime()
            var syncTimer = 0.0
            while (true) {
                val now = System.nanoTime()
                val dt = ((now - lastNs) / 1_000_000_000.0).coerceIn(0.0, 0.05)
                lastNs = now

                for (b in bgBricks) {
                    b.yFrac += (b.speed * dt).toFloat()
                    if (b.yFrac > 1.12f) {
                        b.yFrac = -0.20f
                        b.xFrac = Random.nextFloat() * 0.86f + 0.04f
                        b.type = Random.nextInt(7)
                        b.rot = Random.nextInt(4)
                    }
                }

                game.update(dt)

                if (vsCpu && (game.state == GameState.Playing || game.state == GameState.LineClear)) {
                    cpu.update(cpuGame, dt)
                    cpuGame.update(dt)
                    cpuGame.consumeSfx()
                    val outG = game.consumeOutgoingGarbage()
                    if (outG > 0) cpuGame.queueGarbage(outG)
                    val cpuG = cpuGame.consumeOutgoingGarbage()
                    if (cpuG > 0) game.queueGarbage(cpuG)

                    val grid = cpuGame.serializeVisibleBoard()
                    val cells = IntArray(200) { i -> if (grid[i] in '0'..'7') grid[i] - '0' else -1 }
                    oppState = OpponentState(
                        valid = true,
                        cells = cells,
                        score = cpuGame.score,
                        lines = cpuGame.lines,
                        level = cpuGame.level,
                        gameOver = cpuGame.state == GameState.GameOver
                    )
                    if (oppState.gameOver) game.endMatchWin()
                }

                net.setDiscoveryActive(lanMenuOpen)
                net.poll()
                val foundIp = net.consumeDiscoveredIp()
                if (foundIp != null && lanIp != foundIp) {
                    lanIp = foundIp
                    savePrefs()
                }
                if (prevNetStatus == NetStatus.Connected && net.status != NetStatus.Connected) {
                    net.disconnect()
                    game.returnToTitle()
                }
                prevNetStatus = net.status
                netStatus = net.status
                netMsg = net.statusMsg
                if (net.status == NetStatus.Connected) {
                    if (lanMenuOpen && net.isHost && game.state == GameState.Title) {
                        lanMenuOpen = false
                        startMatch(false)
                    }
                    if (net.consumeStartSignal()) {
                        lanMenuOpen = false
                        startMatch(false)
                    }
                    val remotePause = net.consumePauseSignal()
                    if (remotePause != null) {
                        game.setPaused(remotePause)
                        prevState = game.state
                    } else if (prevState == GameState.Playing && game.state == GameState.Paused) {
                        net.sendPause(true)
                    } else if (prevState == GameState.Paused && game.state == GameState.Playing) {
                        net.sendPause(false)
                    }
                    if (net.consumeQuitSignal()) {
                        net.disconnect()
                        game.returnToTitle()
                    }
                    val inG = net.consumeIncomingGarbage()
                    if (inG > 0) game.queueGarbage(inG)
                    val outG = game.consumeOutgoingGarbage()
                    if (outG > 0) net.sendGarbage(outG)
                    if (prevState != GameState.GameOver && game.state == GameState.GameOver) {
                        net.sendGameOver()
                    }
                    syncTimer += dt
                    if (syncTimer >= 0.10) {
                        syncTimer = 0.0
                        net.sendBoard(game.serializeVisibleBoard(), game.score, game.lines, game.level)
                    }
                    oppState = net.opponent
                }

                if (prevState != game.state && game.state == GameState.GameOver) {
                    savePrefs()
                }
                prevState = game.state

                for (ev in game.consumeSfx()) {
                    sound.playSfx(ev)
                    when (ev) {
                        SfxEvent.HardDrop -> vibrateMs(25L, 100)
                        SfxEvent.LineClear -> vibrateMs(45L, 160)
                        SfxEvent.Tetris -> vibrateMs(95L, 255)
                        else -> {}
                    }
                }
                sound.bgmPlaying = (game.state == GameState.Playing || game.state == GameState.LineClear)
                sound.titleMusic = (game.state == GameState.Title)
                tick++
                delay(16L)
            }
        }

        Column(
            modifier = Modifier
                .fillMaxSize()
                .background(theme.shellBg)
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(horizontal = 10.dp, vertical = 8.dp),
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            // Top handheld bezel header
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 6.dp, vertical = 4.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Box(
                        modifier = Modifier
                            .size(9.dp)
                            .clip(CircleShape)
                            .background(theme.shellAccent)
                    )
                    Spacer(Modifier.width(6.dp))
                    Text(
                        "TETRIBOY NEO",
                        color = Color(0xFFB8BCC8),
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = FontFamily.Monospace
                    )
                }
                Text(
                    theme.name,
                    color = theme.shellAccent,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier.clickable {
                        themeIdx = (themeIdx + 1) % THEMES.size
                        savePrefs()
                    }
                )
            }

            // LCD Screen Container
            Box(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(14.dp))
                    .background(theme.shellBezel)
                    .border(2.dp, theme.shellBorder, RoundedCornerShape(14.dp))
                    .padding(8.dp)
            ) {
                val frameTick = tick
                val showGameUi = game.state != GameState.Title

                Box(
                    modifier = Modifier
                        .fillMaxSize()
                        .clip(RoundedCornerShape(10.dp))
                        .background(
                            Brush.radialGradient(
                                listOf(theme.lcdBg, theme.lcdBgInner)
                            )
                        )
                ) {
                    // Canvas renders falling menu bricks OR active Tetris playfield
                    var dragAccumX by remember { mutableFloatStateOf(0f) }
                    var dragAccumY by remember { mutableFloatStateOf(0f) }
                    Canvas(
                        modifier = Modifier
                            .fillMaxSize()
                            .pointerInput(Unit) {
                                detectTapGestures(
                                    onTap = {
                                        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen && !statsOpen && !achievementsOpen) {
                                            rotatePrimary()
                                        }
                                    }
                                )
                            }
                            .pointerInput(Unit) {
                                detectDragGestures(
                                    onDragStart = {
                                        dragAccumX = 0f
                                        dragAccumY = 0f
                                    },
                                    onDrag = { change, dragAmount ->
                                        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen && !statsOpen && !achievementsOpen) {
                                            change.consume()
                                            dragAccumX += dragAmount.x
                                            dragAccumY += dragAmount.y
                                            val stepX = (size.width / 12f).coerceAtLeast(36f)
                                            val stepY = (size.height / 20f).coerceAtLeast(28f)
                                            while (dragAccumX >= stepX) {
                                                game.moveRight()
                                                dragAccumX -= stepX
                                            }
                                            while (dragAccumX <= -stepX) {
                                                game.moveLeft()
                                                dragAccumX += stepX
                                            }
                                            while (dragAccumY >= stepY) {
                                                game.softDrop()
                                                dragAccumY -= stepY
                                            }
                                        }
                                    }
                                )
                            }
                    ) {
                        @Suppress("UNUSED_EXPRESSION")
                        frameTick
                        if (!showGameUi) {
                            val cell = floor((size.height * 0.85f) / 20f)
                            for (b in bgBricks) {
                                val px = b.xFrac * size.width
                                val py = b.yFrac * size.height
                                val bc = cell * b.scale
                                for ((dx, dy) in TetrisGame.pieceCells(b.type, b.rot)) {
                                    drawBlock(px + dx * bc, py + dy * bc, bc, b.type, theme, 0f, b.alpha)
                                }
                            }
                        } else {
                            drawPlayfield(game, theme, showGhost)
                        }
                    }

                    // Achievement unlock toast banner
                    if (game.toastId in 0..9 && game.toastTimer > 0.0) {
                        val meta = ACHIEVEMENT_LIST[game.toastId]
                        Row(
                            modifier = Modifier
                                .align(Alignment.TopEnd)
                                .padding(top = 8.dp, end = 8.dp)
                                .clip(RoundedCornerShape(8.dp))
                                .background(theme.lcdBg.copy(alpha = 0.94f))
                                .border(1.5.dp, theme.textHighlight, RoundedCornerShape(8.dp))
                                .padding(horizontal = 10.dp, vertical = 6.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(8.dp)
                        ) {
                            AchievementIcon(game.toastId, true, theme, Modifier.size(26.dp))
                            Column {
                                Text(
                                    "ACHIEVEMENT UNLOCKED!",
                                    color = theme.textSecondary,
                                    fontSize = 8.sp,
                                    fontWeight = FontWeight.Bold,
                                    fontFamily = FontFamily.Monospace
                                )
                                Text(
                                    meta.first,
                                    color = theme.textHighlight,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.Bold,
                                    fontFamily = FontFamily.Monospace
                                )
                            }
                        }
                    }

                    // Side HUD when playing
                    if (showGameUi) {
                        Row(
                            modifier = Modifier
                                .fillMaxSize()
                                .padding(6.dp),
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            // Left compact HUD
                            Column(
                                modifier = Modifier.width(66.dp),
                                verticalArrangement = Arrangement.spacedBy(6.dp)
                            ) {
                                HudStat("HOLD", if (game.holdType >= 0) PIECE_NAMES[game.holdType] else "-", theme)
                                HudStat("SCORE", "${game.score}", theme)
                                val bestLabel = when {
                                    game.soloMode == SoloMode.SPRINT_40 && game.bestSprintTime > 0.0 -> {
                                        val ds = (game.bestSprintTime * 10.0).toInt()
                                        "%d:%02d.%d".format(ds / 600, (ds / 10) % 60, ds % 10)
                                    }
                                    game.soloMode == SoloMode.ULTRA_2M -> "${game.bestUltraScore}"
                                    game.soloMode == SoloMode.SURVIVAL && game.bestSurvivalTime > 0.0 -> {
                                        val ds = (game.bestSurvivalTime * 10.0).toInt()
                                        "%d:%02d.%d".format(ds / 600, (ds / 10) % 60, ds % 10)
                                    }
                                    else -> "${game.highScore}"
                                }
                                HudStat("BEST", bestLabel, theme)
                                HudStat("LVL", "${game.level}", theme)
                                if (game.soloMode == SoloMode.SPRINT_40) {
                                    HudStat("LEFT", "${(40 - game.lines).coerceAtLeast(0)}", theme)
                                } else {
                                    HudStat("LINES", "${game.lines}", theme)
                                }
                                if (game.soloMode == SoloMode.SPRINT_40 ||
                                    game.soloMode == SoloMode.ULTRA_2M ||
                                    game.soloMode == SoloMode.SURVIVAL) {
                                    val ds = (game.modeTimer * 10.0).toInt()
                                    val mins = ds / 600
                                    val secs = (ds / 10) % 60
                                    val d = ds % 10
                                    HudStat("TIME", "%d:%02d.%d".format(mins, secs, d), theme)
                                }
                            }

                            // Right compact HUD (NEXT + Opponent Mini-board if LAN/CPU)
                            Column(
                                modifier = Modifier.width(74.dp),
                                verticalArrangement = Arrangement.spacedBy(6.dp),
                                horizontalAlignment = Alignment.CenterHorizontally
                            ) {
                                val nextStr = game.nextPieces().joinToString(" ") { PIECE_NAMES.getOrElse(it) { "" } }
                                HudStat("NEXT", nextStr, theme)

                                if (netStatus == NetStatus.Connected || vsCpu) {
                                    Column(
                                        modifier = Modifier
                                            .fillMaxWidth()
                                            .clip(RoundedCornerShape(6.dp))
                                            .background(theme.lcdBgInner.copy(alpha = 0.55f))
                                            .border(1.dp, theme.textPrimary.copy(alpha = 0.3f), RoundedCornerShape(6.dp))
                                            .padding(4.dp),
                                        horizontalAlignment = Alignment.CenterHorizontally
                                    ) {
                                        Text(
                                            if (vsCpu) "CPU" else "LAN",
                                            color = theme.textHighlight,
                                            fontSize = 9.sp,
                                            fontWeight = FontWeight.Bold,
                                            fontFamily = FontFamily.Monospace
                                        )
                                        Canvas(
                                            modifier = Modifier
                                                .fillMaxWidth()
                                                .aspectRatio(0.5f)
                                                .padding(vertical = 2.dp)
                                        ) {
                                            @Suppress("UNUSED_EXPRESSION")
                                            frameTick
                                            if (oppState.valid) {
                                                val mc = size.width / 10f
                                                for (r in 0 until 20) {
                                                    for (c in 0 until 10) {
                                                        val ci = oppState.cells[r * 10 + c]
                                                        if (ci >= 0) {
                                                            val col = if (ci == 7) Color(0xFF666A78) else theme.pieceFill[ci]
                                                            drawRect(col, Offset(c * mc, r * mc), Size(mc - 0.5f, mc - 0.5f))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        Text(
                                            "L:${oppState.lines}",
                                            color = theme.textPrimary,
                                            fontSize = 9.sp,
                                            fontFamily = FontFamily.Monospace
                                        )
                                    }
                                }
                            }
                        }
                    }

                    // Menu Overlays
                    if (optionsOpen) {
                        MenuCard(theme, "OPTIONS") {
                            MenuBtn("THEME: ${theme.name}", theme) {
                                themeIdx = (themeIdx + 1) % THEMES.size
                                savePrefs()
                            }
                            MenuBtn("GHOST: ${if (showGhost) "ON" else "OFF"}", theme) {
                                showGhost = !showGhost
                                savePrefs()
                            }
                            MenuBtn("SFX: ${if (sfxEnabled) "ON" else "OFF"}", theme) {
                                sfxEnabled = !sfxEnabled
                                sound.sfxEnabled = sfxEnabled
                                savePrefs()
                            }
                            MenuBtn("MUSIC: ${bgmMode.label}", theme) {
                                val next = (bgmMode.ordinal + 1) % BgmMode.entries.size
                                bgmMode = BgmMode.entries[next]
                                sound.setMusicMode(bgmMode)
                                savePrefs()
                            }
                            MenuBtn("START LVL: $startLevel", theme) {
                                startLevel = (startLevel % 15) + 1
                                game.startLevel = startLevel
                                savePrefs()
                            }
                            MenuBtn("HAPTICS: ${if (hapticsEnabled) "ON" else "OFF"}", theme) {
                                hapticsEnabled = !hapticsEnabled
                                savePrefs()
                            }
                            MenuBtn("SWAP ROTATE: ${if (swapRotate) "ON" else "OFF"}", theme) {
                                swapRotate = !swapRotate
                                savePrefs()
                            }
                            MenuBtn("BACK", theme, highlight = true) { optionsOpen = false }
                        }
                    } else if (soloMenuOpen) {
                        MenuCard(theme, "SOLO MODES") {
                            SoloMode.entries.forEach { m ->
                                MenuBtn(m.label, theme, highlight = (m == selectedSoloMode)) {
                                    selectedSoloMode = m
                                    soloMenuOpen = false
                                    startMatch(false)
                                }
                            }
                            MenuBtn("BACK", theme) { soloMenuOpen = false }
                        }
                    } else if (cpuMenuOpen) {
                        MenuCard(theme, "VS CPU") {
                            CpuDifficulty.entries.forEach { d ->
                                MenuBtn(d.label, theme) {
                                    cpuDiff = d
                                    cpuMenuOpen = false
                                    startMatch(true)
                                }
                            }
                            MenuBtn("BACK", theme, highlight = true) { cpuMenuOpen = false }
                        }
                    } else if (lanMenuOpen) {
                        MenuCard(theme, "LAN CROSSPLAY") {
                            MenuBtn("HOST (PORT 7890)", theme) { net.host(7890) }
                            OutlinedTextField(
                                value = lanIp,
                                onValueChange = { lanIp = it; savePrefs() },
                                label = { Text("HOST IP", fontFamily = FontFamily.Monospace, fontSize = 10.sp) },
                                singleLine = true,
                                modifier = Modifier.fillMaxWidth().padding(vertical = 2.dp),
                                colors = OutlinedTextFieldDefaults.colors(
                                    focusedTextColor = theme.textPrimary,
                                    unfocusedTextColor = theme.textPrimary,
                                    focusedBorderColor = theme.textHighlight,
                                    unfocusedBorderColor = theme.textSecondary
                                )
                            )
                            MenuBtn("JOIN HOST", theme, highlight = true) { net.join(lanIp, 7890) }
                            MenuBtn("DISCONNECT", theme) { net.disconnect() }
                            if (netMsg.isNotEmpty()) {
                                Text(
                                    netMsg,
                                    color = theme.textHighlight,
                                    fontSize = 10.sp,
                                    fontFamily = FontFamily.Monospace,
                                    textAlign = TextAlign.Center
                                )
                            }
                            MenuBtn("BACK", theme) { lanMenuOpen = false }
                        }
                    } else if (achievementsOpen) {
                        val cnt = game.unlockedAchievementCount()
                        MenuCard(theme, "ACHIEVEMENTS") {
                            Text(
                                "UNLOCKED: $cnt / 10  (${cnt * 10}%)",
                                color = theme.textHighlight,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                fontFamily = FontFamily.Monospace
                            )
                            Box(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .height(7.dp)
                                    .clip(RoundedCornerShape(4.dp))
                                    .background(theme.textPrimary.copy(alpha = 0.14f))
                            ) {
                                Box(
                                    modifier = Modifier
                                        .fillMaxWidth(cnt / 10f)
                                        .fillMaxHeight()
                                        .background(theme.textHighlight)
                                )
                            }
                            Column(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .heightIn(max = 250.dp)
                                    .verticalScroll(rememberScrollState()),
                                verticalArrangement = Arrangement.spacedBy(5.dp)
                            ) {
                                for (i in 0 until 10) {
                                    val unl = (game.achievementsMask and (1 shl i)) != 0
                                    val meta = ACHIEVEMENT_LIST[i]
                                    Row(
                                        modifier = Modifier
                                            .fillMaxWidth()
                                            .clip(RoundedCornerShape(6.dp))
                                            .background(theme.textPrimary.copy(alpha = if (unl) 0.14f else 0.04f))
                                            .border(
                                                1.dp,
                                                (if (unl) theme.textHighlight else theme.textPrimary).copy(alpha = if (unl) 0.55f else 0.18f),
                                                RoundedCornerShape(6.dp)
                                            )
                                            .padding(horizontal = 8.dp, vertical = 5.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                                    ) {
                                        AchievementIcon(i, unl, theme, Modifier.size(28.dp))
                                        Column(modifier = Modifier.weight(1f)) {
                                            Text(
                                                meta.first,
                                                color = if (unl) theme.textHighlight else theme.textSecondary,
                                                fontSize = 10.sp,
                                                fontWeight = FontWeight.Bold,
                                                fontFamily = FontFamily.Monospace
                                            )
                                            Text(
                                                meta.second,
                                                color = theme.textSecondary.copy(alpha = if (unl) 0.95f else 0.55f),
                                                fontSize = 9.sp,
                                                fontFamily = FontFamily.Monospace
                                            )
                                        }
                                        Text(
                                            if (unl) "✓" else "LOCK",
                                            color = (if (unl) theme.textHighlight else theme.textSecondary).copy(alpha = if (unl) 1f else 0.45f),
                                            fontSize = 9.sp,
                                            fontWeight = FontWeight.Bold,
                                            fontFamily = FontFamily.Monospace
                                        )
                                    }
                                }
                            }
                            val resetLabel = when (achResetStage) {
                                1 -> "ARE YOU SURE? (1/3)"
                                2 -> "REALLY RESET ALL? (2/3)"
                                3 -> "FINAL WARNING! TAP TO WIPE"
                                else -> "RESET ACHIEVEMENTS"
                            }
                            MenuBtn(resetLabel, theme, highlight = (achResetStage > 0)) {
                                if (achResetStage < 3) {
                                    achResetStage++
                                } else {
                                    game.resetAchievements()
                                    savePrefs()
                                    achResetStage = 0
                                }
                            }
                            MenuBtn("BACK TO STATS", theme, highlight = (achResetStage == 0)) {
                                achResetStage = 0
                                achievementsOpen = false
                                statsOpen = true
                            }
                        }
                    } else if (statsOpen) {
                        fun fmtTime(sec: Double): String {
                            if (sec <= 0.0) return "--"
                            val ds = (sec * 10.0).toInt()
                            return "%d:%02d.%d".format(ds / 600, (ds / 10) % 60, ds % 10)
                        }
                        MenuCard(theme, "RECORDS & STATS") {
                            StatRow("MARATHON HIGH", "${game.highScore}", theme, true)
                            StatRow("40-LINE SPRINT", fmtTime(game.bestSprintTime), theme, true)
                            StatRow("ULTRA (2 MIN)", "${game.bestUltraScore}", theme, true)
                            StatRow("SURVIVAL BEST", fmtTime(game.bestSurvivalTime), theme, true)
                            StatRow("GAMES PLAYED", "${game.gamesPlayed}", theme, false)
                            StatRow("TOTAL LINES", "${game.totalLines}", theme, false)
                            StatRow("TETRISES (4L)", "${game.totalTetrises}", theme, false)
                            StatRow("T-SPINS", "${game.totalTSpins}", theme, false)
                            StatRow("MAX COMBO", "x${game.maxCombo}", theme, false)
                            StatRow("MATCH WINS", "${game.totalWins}", theme, false)
                            MenuBtn("ACHIEVEMENTS (${game.unlockedAchievementCount()}/10)", theme, highlight = true) {
                                statsOpen = false
                                achResetStage = 0
                                achievementsOpen = true
                            }
                            MenuBtn("BACK", theme) { statsOpen = false }
                        }
                    } else if (aboutOpen) {
                        val uriHandler = LocalUriHandler.current
                        MenuCard(theme, "ABOUT") {
                            AppLogo(Modifier.size(72.dp))
                            Text(
                                "TETRIBOY NEO  •  v1.0.2",
                                color = theme.textHighlight,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                fontFamily = FontFamily.Monospace
                            )
                            if (updateTag.isNotEmpty()) {
                                Text(
                                    "UPDATE AVAILABLE: $updateTag",
                                    color = theme.textHighlight,
                                    fontSize = 10.sp,
                                    fontWeight = FontWeight.Bold,
                                    fontFamily = FontFamily.Monospace
                                )
                            }
                            Text(
                                "CROSS-PLATFORM PUZZLE GAME\nLAN CROSSPLAY • VS CPU • 6 THEMES",
                                color = theme.textSecondary,
                                fontSize = 10.sp,
                                fontFamily = FontFamily.Monospace,
                                textAlign = TextAlign.Center
                            )
                            Text(
                                "UPDATES & SOURCE:\ngithub.com/darkside281/Tetriboy",
                                color = theme.textPrimary,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Bold,
                                fontFamily = FontFamily.Monospace,
                                textAlign = TextAlign.Center
                            )
                            MenuBtn("OPEN GITHUB", theme, highlight = true) {
                                uriHandler.openUri("https://github.com/darkside281/Tetriboy")
                            }
                            MenuBtn("BACK", theme) { aboutOpen = false }
                        }
                    } else if (game.state == GameState.Title) {
                        MenuCard(theme, "TETRIBOY", "MODERN RETRO EDITION • v1.0.2") {
                            if (updateTag.isNotEmpty()) {
                                Text(
                                    "NEW UPDATE: $updateTag (SEE ABOUT)",
                                    color = theme.textHighlight,
                                    fontSize = 10.sp,
                                    fontWeight = FontWeight.Bold,
                                    fontFamily = FontFamily.Monospace,
                                    textAlign = TextAlign.Center
                                )
                            }
                            MenuBtn("START SOLO", theme, highlight = true) { soloMenuOpen = true }
                            MenuBtn("VS CPU", theme) { cpuMenuOpen = true }
                            MenuBtn("LAN CO-OP / VS", theme) { lanMenuOpen = true }
                            MenuBtn("STATS", theme) { statsOpen = true }
                            MenuBtn("OPTIONS", theme) { optionsOpen = true }
                            MenuBtn("ABOUT", theme) { aboutOpen = true }
                        }
                    } else if (game.state == GameState.Paused) {
                        MenuCard(theme, "PAUSED") {
                            MenuBtn("RESUME", theme, highlight = true) { game.togglePause() }
                            MenuBtn("OPTIONS", theme) { optionsOpen = true }
                            MenuBtn("RESTART", theme) { startMatch(vsCpu) }
                            MenuBtn("MAIN MENU", theme) {
                                vsCpu = false
                                if (net.status == NetStatus.Connected) net.sendQuit()
                                net.disconnect()
                                game.returnToTitle()
                            }
                        }
                    } else if (game.state == GameState.GameOver) {
                        val title = when {
                            netStatus == NetStatus.Connected -> if (oppState.gameOver) "YOU WIN!" else "OPPONENT WINS!"
                            vsCpu -> if (oppState.gameOver) "YOU WIN!" else "CPU WINS!"
                            game.soloMode == SoloMode.SPRINT_40 && game.soloCleared -> "SPRINT CLEAR!"
                            game.soloMode == SoloMode.ULTRA_2M && game.soloCleared -> "TIME'S UP!"
                            else -> "GAME OVER"
                        }
                        val sub = if (game.soloMode == SoloMode.SPRINT_40 && game.soloCleared) {
                            val ds = (game.modeTimer * 10.0).toInt()
                            "TIME: %d:%02d.%d • %.2f PPS".format(ds / 600, (ds / 10) % 60, ds % 10, game.pps)
                        } else {
                            "SCORE: ${game.score} • %.2f PPS".format(game.pps)
                        }
                        MenuCard(theme, title, sub) {
                            MenuBtn("PLAY AGAIN", theme, highlight = true) { startMatch(vsCpu) }
                            MenuBtn("MAIN MENU", theme) {
                                vsCpu = false
                                if (net.status == NetStatus.Connected) net.sendQuit()
                                net.disconnect()
                                game.returnToTitle()
                            }
                        }
                    }
                }
            }

            Spacer(Modifier.height(8.dp))

            // Touch Controls Pad
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 6.dp, vertical = 4.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                // D-Pad
                Column(horizontalAlignment = Alignment.CenterHorizontally) {
                    PadButton("DROP", theme, 54.dp) { game.hardDrop() }
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        PadButton("◀", theme, 52.dp) { game.moveLeft() }
                        PadButton("▼", theme, 52.dp) { game.softDrop() }
                        PadButton("▶", theme, 52.dp) { game.moveRight() }
                    }
                }

                // Utility center pills
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    SmallPill("HOLD", theme) { game.holdPiece() }
                    SmallPill("PAUSE", theme) { game.togglePause() }
                }

                // Action buttons (Rotate CCW / CW)
                Row(
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    ActionCircle("↺", theme) { rotateSecondary() }
                    ActionCircle("↻", theme, accent = true) { rotatePrimary() }
                }
            }
        }
    }
}

private val PIECE_NAMES = listOf("I", "O", "T", "S", "Z", "J", "L")

private val ACHIEVEMENT_LIST = listOf(
    "FIRST CLEAR" to "Clear your first line",
    "FOUR-LINE PRO" to "Score a 4-line Tetris",
    "T-SPIN WIZARD" to "Clear lines with a T-Spin",
    "COMBO CHAIN" to "Reach a 4x combo or higher",
    "B2B STREAK" to "Back-to-Back Tetris or T-Spin",
    "10K CLUB" to "Score 10,000+ in one game",
    "LINE CENTURION" to "Clear 100 lifetime lines",
    "SPRINT FINISHER" to "Finish 40-Line Sprint",
    "SURVIVOR" to "Last 60s in Survival mode",
    "ARENA VICTOR" to "Win a CPU or LAN match"
)

@Composable
private fun AchievementIcon(id: Int, unlocked: Boolean, theme: GameTheme, modifier: Modifier = Modifier) {
    Canvas(modifier = modifier) {
        val cx = size.width * 0.5f
        val cy = size.height * 0.5f
        val r = size.minDimension * 0.46f
        val a = if (unlocked) 1f else 0.32f
        val fg = if (unlocked) theme.textHighlight else theme.textSecondary

        drawCircle(
            color = (if (unlocked) theme.textHighlight else theme.textPrimary).copy(alpha = if (unlocked) 0.18f else 0.06f),
            radius = r,
            center = Offset(cx, cy)
        )
        drawCircle(
            color = fg.copy(alpha = 0.75f * a),
            radius = r,
            center = Offset(cx, cy),
            style = Stroke(width = 2.5f)
        )

        val u = size.minDimension * 0.22f
        val col = fg.copy(alpha = a)
        val strokeW = (size.minDimension * 0.08f).coerceAtLeast(2.2f)
        when (id) {
            0 -> drawRoundRect(col, Offset(cx - u, cy - u), Size(u * 2, u * 2), CornerRadius(3f, 3f))
            1 -> for (k in 0 until 4) {
                val by = cy - u * 1.15f + k * u * 0.65f
                drawRoundRect(col, Offset(cx - u * 1.2f, by), Size(u * 2.4f, u * 0.42f), CornerRadius(2f, 2f))
            }
            2 -> {
                drawRoundRect(col, Offset(cx - u * 0.4f, cy - u), Size(u * 0.8f, u * 0.8f), CornerRadius(2f, 2f))
                drawRoundRect(col, Offset(cx - u * 1.2f, cy - u * 0.2f), Size(u * 0.8f, u * 0.8f), CornerRadius(2f, 2f))
                drawRoundRect(col, Offset(cx - u * 0.4f, cy - u * 0.2f), Size(u * 0.8f, u * 0.8f), CornerRadius(2f, 2f))
                drawRoundRect(col, Offset(cx + u * 0.4f, cy - u * 0.2f), Size(u * 0.8f, u * 0.8f), CornerRadius(2f, 2f))
            }
            3 -> {
                val p = Path().apply {
                    moveTo(cx + u * 0.2f, cy - u * 1.3f)
                    lineTo(cx - u * 0.8f, cy + u * 0.1f)
                    lineTo(cx + u * 0.1f, cy + u * 0.1f)
                    lineTo(cx - u * 0.3f, cy + u * 1.3f)
                    lineTo(cx + u * 0.8f, cy - u * 0.1f)
                    lineTo(cx - u * 0.1f, cy - u * 0.1f)
                    close()
                }
                drawPath(p, col)
            }
            4 -> {
                val p = Path().apply {
                    moveTo(cx - u * 0.9f, cy + u * 0.1f); lineTo(cx, cy - u * 0.8f); lineTo(cx + u * 0.9f, cy + u * 0.1f)
                    moveTo(cx - u * 0.9f, cy + u * 0.8f); lineTo(cx, cy - u * 0.1f); lineTo(cx + u * 0.9f, cy + u * 0.8f)
                }
                drawPath(p, col, style = Stroke(width = strokeW, cap = StrokeCap.Round))
            }
            5 -> {
                val cup = Path().apply {
                    moveTo(cx - u * 0.9f, cy - u * 0.9f)
                    lineTo(cx + u * 0.9f, cy - u * 0.9f)
                    lineTo(cx + u * 0.5f, cy + u * 0.2f)
                    lineTo(cx - u * 0.5f, cy + u * 0.2f)
                    close()
                }
                drawPath(cup, col)
                drawLine(col, Offset(cx, cy + u * 0.2f), Offset(cx, cy + u * 0.9f), strokeW)
                drawLine(col, Offset(cx - u * 0.6f, cy + u * 0.9f), Offset(cx + u * 0.6f, cy + u * 0.9f), strokeW)
            }
            6 -> {
                val star = Path()
                for (k in 0 until 5) {
                    val a1 = -PI * 0.5 + k * 2.0 * PI / 5.0
                    val a2 = a1 + PI / 5.0
                    val x1 = cx + (kotlin.math.cos(a1) * u * 1.25f).toFloat()
                    val y1 = cy + (sin(a1) * u * 1.25f).toFloat()
                    val x2 = cx + (kotlin.math.cos(a2) * u * 0.52f).toFloat()
                    val y2 = cy + (sin(a2) * u * 0.52f).toFloat()
                    if (k == 0) star.moveTo(x1, y1) else star.lineTo(x1, y1)
                    star.lineTo(x2, y2)
                }
                star.close()
                drawPath(star, col)
            }
            7 -> {
                drawCircle(col, u * 0.95f, Offset(cx, cy + u * 0.15f), style = Stroke(width = strokeW))
                drawLine(col, Offset(cx, cy + u * 0.15f), Offset(cx + u * 0.55f, cy - u * 0.35f), strokeW)
                drawLine(col, Offset(cx - u * 0.35f, cy - u * 1.05f), Offset(cx + u * 0.35f, cy - u * 1.05f), strokeW)
            }
            8 -> {
                val sh = Path().apply {
                    moveTo(cx - u * 0.95f, cy - u * 0.85f)
                    lineTo(cx + u * 0.95f, cy - u * 0.85f)
                    lineTo(cx + u * 0.85f, cy + u * 0.25f)
                    lineTo(cx, cy + u * 1.15f)
                    lineTo(cx - u * 0.85f, cy + u * 0.25f)
                    close()
                }
                drawPath(sh, col)
            }
            else -> {
                val cr = Path().apply {
                    moveTo(cx - u * 1.1f, cy + u * 0.7f)
                    lineTo(cx - u * 1.1f, cy - u * 0.6f)
                    lineTo(cx - u * 0.45f, cy + u * 0.1f)
                    lineTo(cx, cy - u * 0.9f)
                    lineTo(cx + u * 0.45f, cy + u * 0.1f)
                    lineTo(cx + u * 1.1f, cy - u * 0.6f)
                    lineTo(cx + u * 1.1f, cy + u * 0.7f)
                    close()
                }
                drawPath(cr, col)
            }
        }
    }
}

@Composable
private fun StatRow(label: String, value: String, theme: GameTheme, highlight: Boolean) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 4.dp, vertical = 1.dp),
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Text(
            label,
            color = theme.textSecondary,
            fontSize = 10.sp,
            fontFamily = FontFamily.Monospace
        )
        Text(
            value,
            color = if (highlight) theme.textHighlight else theme.textPrimary,
            fontSize = 11.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace
        )
    }
}

@Composable
private fun AppLogo(modifier: Modifier = Modifier) {
    Canvas(modifier = modifier) {
        val s = size.minDimension / 108f
        val clip = Path().apply {
            addRoundRect(
                androidx.compose.ui.geometry.RoundRect(
                    0f, 0f, 108f * s, 108f * s,
                    CornerRadius(24f * s, 24f * s)
                )
            )
        }
        clipPath(clip) {
            drawRect(
                brush = Brush.linearGradient(
                    colors = listOf(Color(0xFF1E1B4B), Color(0xFF0F172A), Color(0xFF042F2E)),
                    start = Offset.Zero,
                    end = Offset(108f * s, 108f * s)
                ),
                size = Size(108f * s, 108f * s)
            )
            drawCircle(
                brush = Brush.radialGradient(
                    colors = listOf(
                        Color(0xFF38BDF8).copy(alpha = 0.28f),
                        Color(0xFF2DD4BF).copy(alpha = 0.12f),
                        Color.Transparent
                    ),
                    center = Offset(54f * s, 48f * s),
                    radius = 44f * s
                ),
                radius = 44f * s,
                center = Offset(54f * s, 48f * s)
            )
            val ribBrush = Brush.linearGradient(
                colors = listOf(Color(0xFF2DD4BF), Color(0xFF38BDF8), Color(0xFFA855F7)),
                start = Offset(14f * s, 66f * s),
                end = Offset(94f * s, 35f * s)
            )
            val echoPath = Path().apply {
                moveTo(18f * s, 72f * s)
                quadraticTo(42f * s, 38f * s, 62f * s, 56f * s)
                quadraticTo(77f * s, 68f * s, 92f * s, 46f * s)
            }
            drawPath(echoPath, brush = ribBrush, alpha = 0.48f, style = Stroke(width = 3.2f * s, cap = StrokeCap.Round))
            val mainPath = Path().apply {
                moveTo(14f * s, 66f * s)
                quadraticTo(38f * s, 24f * s, 58f * s, 46f * s)
                quadraticTo(74f * s, 64f * s, 94f * s, 35f * s)
            }
            drawPath(mainPath, brush = ribBrush, alpha = 0.95f, style = Stroke(width = 6.8f * s, cap = StrokeCap.Round))

            fun cell(x: Float, y: Float, sz: Float, fill: Color, stroke: Color, a: Float = 1f) {
                drawRoundRect(
                    color = fill.copy(alpha = a),
                    topLeft = Offset(x * s, y * s),
                    size = Size(sz * s, sz * s),
                    cornerRadius = CornerRadius(2f * s, 2f * s)
                )
                drawRoundRect(
                    color = stroke.copy(alpha = a),
                    topLeft = Offset(x * s, y * s),
                    size = Size(sz * s, sz * s),
                    cornerRadius = CornerRadius(2f * s, 2f * s),
                    style = Stroke(width = 0.9f * s)
                )
            }

            // T (Teal)
            cell(26f, 18f, 9f, Color(0xFF2DD4BF), Color(0xFF5EEAD4))
            cell(17f, 27f, 9f, Color(0xFF2DD4BF), Color(0xFF5EEAD4))
            cell(26f, 27f, 9f, Color(0xFF2DD4BF), Color(0xFF5EEAD4))
            cell(35f, 27f, 9f, Color(0xFF2DD4BF), Color(0xFF5EEAD4))
            // L (Violet)
            cell(74f, 14f, 8.5f, Color(0xFFA855F7), Color(0xFFE9D5FF))
            cell(74f, 22.5f, 8.5f, Color(0xFFA855F7), Color(0xFFE9D5FF))
            cell(74f, 31f, 8.5f, Color(0xFFA855F7), Color(0xFFE9D5FF))
            cell(82.5f, 31f, 8.5f, Color(0xFFA855F7), Color(0xFFE9D5FF))
            // O (Sky Blue)
            cell(49f, 42f, 8f, Color(0xFF38BDF8), Color(0xFFBAE6FD), 0.92f)
            cell(57f, 42f, 8f, Color(0xFF38BDF8), Color(0xFFBAE6FD), 0.92f)
            cell(49f, 50f, 8f, Color(0xFF38BDF8), Color(0xFFBAE6FD), 0.92f)
            cell(57f, 50f, 8f, Color(0xFF38BDF8), Color(0xFFBAE6FD), 0.92f)

            // Mountains
            val mtn = Path().apply {
                moveTo(0f, 84f * s)
                lineTo(34f * s, 55f * s)
                lineTo(56f * s, 72f * s)
                lineTo(78f * s, 50f * s)
                lineTo(108f * s, 78f * s)
                lineTo(108f * s, 108f * s)
                lineTo(0f, 108f * s)
                close()
            }
            drawPath(mtn, color = Color(0xFF090D1C))

            val baseCols = listOf(
                14f to Color(0xFF2DD4BF), 22f to Color(0xFF2DD4BF),
                30f to Color(0xFF38BDF8), 38f to Color(0xFF38BDF8),
                58f to Color(0xFFA855F7), 66f to Color(0xFFA855F7),
                74f to Color(0xFF5EEAD4), 82f to Color(0xFF5EEAD4)
            )
            baseCols.forEach { (bx, col) ->
                drawRoundRect(
                    color = col.copy(alpha = 0.90f),
                    topLeft = Offset(bx * s, 92f * s),
                    size = Size(8f * s, 8f * s),
                    cornerRadius = CornerRadius(1.5f * s, 1.5f * s)
                )
            }
        }
        drawRoundRect(
            color = Color.White.copy(alpha = 0.16f),
            topLeft = Offset(0.75f * s, 0.75f * s),
            size = Size(106.5f * s, 106.5f * s),
            cornerRadius = CornerRadius(23.25f * s, 23.25f * s),
            style = Stroke(width = 1.5f * s)
        )
    }
}

@Composable
private fun HudStat(label: String, value: String, theme: GameTheme) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(6.dp))
            .background(theme.lcdBgInner.copy(alpha = 0.55f))
            .border(1.dp, theme.textPrimary.copy(alpha = 0.25f), RoundedCornerShape(6.dp))
            .padding(horizontal = 5.dp, vertical = 3.dp)
    ) {
        Text(label, color = theme.textSecondary, fontSize = 8.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
        Text(value, color = theme.textPrimary, fontSize = 11.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun MenuCard(theme: GameTheme, title: String, subtitle: String? = null, content: @Composable ColumnScope.() -> Unit) {
    Box(modifier = Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
        Column(
            modifier = Modifier
                .widthIn(min = 210.dp, max = 270.dp)
                .clip(RoundedCornerShape(10.dp))
                .background(theme.lcdBg.copy(alpha = 0.96f))
                .border(2.dp, theme.textPrimary.copy(alpha = 0.8f), RoundedCornerShape(10.dp))
                .padding(14.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Text(title, color = theme.textPrimary, fontSize = 20.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
            if (subtitle != null) {
                Text(subtitle, color = theme.textSecondary, fontSize = 10.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
            }
            Spacer(Modifier.height(2.dp))
            content()
        }
    }
}

@Composable
private fun MenuBtn(label: String, theme: GameTheme, highlight: Boolean = false, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(6.dp))
            .background(theme.textPrimary.copy(alpha = if (highlight) 0.20f else 0.08f))
            .border(1.5.dp, if (highlight) theme.textHighlight else theme.textPrimary.copy(alpha = 0.4f), RoundedCornerShape(6.dp))
            .clickable(onClick = onClick)
            .padding(vertical = 8.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(
            label,
            color = if (highlight) theme.textHighlight else theme.textPrimary,
            fontSize = 12.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace
        )
    }
}

@Composable
private fun PadButton(label: String, theme: GameTheme, sizeDp: androidx.compose.ui.unit.Dp, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .size(sizeDp)
            .clip(RoundedCornerShape(10.dp))
            .background(theme.shellBezel)
            .border(1.5.dp, theme.shellBorder, RoundedCornerShape(10.dp))
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(label, color = Color(0xFFE0E4EE), fontSize = 13.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun SmallPill(label: String, theme: GameTheme, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(12.dp))
            .background(theme.shellBezel)
            .border(1.dp, theme.shellBorder, RoundedCornerShape(12.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 12.dp, vertical = 6.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(label, color = Color(0xFFB8BCC8), fontSize = 10.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun ActionCircle(label: String, theme: GameTheme, accent: Boolean = false, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .size(58.dp)
            .clip(CircleShape)
            .background(if (accent) theme.shellAccent else theme.shellBezel)
            .border(2.dp, theme.shellBorder, CircleShape)
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(label, color = Color.White, fontSize = 22.sp, fontWeight = FontWeight.Bold)
    }
}

private fun DrawScope.drawPlayfield(game: TetrisGame, theme: GameTheme, showGhost: Boolean) {
    val cell = floor((size.height * 0.94f) / 20f)
    val bw = cell * TetrisGame.COLS
    val bh = cell * 20f
    val bx = (size.width - bw) * 0.5f
    val by = (size.height - bh) * 0.5f

    drawRoundRect(
        color = theme.lcdBgInner.copy(alpha = 0.55f),
        topLeft = Offset(bx, by),
        size = Size(bw, bh),
        cornerRadius = CornerRadius(6f, 6f)
    )
    drawRoundRect(
        color = theme.textPrimary.copy(alpha = 0.45f),
        topLeft = Offset(bx, by),
        size = Size(bw, bh),
        cornerRadius = CornerRadius(6f, 6f),
        style = Stroke(width = 2.5f)
    )

    for (c in 1 until TetrisGame.COLS) {
        drawLine(theme.lcdGrid, Offset(bx + c * cell, by), Offset(bx + c * cell, by + bh), 1f)
    }
    for (r in 1 until 20) {
        drawLine(theme.lcdGrid, Offset(bx, by + r * cell), Offset(bx + bw, by + r * cell), 1f)
    }

    val cprog = game.clearProgress
    for (r in TetrisGame.VISIBLE_START until TetrisGame.ROWS) {
        val isClearing = r in game.clearingRows
        val rowAlpha = if (isClearing) (1.0 - cprog * 0.85).toFloat() else 1f
        val rowFlash = if (isClearing) sin(cprog * PI).toFloat() else 0f
        for (c in 0 until TetrisGame.COLS) {
            val cellObj = game.board[r][c]
            if (cellObj.type >= 0) {
                if (game.soloMode == SoloMode.INVISIBLE && !isClearing && cellObj.flash <= 0.01f) {
                    continue
                }
                drawBlock(
                    bx + c * cell,
                    by + (r - TetrisGame.VISIBLE_START) * cell,
                    cell,
                    cellObj.type,
                    theme,
                    maxOf(cellObj.flash, rowFlash),
                    rowAlpha
                )
            }
        }
    }

    if (game.state == GameState.Playing || game.state == GameState.Paused) {
        val act = game.active
        if (act.type >= 0) {
            if (showGhost) {
                val gy = game.ghostY()
                for ((dx, dy) in TetrisGame.pieceCells(act.type, act.rot)) {
                    val r = gy + dy
                    if (r >= TetrisGame.VISIBLE_START) {
                        val pad = cell * 0.08f
                        val x = bx + (act.x + dx) * cell + pad
                        val y = by + (r - TetrisGame.VISIBLE_START) * cell + pad
                        val s = cell - pad * 2f
                        drawRoundRect(theme.ghostFill, Offset(x, y), Size(s, s), CornerRadius(s * 0.16f, s * 0.16f))
                        drawRoundRect(theme.ghostStroke, Offset(x, y), Size(s, s), CornerRadius(s * 0.16f, s * 0.16f), style = Stroke(2f))
                    }
                }
            }
            for ((dx, dy) in TetrisGame.pieceCells(act.type, act.rot)) {
                val r = act.y + dy
                if (r >= TetrisGame.VISIBLE_START) {
                    drawBlock(bx + (act.x + dx) * cell, by + (r - TetrisGame.VISIBLE_START) * cell, cell, act.type, theme, 0f, 1f)
                }
            }
        }
    }

    if (game.pendingGarbage > 0) {
        val g = minOf(20, game.pendingGarbage)
        val gw = (cell * 0.25f).coerceAtLeast(4f)
        val gh = g * cell
        drawRoundRect(
            color = Color(1f, 0.15f, 0.38f, 0.9f),
            topLeft = Offset(bx - gw - 4f, by + bh - gh),
            size = Size(gw, gh),
            cornerRadius = CornerRadius(3f, 3f)
        )
    }

    // Particles
    for (p in game.particles) {
        val alpha = (p.life / p.maxLife).toFloat().coerceIn(0f, 1f)
        val px = bx + p.x.toFloat() * cell
        val py = by + (p.y.toFloat() - TetrisGame.VISIBLE_START) * cell
        val sz = p.size.toFloat() * cell
        val col = if (p.colorIdx in 0..6) theme.pieceFill[p.colorIdx] else theme.textHighlight
        drawRoundRect(
            color = col.copy(alpha = alpha),
            topLeft = Offset(px - sz * 0.5f, py - sz * 0.5f),
            size = Size(sz, sz),
            cornerRadius = CornerRadius(sz * 0.25f, sz * 0.25f)
        )
    }

    // Floating combo / T-Spin / Tetris popups
    if (game.popups.isNotEmpty()) {
        val paint = android.graphics.Paint().apply {
            isAntiAlias = true
            textAlign = android.graphics.Paint.Align.CENTER
            typeface = android.graphics.Typeface.create(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD)
            textSize = (cell * 0.52f).coerceAtLeast(18f)
        }
        val canvas = drawContext.canvas.nativeCanvas
        for (pop in game.popups) {
            val alpha = (pop.life / pop.maxLife).toFloat().coerceIn(0f, 1f)
            val px = bx + pop.x.toFloat() * cell
            val py = by + (pop.y.toFloat() - TetrisGame.VISIBLE_START) * cell
            val baseCol = if (pop.highlight) theme.textHighlight else theme.textPrimary
            paint.color = baseCol.copy(alpha = alpha).toArgb()
            canvas.drawText(pop.text, px, py, paint)
        }
    }
}

private fun DrawScope.drawBlock(
    x: Float, y: Float, cell: Float, colorIdx: Int, theme: GameTheme, flash: Float, alpha: Float
) {
    if (colorIdx !in 0..7) return
    val pad = (cell * 0.055f).coerceAtLeast(1f)
    val bx = x + pad
    val by = y + pad
    val bs = cell - pad * 2f
    val cr = CornerRadius(bs * 0.16f, bs * 0.16f)

    val baseFill = if (colorIdx == 7) Color(0xFF575C6B) else theme.pieceFill[colorIdx]
    val fill = if (flash > 0f) {
        Color(
            baseFill.red + (1f - baseFill.red) * flash * 0.75f,
            baseFill.green + (1f - baseFill.green) * flash * 0.75f,
            baseFill.blue + (1f - baseFill.blue) * flash * 0.75f,
            alpha
        )
    } else baseFill.copy(alpha = alpha)

    drawRoundRect(fill, Offset(bx, by), Size(bs, bs), cr)

    val inset = bs * 0.28f
    val inner = bs - inset * 2f
    if (inner > 2f) {
        val lo = if (colorIdx == 7) Color(0xFF292B38) else theme.pieceLo[colorIdx]
        drawRoundRect(
            lo.copy(alpha = alpha * 0.45f),
            Offset(bx + inset, by + inset),
            Size(inner, inner),
            CornerRadius(bs * 0.08f, bs * 0.08f),
            style = Stroke(width = (bs * 0.06f).coerceAtLeast(1f))
        )
    }
}
