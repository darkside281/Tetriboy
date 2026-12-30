package com.tetriboy.neo

import kotlin.math.min
import kotlin.math.pow
import kotlin.random.Random

enum class GameState { Title, Playing, Paused, LineClear, GameOver }

enum class SoloMode(val label: String) {
    MARATHON("MARATHON"),
    SPRINT_40("40-LINE SPRINT"),
    ULTRA_2M("ULTRA (2 MIN)"),
    SURVIVAL("GARBAGE SURVIVAL"),
    INVISIBLE("INVISIBLE"),
    ZEN("ZEN / CHILL")
}

enum class SfxEvent { Move, Rotate, SoftDrop, HardDrop, Hold, LineClear, Tetris, LevelUp, GameOver }

data class Cell(var type: Int = -1, var flash: Float = 0f)

data class ActivePiece(var type: Int = -1, var rot: Int = 0, var x: Int = 3, var y: Int = 0)

class TetrisGame {
    companion object {
        const val COLS = 10
        const val ROWS = 22
        const val VISIBLE_START = 2
        const val LOCK_DELAY = 0.50
        const val MAX_LOCK_RESETS = 15
        const val CLEAR_DURATION = 0.22

        private val SHAPES = arrayOf(
            // I
            arrayOf(
                arrayOf(0 to 1, 1 to 1, 2 to 1, 3 to 1),
                arrayOf(2 to 0, 2 to 1, 2 to 2, 2 to 3),
                arrayOf(0 to 2, 1 to 2, 2 to 2, 3 to 2),
                arrayOf(1 to 0, 1 to 1, 1 to 2, 1 to 3)
            ),
            // O
            arrayOf(
                arrayOf(1 to 0, 2 to 0, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 2 to 0, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 2 to 0, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 2 to 0, 1 to 1, 2 to 1)
            ),
            // T
            arrayOf(
                arrayOf(1 to 0, 0 to 1, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 1 to 1, 2 to 1, 1 to 2),
                arrayOf(0 to 1, 1 to 1, 2 to 1, 1 to 2),
                arrayOf(1 to 0, 0 to 1, 1 to 1, 1 to 2)
            ),
            // S
            arrayOf(
                arrayOf(1 to 0, 2 to 0, 0 to 1, 1 to 1),
                arrayOf(1 to 0, 1 to 1, 2 to 1, 2 to 2),
                arrayOf(1 to 1, 2 to 1, 0 to 2, 1 to 2),
                arrayOf(0 to 0, 0 to 1, 1 to 1, 1 to 2)
            ),
            // Z
            arrayOf(
                arrayOf(0 to 0, 1 to 0, 1 to 1, 2 to 1),
                arrayOf(2 to 0, 1 to 1, 2 to 1, 1 to 2),
                arrayOf(0 to 1, 1 to 1, 1 to 2, 2 to 2),
                arrayOf(1 to 0, 0 to 1, 1 to 1, 0 to 2)
            ),
            // J
            arrayOf(
                arrayOf(0 to 0, 0 to 1, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 2 to 0, 1 to 1, 1 to 2),
                arrayOf(0 to 1, 1 to 1, 2 to 1, 2 to 2),
                arrayOf(1 to 0, 1 to 1, 0 to 2, 1 to 2)
            ),
            // L
            arrayOf(
                arrayOf(2 to 0, 0 to 1, 1 to 1, 2 to 1),
                arrayOf(1 to 0, 1 to 1, 1 to 2, 2 to 2),
                arrayOf(0 to 1, 1 to 1, 2 to 1, 0 to 2),
                arrayOf(0 to 0, 1 to 0, 1 to 1, 1 to 2)
            )
        )

        private val JLSTZ_KICKS = arrayOf(
            arrayOf(0 to 0, -1 to 0, -1 to -1, 0 to 2, -1 to 2),
            arrayOf(0 to 0, 1 to 0, 1 to 1, 0 to -2, 1 to -2),
            arrayOf(0 to 0, 1 to 0, 1 to 1, 0 to -2, 1 to -2),
            arrayOf(0 to 0, -1 to 0, -1 to -1, 0 to 2, -1 to 2),
            arrayOf(0 to 0, 1 to 0, 1 to -1, 0 to 2, 1 to 2),
            arrayOf(0 to 0, -1 to 0, -1 to 1, 0 to -2, -1 to -2),
            arrayOf(0 to 0, -1 to 0, -1 to 1, 0 to -2, -1 to -2),
            arrayOf(0 to 0, 1 to 0, 1 to -1, 0 to 2, 1 to 2)
        )

        private val I_KICKS = arrayOf(
            arrayOf(0 to 0, -2 to 0, 1 to 0, -2 to 1, 1 to -2),
            arrayOf(0 to 0, 2 to 0, -1 to 0, 2 to -1, -1 to 2),
            arrayOf(0 to 0, -1 to 0, 2 to 0, -1 to -2, 2 to 1),
            arrayOf(0 to 0, 1 to 0, -2 to 0, 1 to 2, -2 to -1),
            arrayOf(0 to 0, 2 to 0, -1 to 0, 2 to -1, -1 to 2),
            arrayOf(0 to 0, -2 to 0, 1 to 0, -2 to 1, 1 to -2),
            arrayOf(0 to 0, 1 to 0, -2 to 0, 1 to 2, -2 to -1),
            arrayOf(0 to 0, -1 to 0, 2 to 0, -1 to -2, 2 to 1)
        )

        fun pieceCells(type: Int, rot: Int): Array<Pair<Int, Int>> {
            if (type !in 0..6) return emptyArray()
            return SHAPES[type][((rot % 4) + 4) % 4]
        }
    }

