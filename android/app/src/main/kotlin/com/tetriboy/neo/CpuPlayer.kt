package com.tetriboy.neo

import kotlin.math.abs
import kotlin.random.Random

enum class CpuDifficulty(val label: String) {
    EASY("EASY"), MEDIUM("MEDIUM"), HARD("HARD")
}

class CpuPlayer {
    private var diff = CpuDifficulty.MEDIUM
    private var hasTarget = false
    private var targetRot = 0
    private var targetX = 3
    private var thinkTimer = 0.0
    private var stepTimer = 0.0

    fun reset(difficulty: CpuDifficulty) {
        diff = difficulty
        hasTarget = false
        targetRot = 0
        targetX = 3
        thinkTimer = 0.35
        stepTimer = 0.0
    }

    fun update(cpuGame: TetrisGame, dt: Double) {
        if (cpuGame.state == GameState.LineClear) {
            hasTarget = false
            return
        }
        if (cpuGame.state != GameState.Playing) return

        if (!hasTarget) {
            thinkTimer -= dt
            if (thinkTimer > 0.0) return
            planMove(cpuGame)
            hasTarget = true
            stepTimer = 0.0
        }

        val stepInterval = when (diff) {
            CpuDifficulty.EASY -> 0.42
            CpuDifficulty.MEDIUM -> 0.24
            CpuDifficulty.HARD -> 0.12
        }
        stepTimer += dt
        if (stepTimer < stepInterval) return
        stepTimer -= stepInterval

        fun nextThink() = when (diff) {
            CpuDifficulty.EASY -> 0.85
            CpuDifficulty.MEDIUM -> 0.45
            CpuDifficulty.HARD -> 0.22
        }

        val act = cpuGame.active
        if (act.rot != targetRot) {
            if (!cpuGame.rotateCw()) {
                cpuGame.hardDrop()
                hasTarget = false
                thinkTimer = nextThink()
            }
            return
        }
        if (act.x < targetX) {
            if (!cpuGame.moveRight()) {
                cpuGame.hardDrop()
                hasTarget = false
                thinkTimer = nextThink()
            }
            return
        }
        if (act.x > targetX) {
            if (!cpuGame.moveLeft()) {
                cpuGame.hardDrop()
                hasTarget = false
                thinkTimer = nextThink()
            }
            return
        }
        cpuGame.hardDrop()
        hasTarget = false
        thinkTimer = nextThink()
    }

    private fun planMove(cpuGame: TetrisGame) {
        val act = cpuGame.active
        var bestScore = Double.NEGATIVE_INFINITY
        var bestRot = act.rot
        var bestX = act.x
        val noiseAmp = when (diff) {
            CpuDifficulty.EASY -> 6.5
            CpuDifficulty.MEDIUM -> 1.2
            CpuDifficulty.HARD -> 0.0
        }

        val maxRots = if (act.type == 1) 1 else 4
        for (r in 0 until maxRots) {
            for (x in -2 until TetrisGame.COLS) {
                if (cpuGame.collides(act.type, r, x, 1)) continue
                var y = 1
                while (!cpuGame.collides(act.type, r, x, y + 1)) y++

                val sim = Array(TetrisGame.ROWS) { row ->
                    IntArray(TetrisGame.COLS) { col -> cpuGame.board[row][col].type }
                }
                var valid = true
                for ((dx, dy) in TetrisGame.pieceCells(act.type, r)) {
                    val bx = x + dx
                    val by = y + dy
                    if (by !in 0 until TetrisGame.ROWS || bx !in 0 until TetrisGame.COLS) {
                        valid = false
                        break
                    }
                    sim[by][bx] = act.type
                }
                if (!valid) continue

                val noise = if (noiseAmp > 0.0) (Random.nextDouble() * 2.0 - 1.0) * noiseAmp else 0.0
                val sc = evaluateBoard(sim) + noise
                if (sc > bestScore) {
                    bestScore = sc
                    bestRot = r
                    bestX = x
                }
            }
        }
        targetRot = bestRot
        targetX = bestX
    }

    private fun evaluateBoard(board: Array<IntArray>): Double {
        var lines = 0
        val heights = IntArray(TetrisGame.COLS)
        var holes = 0
        for (r in 0 until TetrisGame.ROWS) {
            var full = true
            for (c in 0 until TetrisGame.COLS) {
                if (board[r][c] < 0) full = false
                else if (heights[c] == 0) heights[c] = TetrisGame.ROWS - r
            }
            if (full) lines++
        }
        for (c in 0 until TetrisGame.COLS) {
            var seen = false
            for (r in 0 until TetrisGame.ROWS) {
                if (board[r][c] >= 0) seen = true
                else if (seen) holes++
            }
        }
        var agg = 0
        var bump = 0
        for (c in 0 until TetrisGame.COLS) {
            agg += heights[c]
            if (c + 1 < TetrisGame.COLS) bump += abs(heights[c] - heights[c + 1])
        }
        val lineBonus = if (lines == 4) 4.5 else lines * 0.85
        return lineBonus - 0.51 * agg - 0.85 * holes - 0.22 * bump
    }
}
