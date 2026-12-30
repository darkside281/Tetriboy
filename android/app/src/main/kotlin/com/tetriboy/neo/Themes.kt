package com.tetriboy.neo

import androidx.compose.ui.graphics.Color

data class GameTheme(
    val name: String,
    val subtitle: String,
    val shellBg: Color,
    val shellBezel: Color,
    val shellBorder: Color,
    val shellAccent: Color,
    val lcdBg: Color,
    val lcdBgInner: Color,
    val lcdGrid: Color,
    val lcdGlow: Color,
    val textPrimary: Color,
    val textSecondary: Color,
    val textHighlight: Color,
    val ghostFill: Color,
    val ghostStroke: Color,
    val pieceFill: List<Color>,
    val pieceHi: List<Color>,
    val pieceLo: List<Color>,
    val scanlines: Boolean
)

private fun c(r: Float, g: Float, b: Float, a: Float = 1f) = Color(r, g, b, a)

val THEMES = listOf(
    GameTheme(
        name = "OLIVE NEO",
        subtitle = "RETRO BACKLIT",
        shellBg = c(0.11f, 0.12f, 0.13f),
        shellBezel = c(0.17f, 0.18f, 0.20f),
        shellBorder = c(0.28f, 0.30f, 0.33f),
        shellAccent = c(0.58f, 0.16f, 0.34f),
        lcdBg = c(0.62f, 0.72f, 0.22f),
        lcdBgInner = c(0.56f, 0.67f, 0.19f),
        lcdGrid = c(0.48f, 0.58f, 0.15f, 0.35f),
        lcdGlow = c(0.75f, 0.86f, 0.35f, 0.22f),
        textPrimary = c(0.07f, 0.15f, 0.06f),
        textSecondary = c(0.20f, 0.32f, 0.11f),
        textHighlight = c(0.05f, 0.10f, 0.04f),
        ghostFill = c(0.14f, 0.26f, 0.09f, 0.16f),
        ghostStroke = c(0.10f, 0.21f, 0.07f, 0.55f),
        pieceFill = listOf(
            c(0.12f, 0.24f, 0.08f), c(0.16f, 0.30f, 0.10f), c(0.09f, 0.20f, 0.06f),
            c(0.20f, 0.35f, 0.11f), c(0.11f, 0.22f, 0.07f), c(0.14f, 0.27f, 0.09f), c(0.18f, 0.32f, 0.10f)
        ),
        pieceHi = listOf(
            c(0.34f, 0.49f, 0.18f), c(0.40f, 0.55f, 0.21f), c(0.29f, 0.43f, 0.14f),
            c(0.44f, 0.59f, 0.22f), c(0.32f, 0.46f, 0.16f), c(0.36f, 0.51f, 0.19f), c(0.42f, 0.57f, 0.21f)
        ),
        pieceLo = listOf(
            c(0.05f, 0.11f, 0.03f), c(0.07f, 0.14f, 0.04f), c(0.04f, 0.09f, 0.02f),
            c(0.08f, 0.16f, 0.05f), c(0.05f, 0.10f, 0.03f), c(0.06f, 0.12f, 0.04f), c(0.07f, 0.15f, 0.05f)
        ),
        scanlines = true
    ),
    GameTheme(
        name = "POCKET ICE",
        subtitle = "MONOCHROME PRO",
        shellBg = c(0.09f, 0.10f, 0.13f),
        shellBezel = c(0.14f, 0.16f, 0.20f),
        shellBorder = c(0.25f, 0.29f, 0.36f),
        shellAccent = c(0.25f, 0.65f, 0.88f),
        lcdBg = c(0.78f, 0.85f, 0.90f),
        lcdBgInner = c(0.72f, 0.80f, 0.86f),
        lcdGrid = c(0.55f, 0.65f, 0.74f, 0.35f),
        lcdGlow = c(0.85f, 0.94f, 1.00f, 0.28f),
        textPrimary = c(0.08f, 0.13f, 0.20f),
        textSecondary = c(0.25f, 0.34f, 0.44f),
        textHighlight = c(0.05f, 0.10f, 0.18f),
        ghostFill = c(0.12f, 0.22f, 0.34f, 0.14f),
        ghostStroke = c(0.12f, 0.22f, 0.34f, 0.50f),
        pieceFill = listOf(
            c(0.14f, 0.26f, 0.38f), c(0.18f, 0.32f, 0.46f), c(0.10f, 0.20f, 0.31f),
            c(0.21f, 0.36f, 0.50f), c(0.12f, 0.23f, 0.35f), c(0.16f, 0.29f, 0.42f), c(0.19f, 0.34f, 0.48f)
        ),
        pieceHi = listOf(
            c(0.35f, 0.52f, 0.68f), c(0.42f, 0.59f, 0.74f), c(0.29f, 0.44f, 0.59f),
            c(0.45f, 0.62f, 0.78f), c(0.32f, 0.48f, 0.64f), c(0.38f, 0.55f, 0.71f), c(0.43f, 0.60f, 0.76f)
        ),
        pieceLo = listOf(
            c(0.06f, 0.12f, 0.20f), c(0.08f, 0.15f, 0.24f), c(0.04f, 0.09f, 0.16f),
            c(0.09f, 0.18f, 0.27f), c(0.05f, 0.11f, 0.18f), c(0.07f, 0.14f, 0.22f), c(0.08f, 0.16f, 0.25f)
        ),
        scanlines = true
    ),
    GameTheme(
        name = "NEON OLED",
        subtitle = "MODERN ARCADE",
        shellBg = c(0.05f, 0.05f, 0.08f),
        shellBezel = c(0.09f, 0.10f, 0.14f),
        shellBorder = c(0.20f, 0.22f, 0.32f),
        shellAccent = c(0.00f, 0.88f, 0.95f),
        lcdBg = c(0.06f, 0.07f, 0.11f),
        lcdBgInner = c(0.04f, 0.05f, 0.09f),
        lcdGrid = c(0.16f, 0.19f, 0.28f, 0.45f),
        lcdGlow = c(0.10f, 0.25f, 0.45f, 0.18f),
        textPrimary = c(0.92f, 0.95f, 1.00f),
        textSecondary = c(0.54f, 0.60f, 0.74f),
        textHighlight = c(0.00f, 0.92f, 0.98f),
        ghostFill = c(1.00f, 1.00f, 1.00f, 0.07f),
        ghostStroke = c(0.75f, 0.85f, 1.00f, 0.42f),
        pieceFill = listOf(
            c(0.00f, 0.85f, 0.95f), c(0.98f, 0.82f, 0.15f), c(0.72f, 0.28f, 0.98f),
            c(0.18f, 0.90f, 0.45f), c(0.98f, 0.24f, 0.38f), c(0.22f, 0.50f, 0.98f), c(0.99f, 0.54f, 0.16f)
        ),
        pieceHi = listOf(
            c(0.50f, 0.96f, 1.00f), c(1.00f, 0.94f, 0.58f), c(0.88f, 0.62f, 1.00f),
            c(0.56f, 0.98f, 0.72f), c(1.00f, 0.58f, 0.66f), c(0.56f, 0.76f, 1.00f), c(1.00f, 0.76f, 0.50f)
        ),
        pieceLo = listOf(
            c(0.00f, 0.48f, 0.58f), c(0.65f, 0.48f, 0.02f), c(0.42f, 0.10f, 0.64f),
            c(0.06f, 0.52f, 0.22f), c(0.62f, 0.08f, 0.18f), c(0.08f, 0.25f, 0.64f), c(0.65f, 0.28f, 0.04f)
        ),
        scanlines = false
    ),
    GameTheme(
        name = "SUNSET RETRO",
        subtitle = "COLOR EDITION",
        shellBg = c(0.12f, 0.08f, 0.14f),
        shellBezel = c(0.18f, 0.12f, 0.22f),
        shellBorder = c(0.34f, 0.24f, 0.40f),
        shellAccent = c(1.00f, 0.42f, 0.55f),
        lcdBg = c(0.11f, 0.07f, 0.15f),
        lcdBgInner = c(0.08f, 0.05f, 0.12f),
        lcdGrid = c(0.28f, 0.18f, 0.36f, 0.42f),
        lcdGlow = c(0.48f, 0.20f, 0.45f, 0.22f),
        textPrimary = c(0.99f, 0.91f, 0.86f),
        textSecondary = c(0.76f, 0.58f, 0.72f),
        textHighlight = c(1.00f, 0.78f, 0.36f),
        ghostFill = c(1.00f, 0.75f, 0.65f, 0.08f),
        ghostStroke = c(1.00f, 0.75f, 0.65f, 0.45f),
        pieceFill = listOf(
            c(0.32f, 0.88f, 0.86f), c(1.00f, 0.82f, 0.34f), c(0.84f, 0.36f, 0.92f),
            c(0.45f, 0.92f, 0.62f), c(1.00f, 0.34f, 0.48f), c(0.42f, 0.54f, 0.98f), c(1.00f, 0.58f, 0.30f)
        ),
        pieceHi = listOf(
            c(0.66f, 0.96f, 0.95f), c(1.00f, 0.93f, 0.68f), c(0.94f, 0.68f, 0.98f),
            c(0.72f, 0.98f, 0.80f), c(1.00f, 0.64f, 0.74f), c(0.70f, 0.78f, 1.00f), c(1.00f, 0.78f, 0.60f)
        ),
        pieceLo = listOf(
            c(0.12f, 0.52f, 0.54f), c(0.68f, 0.46f, 0.10f), c(0.48f, 0.14f, 0.58f),
            c(0.18f, 0.55f, 0.32f), c(0.64f, 0.12f, 0.24f), c(0.18f, 0.26f, 0.62f), c(0.66f, 0.28f, 0.10f)
        ),
        scanlines = true
    ),
    GameTheme(
        name = "CYBERPUNK",
        subtitle = "NEON 2099",
        shellBg = c(0.03f, 0.02f, 0.07f),
        shellBezel = c(0.06f, 0.04f, 0.13f),
        shellBorder = c(0.00f, 0.95f, 1.00f),
        shellAccent = c(1.00f, 0.08f, 0.58f),
        lcdBg = c(0.04f, 0.03f, 0.10f),
        lcdBgInner = c(0.02f, 0.01f, 0.06f),
        lcdGrid = c(0.00f, 0.85f, 0.95f, 0.22f),
        lcdGlow = c(1.00f, 0.08f, 0.58f, 0.14f),
        textPrimary = c(0.00f, 0.98f, 1.00f),
        textSecondary = c(0.78f, 0.40f, 0.98f),
        textHighlight = c(1.00f, 0.12f, 0.64f),
        ghostFill = c(0.00f, 0.95f, 1.00f, 0.10f),
        ghostStroke = c(1.00f, 0.12f, 0.64f, 0.65f),
        pieceFill = listOf(
            c(0.00f, 0.96f, 1.00f), c(1.00f, 0.92f, 0.10f), c(0.82f, 0.12f, 1.00f),
            c(0.15f, 1.00f, 0.48f), c(1.00f, 0.08f, 0.52f), c(0.20f, 0.48f, 1.00f), c(1.00f, 0.46f, 0.08f)
        ),
        pieceHi = listOf(
            c(0.65f, 1.00f, 1.00f), c(1.00f, 0.98f, 0.65f), c(0.94f, 0.60f, 1.00f),
            c(0.65f, 1.00f, 0.78f), c(1.00f, 0.55f, 0.80f), c(0.60f, 0.80f, 1.00f), c(1.00f, 0.75f, 0.50f)
        ),
        pieceLo = listOf(
            c(0.00f, 0.45f, 0.58f), c(0.62f, 0.46f, 0.02f), c(0.42f, 0.04f, 0.60f),
            c(0.04f, 0.52f, 0.22f), c(0.58f, 0.02f, 0.26f), c(0.06f, 0.20f, 0.62f), c(0.60f, 0.20f, 0.02f)
        ),
        scanlines = true
    ),
    GameTheme(
        name = "AURORA",
        subtitle = "LOGO EDITION",
        shellBg = c(0.035f, 0.051f, 0.110f),
        shellBezel = c(0.059f, 0.090f, 0.165f),
        shellBorder = c(0.176f, 0.831f, 0.749f, 0.85f),
        shellAccent = c(0.659f, 0.333f, 0.969f),
        lcdBg = c(0.075f, 0.098f, 0.215f),
        lcdBgInner = c(0.016f, 0.110f, 0.118f),
        lcdGrid = c(0.220f, 0.741f, 0.973f, 0.22f),
        lcdGlow = c(0.176f, 0.831f, 0.749f, 0.16f),
        textPrimary = c(0.369f, 0.918f, 0.831f),
        textSecondary = c(0.220f, 0.741f, 0.973f),
        textHighlight = c(0.659f, 0.333f, 0.969f),
        ghostFill = c(0.176f, 0.831f, 0.749f, 0.10f),
        ghostStroke = c(0.369f, 0.918f, 0.831f, 0.55f),
        pieceFill = listOf(
            c(0.176f, 0.831f, 0.749f), c(0.369f, 0.918f, 0.831f), c(0.659f, 0.333f, 0.969f),
            c(0.220f, 0.741f, 0.973f), c(0.506f, 0.549f, 0.973f), c(0.051f, 0.580f, 0.533f), c(0.753f, 0.518f, 0.988f)
        ),
        pieceHi = listOf(
            c(0.55f, 0.96f, 0.90f), c(0.72f, 0.98f, 0.94f), c(0.85f, 0.68f, 1.00f),
            c(0.58f, 0.88f, 1.00f), c(0.75f, 0.78f, 1.00f), c(0.35f, 0.80f, 0.76f), c(0.90f, 0.78f, 1.00f)
        ),
        pieceLo = listOf(
            c(0.05f, 0.45f, 0.40f), c(0.12f, 0.55f, 0.48f), c(0.38f, 0.12f, 0.62f),
            c(0.06f, 0.40f, 0.62f), c(0.24f, 0.26f, 0.62f), c(0.02f, 0.30f, 0.28f), c(0.44f, 0.22f, 0.68f)
        ),
        scanlines = true
    )
)