    var state = GameState.Title
        private set
    var soloMode = SoloMode.MARATHON
        private set
    var modeTimer = 0.0
        private set
    private var survivalTimer = 0.0
    var soloCleared = false
        private set
    val board = Array(ROWS) { Array(COLS) { Cell() } }
    val active = ActivePiece()
    var holdType = -1
        private set
    var canHold = true
        private set

    private val bag = mutableListOf<Int>()
    private val queue = mutableListOf<Int>()

    var score = 0
        private set
    var highScore = 0
    var bestSprintTime = 0.0
    var bestUltraScore = 0
    var bestSurvivalTime = 0.0
    var newRecord = false
        private set
    var lines = 0
        private set
    var level = 1
        private set
    var startLevel = 1
        set(value) { field = value.coerceIn(1, 15) }
    var combo = -1
        private set
    var b2b = false
        private set
    private var lastWasRotate = false
    private var lastLockTSpin = false
    var piecesLocked = 0
        private set
    var matchElapsed = 0.0
        private set
    val pps: Double get() = if (matchElapsed > 0.5) piecesLocked / matchElapsed else 0.0
    val lpm: Double get() = if (matchElapsed > 0.5) (lines * 60.0) / matchElapsed else 0.0

    var pendingGarbage = 0
        private set
    private var outgoingGarbage = 0

    private var fallTimer = 0.0
    private var lockTimer = 0.0
    private var lockResets = 0

    val clearingRows = mutableListOf<Int>()
    private var clearTimer = 0.0
    val clearProgress: Double get() = if (state == GameState.LineClear) min(1.0, clearTimer / CLEAR_DURATION) else 0.0

    private val sfxQueue = mutableListOf<SfxEvent>()

    init {
        refillQueue()
    }

    fun startNewGame(mode: SoloMode = SoloMode.MARATHON) {
        soloMode = mode
        soloCleared = false
        newRecord = false
        modeTimer = if (mode == SoloMode.ULTRA_2M) 120.0 else 0.0
        survivalTimer = 0.0
        lastWasRotate = false
        lastLockTSpin = false
        piecesLocked = 0
        matchElapsed = 0.0
        for (r in 0 until ROWS) for (c in 0 until COLS) board[r][c] = Cell()
        bag.clear()
        queue.clear()
        refillQueue()
        holdType = -1
        canHold = true
        score = 0
        lines = 0
        level = startLevel
        combo = -1
        b2b = false
        pendingGarbage = 0
        outgoingGarbage = 0
        fallTimer = 0.0
        lockTimer = 0.0
        lockResets = 0
        clearingRows.clear()
        clearTimer = 0.0
        sfxQueue.clear()
        state = GameState.Playing
        if (soloMode == SoloMode.SURVIVAL) {
            pendingGarbage = 3
            applyPendingGarbage()
        }
        spawnPiece(popNextPiece())
    }

    fun togglePause() {
        state = when (state) {
            GameState.Playing -> GameState.Paused
            GameState.Paused -> GameState.Playing
            else -> state
        }
    }

    fun setPaused(paused: Boolean) {
        if (paused && state == GameState.Playing) state = GameState.Paused
        else if (!paused && state == GameState.Paused) state = GameState.Playing
    }

