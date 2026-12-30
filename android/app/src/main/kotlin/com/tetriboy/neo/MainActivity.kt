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
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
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
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.delay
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
        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen) {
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
                                        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen) {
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
                                        if (game.state == GameState.Playing && !optionsOpen && !lanMenuOpen && !cpuMenuOpen && !aboutOpen) {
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
                    } else if (aboutOpen) {
                        val uriHandler = LocalUriHandler.current
                        MenuCard(theme, "ABOUT") {
                            AppLogo(Modifier.size(72.dp))
                            Text(
                                "TETRIBOY NEO  •  v1.0.1",
                                color = theme.textHighlight,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                fontFamily = FontFamily.Monospace
                            )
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
                        MenuCard(theme, "TETRIBOY", "MODERN RETRO EDITION • v1.0.1") {
                            MenuBtn("START SOLO", theme, highlight = true) { soloMenuOpen = true }
                            MenuBtn("VS CPU", theme) { cpuMenuOpen = true }
                            MenuBtn("LAN CO-OP / VS", theme) { lanMenuOpen = true }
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