    fun returnToTitle() {
        state = GameState.Title
        pendingGarbage = 0
        outgoingGarbage = 0
    }

    fun endMatchWin() {
        if (state == GameState.Playing || state == GameState.LineClear || state == GameState.Paused) {
            state = GameState.GameOver
            sfxQueue.add(SfxEvent.Tetris)
        }
    }

    fun nextPieces(): List<Int> = queue.take(3)

    private fun refillQueue() {
        while (queue.size < 7) {
            if (bag.isEmpty()) {
                bag.addAll((0..6).shuffled())
            }
            queue.add(bag.removeAt(bag.lastIndex))
        }
    }

    private fun popNextPiece(): Int {
        refillQueue()
        val p = queue.removeAt(0)
        refillQueue()
        return p
    }

    private fun spawnPiece(type: Int): Boolean {
        active.type = type
        active.rot = 0
        active.x = 3
        active.y = 0
        fallTimer = 0.0
        lockTimer = 0.0
        lockResets = 0
        if (collides(active.type, active.rot, active.x, active.y)) {
            if (soloMode == SoloMode.ZEN) {
                for (r in 0 until ROWS - 6) for (c in 0 until COLS) board[r][c] = Cell()
            } else {
                state = GameState.GameOver
                sfxQueue.add(SfxEvent.GameOver)
                return false
            }
        }
        if (!collides(active.type, active.rot, active.x, active.y + 1)) {
            active.y += 1
        }
        return true
    }

    fun collides(type: Int, rot: Int, x: Int, y: Int): Boolean {
        for ((dx, dy) in pieceCells(type, rot)) {
            val bx = x + dx
            val by = y + dy
            if (bx < 0 || bx >= COLS || by >= ROWS) return true
            if (by >= 0 && board[by][bx].type >= 0) return true
        }
        return false
    }

    private fun isGrounded() = collides(active.type, active.rot, active.x, active.y + 1)

    fun ghostY(): Int {
        if (active.type < 0) return active.y
        var gy = active.y
        while (!collides(active.type, active.rot, active.x, gy + 1)) gy++
        return gy
    }

    private fun gravityInterval(): Double {
        if (soloMode == SoloMode.ZEN) return 0.85
        val l = min(level, 20)
        return (0.8 - (l - 1) * 0.007).pow(l - 1)
    }

    fun update(dt: Double) {
        for (r in 0 until ROWS) {
            for (c in 0 until COLS) {
                if (board[r][c].flash > 0f) {
                    board[r][c].flash = (board[r][c].flash - (dt * 5.0).toFloat()).coerceAtLeast(0f)
                }
            }
        }
        if (state == GameState.LineClear) {
            clearTimer += dt
            if (clearTimer >= CLEAR_DURATION) finishLineClear()
            return
        }
        if (state != GameState.Playing) return
        matchElapsed += dt

        if (soloMode == SoloMode.ULTRA_2M) {
            modeTimer -= dt
            if (modeTimer <= 0.0) {
                modeTimer = 0.0
                soloCleared = true
                if (score > bestUltraScore) {
                    bestUltraScore = score
                    newRecord = true
                }
                state = GameState.GameOver
                sfxQueue.add(SfxEvent.Tetris)
                return
            }
        } else if (soloMode == SoloMode.SPRINT_40 || soloMode == SoloMode.SURVIVAL) {
            modeTimer += dt
            if (soloMode == SoloMode.SURVIVAL) {
                if (modeTimer > bestSurvivalTime) {
                    bestSurvivalTime = modeTimer
                    newRecord = true
                }
                val interval = (11.0 - (level - 1) * 0.50).coerceAtLeast(5.0)
                survivalTimer += dt
                if (survivalTimer >= interval) {
                    survivalTimer -= interval
                    queueGarbage(1)
                }
            }
        }

        if (isGrounded()) {
            lockTimer += dt
            if (lockTimer >= LOCK_DELAY) lockPiece()
        } else {
            lockTimer = 0.0
            fallTimer += dt
            val interval = gravityInterval()
            while (fallTimer >= interval) {
                fallTimer -= interval
                if (!collides(active.type, active.rot, active.x, active.y + 1)) {
                    active.y += 1
                } else break
            }
        }
    }

    fun moveLeft(): Boolean {
        if (state != GameState.Playing) return false
        if (!collides(active.type, active.rot, active.x - 1, active.y)) {
            active.x -= 1
            lastWasRotate = false
            resetLockIfGrounded()
            sfxQueue.add(SfxEvent.Move)
            return true
        }
        return false
    }

    fun moveRight(): Boolean {
        if (state != GameState.Playing) return false
        if (!collides(active.type, active.rot, active.x + 1, active.y)) {
            active.x += 1
            lastWasRotate = false
            resetLockIfGrounded()
            sfxQueue.add(SfxEvent.Move)
            return true
        }
        return false
    }

    fun softDrop(): Boolean {
        if (state != GameState.Playing) return false
        if (!collides(active.type, active.rot, active.x, active.y + 1)) {
            active.y += 1
            lastWasRotate = false
            fallTimer = 0.0
            score += 1
            if (score > highScore) highScore = score
            sfxQueue.add(SfxEvent.SoftDrop)
            return true
        }
        return false
    }

    fun hardDrop() {
        if (state != GameState.Playing) return
        var dist = 0
        while (!collides(active.type, active.rot, active.x, active.y + 1)) {
            active.y += 1
            dist++
        }
        if (dist > 0) lastWasRotate = false
        score += dist * 2
        if (score > highScore) highScore = score
        sfxQueue.add(SfxEvent.HardDrop)
        lockPiece()
    }

    fun rotateCw(): Boolean = tryRotate(1)
    fun rotateCcw(): Boolean = tryRotate(-1)

    private fun tryRotate(dir: Int): Boolean {
        if (state != GameState.Playing || active.type == 1) return false
        val oldRot = active.rot
        val newRot = ((oldRot + dir) + 4) % 4
        val kIdx = when {
            oldRot == 0 && newRot == 1 -> 0
            oldRot == 1 && newRot == 0 -> 1
            oldRot == 1 && newRot == 2 -> 2
            oldRot == 2 && newRot == 1 -> 3
            oldRot == 2 && newRot == 3 -> 4
            oldRot == 3 && newRot == 2 -> 5
            oldRot == 3 && newRot == 0 -> 6
            else -> 7
        }
        val kicks = if (active.type == 0) I_KICKS[kIdx] else JLSTZ_KICKS[kIdx]
        for ((kx, ky) in kicks) {
            if (!collides(active.type, newRot, active.x + kx, active.y + ky)) {
                active.rot = newRot
                active.x += kx
                active.y += ky
                lastWasRotate = true
                resetLockIfGrounded()
                sfxQueue.add(SfxEvent.Rotate)
                return true
            }
        }
        return false
    }

    fun holdPiece(): Boolean {
        if (state != GameState.Playing || !canHold) return false
        canHold = false
        val prev = holdType
        holdType = active.type
        sfxQueue.add(SfxEvent.Hold)
        if (prev < 0) spawnPiece(popNextPiece()) else spawnPiece(prev)
        return true
    }

    private fun resetLockIfGrounded() {
        if (isGrounded() && lockResets < MAX_LOCK_RESETS) {
            lockTimer = 0.0
            lockResets++
        }
    }

    private fun lockPiece() {
        lastLockTSpin = false
        if (active.type == 2 && lastWasRotate) {
            val cx = active.x + 1
            val cy = active.y + 1
            var corners = 0
            val diags = arrayOf(cx - 1 to cy - 1, cx + 1 to cy - 1, cx - 1 to cy + 1, cx + 1 to cy + 1)
            for ((dx, dy) in diags) {
                if (dx !in 0 until COLS || dy !in 0 until ROWS || board[dy][dx].type >= 0) corners++
            }
            if (corners >= 3) lastLockTSpin = true
        }
        piecesLocked++
        var anyVisible = false
        for ((dx, dy) in pieceCells(active.type, active.rot)) {
            val bx = active.x + dx
            val by = active.y + dy
            if (by >= VISIBLE_START) anyVisible = true
            if (bx in 0 until COLS && by in 0 until ROWS) {
                board[by][bx].type = active.type
                board[by][bx].flash = 1.0f
            }
        }
        if (!anyVisible) {
            state = GameState.GameOver
            sfxQueue.add(SfxEvent.GameOver)
            return
        }
        clearingRows.clear()
        for (r in 0 until ROWS) {
            if (board[r].all { it.type >= 0 }) clearingRows.add(r)
        }
        canHold = true
        if (clearingRows.isNotEmpty()) {
            clearTimer = 0.0
            state = GameState.LineClear
            sfxQueue.add(if (clearingRows.size == 4) SfxEvent.Tetris else SfxEvent.LineClear)
        } else {
            combo = -1
            applyPendingGarbage()
            if (state != GameState.GameOver) spawnPiece(popNextPiece())
        }
    }

    private fun finishLineClear() {
        val cleared = clearingRows.size
        val newBoard = Array(ROWS) { Array(COLS) { Cell() } }
        var dst = ROWS - 1
        for (r in ROWS - 1 downTo 0) {
            if (r !in clearingRows) {
                newBoard[dst--] = board[r]
            }
        }
        for (r in 0 until ROWS) board[r] = newBoard[r]

        val base = if (lastLockTSpin) {
            when (cleared) {
                1 -> 800
                2 -> 1200
                3 -> 1600
                else -> 0
            }
        } else {
            when (cleared) {
                1 -> 100
                2 -> 300
                3 -> 500
                4 -> 800
                else -> 0
            }
        }
        val isDifficult = (cleared == 4) || lastLockTSpin
        var pts = base * level
        if (isDifficult && b2b) pts = (pts * 3) / 2
        b2b = isDifficult
        combo++
        if (combo > 0) pts += 50 * combo * level
        score += pts
        if (soloMode == SoloMode.MARATHON && score > highScore) {
            highScore = score
            newRecord = true
        } else if (soloMode == SoloMode.ULTRA_2M && score > bestUltraScore) {
            bestUltraScore = score
            newRecord = true
        }

        val oldLevel = level
        lines += cleared
        level = maxOf(startLevel, 1 + (lines / 10))
        if (level > oldLevel) sfxQueue.add(SfxEvent.LevelUp)

        if (soloMode == SoloMode.INVISIBLE) {
            for (r in VISIBLE_START until ROWS) {
                for (c in 0 until COLS) {
                    if (board[r][c].type >= 0) board[r][c].flash = 0.55f
                }
            }
        }
        if (soloMode == SoloMode.SPRINT_40 && lines >= 40) {
            soloCleared = true
            if (bestSprintTime <= 0.0 || modeTimer < bestSprintTime) {
                bestSprintTime = modeTimer
                newRecord = true
            }
            clearingRows.clear()
            state = GameState.GameOver
            sfxQueue.add(SfxEvent.Tetris)
            return
        }

        var sent = when {
            lastLockTSpin -> cleared * 2
            cleared == 2 -> 1
            cleared == 3 -> 2
            cleared == 4 -> 4
            else -> 0
        }
        if (isDifficult && b2b) sent += 1
        if (combo >= 2) sent += 1
        if (sent > 0) {
            if (pendingGarbage > 0) {
                val cancel = min(pendingGarbage, sent)
                pendingGarbage -= cancel
                sent -= cancel
            }
            outgoingGarbage += sent
        }

        clearingRows.clear()
        state = GameState.Playing
        applyPendingGarbage()
        if (state != GameState.GameOver) spawnPiece(popNextPiece())
    }

    fun queueGarbage(count: Int) {
        if (count <= 0) return
        if (state == GameState.Playing || state == GameState.LineClear || state == GameState.Paused) {
            pendingGarbage = min(20, pendingGarbage + count)
        }
    }

    fun consumeOutgoingGarbage(): Int {
        val out = outgoingGarbage
        outgoingGarbage = 0
        return out
    }

    private fun applyPendingGarbage() {
        if (pendingGarbage <= 0) return
        val count = min(pendingGarbage, ROWS - 1)
        pendingGarbage -= count
        for (r in 0 until count) {
            if (board[r].any { it.type >= 0 }) {
                state = GameState.GameOver
                sfxQueue.add(SfxEvent.GameOver)
                return
            }
        }
        for (r in 0 until ROWS - count) {
            board[r] = board[r + count]
        }
        val gap = Random.nextInt(COLS)
        for (r in ROWS - count until ROWS) {
            board[r] = Array(COLS) { c ->
                if (c == gap) Cell(-1, 0f) else Cell(7, 0.6f)
            }
        }
    }

    fun serializeVisibleBoard(): String {
        val sb = StringBuilder(200)
        for (r in VISIBLE_START until ROWS) {
            for (c in 0 until COLS) {
                val t = board[r][c].type
                sb.append(if (t >= 0) ('0' + t) else '.')
            }
        }
        return sb.toString()
    }

    fun consumeSfx(): List<SfxEvent> {
        val out = sfxQueue.toList()
        sfxQueue.clear()
        return out
    }
}
