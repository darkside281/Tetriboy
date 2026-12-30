package com.tetriboy.neo

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.MediaPlayer
import kotlin.concurrent.thread
import kotlin.math.abs

enum class BgmMode(val label: String) {
    CHIPTUNE1("CHIPTUNE 1"),
    CHIPTUNE2("CHIPTUNE 2"),
    CHIPTUNE3("CHIPTUNE 3"),
    CHIPTUNE_MIX("CHIPTUNE MIX"),
    PIANO("PIANO"),
    OFF("OFF")
}

class SoundEngine(private val context: Context) {
    companion object {
        private const val SAMPLE_RATE = 44100
        private const val TEMPO_1 = 2.35
        private const val TEMPO_2 = 2.55
        private const val TEMPO_3 = 2.25

        private data class BgmNote(val mel: Double, val bass: Double, val beats: Double)

        private fun MutableList<BgmNote>.addSec(src: List<BgmNote>, melMul: Double = 1.0, bassMul: Double = 1.0) {
            for (n in src) add(BgmNote(n.mel * melMul, n.bass * bassMul, n.beats))
        }

        private val BGM_SEQ_1: List<BgmNote> by lazy {
            val intro = listOf(
                BgmNote(440.00, 110.00, 1.0), BgmNote(523.25, 110.00, 1.0), BgmNote(659.25, 130.81, 1.0), BgmNote(523.25, 130.81, 1.0),
                BgmNote(587.33, 146.83, 1.0), BgmNote(659.25, 146.83, 1.0), BgmNote(493.88, 123.47, 1.5), BgmNote(0.0, 123.47, 0.5),
                BgmNote(440.00, 110.00, 0.5), BgmNote(493.88, 110.00, 0.5), BgmNote(523.25, 130.81, 1.0), BgmNote(587.33, 146.83, 1.0), BgmNote(659.25, 164.81, 1.0),
                BgmNote(783.99, 196.00, 1.0), BgmNote(880.00, 220.00, 1.5), BgmNote(0.0, 164.81, 0.5)
            )
            val secA = listOf(
                BgmNote(659.25, 164.81, 1.0), BgmNote(493.88, 164.81, 0.5), BgmNote(523.25, 196.00, 0.5),
                BgmNote(587.33, 220.00, 1.0), BgmNote(523.25, 196.00, 0.5), BgmNote(493.88, 164.81, 0.5),
                BgmNote(440.00, 110.00, 1.0), BgmNote(440.00, 110.00, 0.5), BgmNote(523.25, 130.81, 0.5),
                BgmNote(659.25, 164.81, 1.0), BgmNote(587.33, 146.83, 0.5), BgmNote(523.25, 130.81, 0.5),
                BgmNote(493.88, 123.47, 1.5), BgmNote(523.25, 130.81, 0.5), BgmNote(587.33, 146.83, 1.0),
                BgmNote(659.25, 164.81, 1.0), BgmNote(523.25, 130.81, 1.0), BgmNote(440.00, 110.00, 1.0),
                BgmNote(440.00, 110.00, 1.0), BgmNote(0.0, 110.00, 1.0),
                BgmNote(587.33, 146.83, 1.5), BgmNote(698.46, 174.61, 0.5), BgmNote(880.00, 220.00, 1.0),
                BgmNote(783.99, 196.00, 0.5), BgmNote(698.46, 174.61, 0.5), BgmNote(659.25, 164.81, 1.5),
                BgmNote(523.25, 130.81, 0.5), BgmNote(659.25, 164.81, 1.0), BgmNote(587.33, 146.83, 0.5),
                BgmNote(523.25, 130.81, 0.5), BgmNote(493.88, 123.47, 1.0), BgmNote(493.88, 123.47, 0.5),
                BgmNote(523.25, 130.81, 0.5), BgmNote(587.33, 146.83, 1.0), BgmNote(659.25, 164.81, 1.0),
                BgmNote(523.25, 130.81, 1.0), BgmNote(440.00, 110.00, 1.0), BgmNote(440.00, 110.00, 1.0)
            )
            val secB = listOf(
                BgmNote(659.25, 110.00, 2.0), BgmNote(523.25, 130.81, 2.0), BgmNote(587.33, 123.47, 2.0), BgmNote(493.88, 123.47, 2.0),
                BgmNote(523.25, 110.00, 2.0), BgmNote(440.00, 110.00, 2.0), BgmNote(415.30, 103.83, 2.0), BgmNote(493.88, 123.47, 2.0),
                BgmNote(659.25, 110.00, 2.0), BgmNote(523.25, 130.81, 2.0), BgmNote(587.33, 146.83, 2.0), BgmNote(493.88, 123.47, 2.0),
                BgmNote(523.25, 130.81, 1.0), BgmNote(659.25, 164.81, 1.0), BgmNote(880.00, 220.00, 2.0), BgmNote(830.61, 207.65, 2.0), BgmNote(0.0, 164.81, 2.0)
            )
            val secC = listOf(
                BgmNote(440.00, 110.00, 0.5), BgmNote(523.25, 110.00, 0.5), BgmNote(659.25, 130.81, 0.5), BgmNote(880.00, 130.81, 0.5),
                BgmNote(783.99, 146.83, 0.5), BgmNote(698.46, 146.83, 0.5), BgmNote(659.25, 164.81, 0.5), BgmNote(587.33, 164.81, 0.5),
                BgmNote(523.25, 130.81, 0.5), BgmNote(587.33, 130.81, 0.5), BgmNote(659.25, 164.81, 0.5), BgmNote(783.99, 164.81, 0.5),
                BgmNote(698.46, 174.61, 1.0), BgmNote(659.25, 164.81, 1.0), BgmNote(587.33, 146.83, 1.0), BgmNote(523.25, 130.81, 1.0),
                BgmNote(493.88, 123.47, 0.5), BgmNote(587.33, 123.47, 0.5), BgmNote(659.25, 146.83, 0.5), BgmNote(783.99, 146.83, 0.5),
                BgmNote(698.46, 174.61, 0.5), BgmNote(659.25, 164.81, 0.5), BgmNote(587.33, 146.83, 0.5), BgmNote(523.25, 130.81, 0.5),
                BgmNote(493.88, 123.47, 1.0), BgmNote(523.25, 130.81, 0.5), BgmNote(587.33, 146.83, 0.5), BgmNote(659.25, 164.81, 1.0),
                BgmNote(587.33, 146.83, 0.5), BgmNote(523.25, 130.81, 0.5), BgmNote(493.88, 123.47, 1.0), BgmNote(415.30, 103.83, 1.0),
                BgmNote(440.00, 110.00, 1.5), BgmNote(0.0, 110.00, 0.5)
            )
            val breakdown = listOf(
                BgmNote(0.0, 110.00, 1.0), BgmNote(440.00, 110.00, 1.0), BgmNote(0.0, 130.81, 1.0), BgmNote(523.25, 130.81, 1.0),
                BgmNote(0.0, 146.83, 1.0), BgmNote(587.33, 146.83, 1.0), BgmNote(0.0, 164.81, 1.0), BgmNote(659.25, 164.81, 1.0),
                BgmNote(880.00, 174.61, 1.5), BgmNote(783.99, 174.61, 0.5), BgmNote(698.46, 174.61, 1.0), BgmNote(659.25, 164.81, 1.0),
                BgmNote(587.33, 146.83, 1.5), BgmNote(523.25, 130.81, 0.5), BgmNote(493.88, 123.47, 2.0)
            )
            mutableListOf<BgmNote>().apply {
                addSec(intro); addSec(secA); addSec(secB); addSec(secC); addSec(breakdown)
                addSec(secA, 1.12246, 1.12246); addSec(secC, 1.12246, 1.12246); addSec(secB); addSec(intro)
            }
        }

        private val BGM_SEQ_2: List<BgmNote> by lazy {
            val mainA = listOf(
                BgmNote(659.25, 164.81, 0.5), BgmNote(783.99, 164.81, 0.5), BgmNote(987.77, 164.81, 0.5), BgmNote(783.99, 164.81, 0.5),
                BgmNote(659.25, 146.83, 0.5), BgmNote(739.99, 146.83, 0.5), BgmNote(880.00, 146.83, 1.0),
                BgmNote(587.33, 130.81, 0.5), BgmNote(659.25, 130.81, 0.5), BgmNote(783.99, 130.81, 0.5), BgmNote(659.25, 130.81, 0.5),
                BgmNote(587.33, 123.47, 0.5), BgmNote(659.25, 123.47, 0.5), BgmNote(739.99, 123.47, 1.0),
                BgmNote(659.25, 164.81, 0.5), BgmNote(783.99, 164.81, 0.5), BgmNote(987.77, 164.81, 0.5), BgmNote(1174.66, 164.81, 0.5),
                BgmNote(1318.51, 196.00, 1.0), BgmNote(1174.66, 196.00, 0.5), BgmNote(987.77, 196.00, 0.5),
                BgmNote(880.00, 146.83, 0.5), BgmNote(987.77, 146.83, 0.5), BgmNote(783.99, 146.83, 0.5), BgmNote(739.99, 146.83, 0.5),
                BgmNote(659.25, 164.81, 1.5), BgmNote(0.0, 164.81, 0.5)
            )
            val bridge = listOf(
                BgmNote(523.25, 130.81, 1.0), BgmNote(659.25, 130.81, 0.5), BgmNote(783.99, 130.81, 0.5),
                BgmNote(587.33, 146.83, 1.0), BgmNote(739.99, 146.83, 0.5), BgmNote(880.00, 146.83, 0.5),
                BgmNote(659.25, 164.81, 1.0), BgmNote(783.99, 164.81, 0.5), BgmNote(987.77, 164.81, 0.5),
                BgmNote(880.00, 146.83, 0.5), BgmNote(783.99, 146.83, 0.5), BgmNote(739.99, 123.47, 1.0),
                BgmNote(659.25, 164.81, 1.5), BgmNote(0.0, 164.81, 0.5)
            )
            val bassSolo = listOf(
                BgmNote(0.0, 164.81, 1.0), BgmNote(329.63, 164.81, 0.5), BgmNote(392.00, 164.81, 0.5),
                BgmNote(493.88, 146.83, 1.0), BgmNote(440.00, 146.83, 0.5), BgmNote(392.00, 146.83, 0.5),
                BgmNote(329.63, 130.81, 1.0), BgmNote(392.00, 130.81, 0.5), BgmNote(493.88, 130.81, 0.5),
                BgmNote(587.33, 123.47, 1.5), BgmNote(0.0, 123.47, 0.5),
                BgmNote(659.25, 164.81, 1.0), BgmNote(783.99, 196.00, 1.0), BgmNote(987.77, 220.00, 1.0), BgmNote(1174.66, 246.94, 1.0),
                BgmNote(1318.51, 164.81, 2.0), BgmNote(0.0, 164.81, 2.0)
            )
            mutableListOf<BgmNote>().apply {
                addSec(bassSolo); addSec(mainA); addSec(bridge); addSec(mainA, 1.0, 0.5)
                addSec(bridge, 1.1892, 1.1892); addSec(mainA, 1.1892, 1.1892); addSec(bassSolo)
                addSec(mainA); addSec(bridge); addSec(mainA)
            }
        }

        private val BGM_SEQ_3: List<BgmNote> by lazy {
            val secA = listOf(
                BgmNote(523.25, 130.81, 1.0), BgmNote(659.25, 130.81, 0.5), BgmNote(783.99, 130.81, 0.5),
                BgmNote(1046.50, 196.00, 1.0), BgmNote(987.77, 196.00, 0.5), BgmNote(783.99, 196.00, 0.5),
                BgmNote(880.00, 174.61, 1.0), BgmNote(783.99, 174.61, 0.5), BgmNote(659.25, 174.61, 0.5),
                BgmNote(587.33, 196.00, 1.5), BgmNote(0.0, 196.00, 0.5),
                BgmNote(659.25, 164.81, 1.0), BgmNote(783.99, 164.81, 0.5), BgmNote(880.00, 164.81, 0.5),
                BgmNote(783.99, 146.83, 1.0), BgmNote(659.25, 146.83, 0.5), BgmNote(587.33, 146.83, 0.5),
                BgmNote(523.25, 130.81, 1.0), BgmNote(587.33, 196.00, 1.0), BgmNote(523.25, 130.81, 1.5), BgmNote(0.0, 130.81, 0.5)
            )
            val secB = listOf(
                BgmNote(698.46, 174.61, 1.0), BgmNote(880.00, 174.61, 0.5), BgmNote(1046.50, 174.61, 0.5),
                BgmNote(987.77, 196.00, 1.0), BgmNote(783.99, 196.00, 0.5), BgmNote(659.25, 196.00, 0.5),
                BgmNote(698.46, 146.83, 1.0), BgmNote(587.33, 146.83, 0.5), BgmNote(659.25, 146.83, 0.5),
                BgmNote(783.99, 196.00, 1.5), BgmNote(0.0, 196.00, 0.5),
                BgmNote(523.25, 130.81, 0.5), BgmNote(659.25, 164.81, 0.5), BgmNote(783.99, 196.00, 0.5), BgmNote(1046.50, 130.81, 0.5),
                BgmNote(783.99, 196.00, 1.0), BgmNote(523.25, 130.81, 1.0)
            )
            val secC = listOf(
                BgmNote(440.00, 110.00, 1.5), BgmNote(523.25, 110.00, 0.5), BgmNote(659.25, 130.81, 1.0), BgmNote(587.33, 130.81, 1.0),
                BgmNote(523.25, 146.83, 1.5), BgmNote(587.33, 146.83, 0.5), BgmNote(659.25, 164.81, 2.0),
                BgmNote(698.46, 174.61, 1.5), BgmNote(880.00, 174.61, 0.5), BgmNote(783.99, 196.00, 1.0), BgmNote(659.25, 196.00, 1.0),
                BgmNote(587.33, 146.83, 2.0), BgmNote(783.99, 196.00, 2.0)
            )
            mutableListOf<BgmNote>().apply {
                addSec(secA); addSec(secB); addSec(secC)
                addSec(secA, 1.12246, 1.12246); addSec(secB, 1.12246, 1.12246); addSec(secC)
                addSec(secA); addSec(secB); addSec(secA)
            }
        }
    }

    private class Voice {
        var active = false
        var phase = 0.0
        var f0 = 440.0
        var f1 = 440.0
        var elapsed = 0.0
        var duration = 0.1
        var volume = 0.2
        var duty = 0.5
        var isNoise = false
    }

    @Volatile var sfxEnabled = true
    @Volatile var bgmMode = BgmMode.CHIPTUNE1
    @Volatile var titleMusic = false
    @Volatile var bgmPlaying = false
        set(value) {
            field = value
            updateMediaPlayer()
        }

    private var mediaPlayer: MediaPlayer? = null
    private var loadedResId: Int = 0
    @Volatile private var activeMixTrack = 0
    @Volatile private var resetSeqFlag = false

    fun setMusicMode(mode: BgmMode) {
        if (bgmMode != mode) {
            bgmMode = mode
            resetSeqFlag = true
            if (mode == BgmMode.CHIPTUNE_MIX) {
                activeMixTrack = kotlin.random.Random.nextInt(3)
            }
            releaseMediaPlayer()
        }
        updateMediaPlayer()
    }

    private fun releaseMediaPlayer() {
        try {
            mediaPlayer?.stop()
            mediaPlayer?.release()
        } catch (_: Exception) {}
        mediaPlayer = null
        loadedResId = 0
    }

    private fun targetResId(): Int = when (bgmMode) {
        BgmMode.CHIPTUNE1 -> R.raw.chiptune01
        BgmMode.CHIPTUNE2 -> R.raw.chiptune02
        BgmMode.CHIPTUNE3 -> R.raw.chiptune03
        BgmMode.CHIPTUNE_MIX -> when (activeMixTrack) {
            1 -> R.raw.chiptune02
            2 -> R.raw.chiptune03
            else -> R.raw.chiptune01
        }
        BgmMode.PIANO -> R.raw.piano
        BgmMode.OFF -> 0
    }

    private fun updateMediaPlayer() {
        val resId = targetResId()
        val shouldPlay = (resId != 0 && bgmPlaying)
        if (shouldPlay) {
            if (mediaPlayer == null || loadedResId != resId) {
                releaseMediaPlayer()
                loadedResId = resId
                mediaPlayer = MediaPlayer.create(context, resId)?.apply {
                    isLooping = (bgmMode != BgmMode.CHIPTUNE_MIX)
                    setVolume(0.55f, 0.55f)
                    if (bgmMode == BgmMode.CHIPTUNE_MIX) {
                        setOnCompletionListener {
                            activeMixTrack = (activeMixTrack + 1 + kotlin.random.Random.nextInt(2)) % 3
                            releaseMediaPlayer()
                            updateMediaPlayer()
                        }
                    }
                }
            }
            if (mediaPlayer?.isPlaying == false) {
                mediaPlayer?.start()
            }
        } else {
            if (mediaPlayer?.isPlaying == true) {
                mediaPlayer?.pause()
            }
        }
    }

    private val voices = Array(12) { Voice() }
    private val lock = Any()
    @Volatile private var running = false
    private var track: AudioTrack? = null

    fun start() {
        if (running) return
        running = true
        val minBuf = AudioTrack.getMinBufferSize(
            SAMPLE_RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT
        ).coerceAtLeast(2048)

        val t = AudioTrack.Builder()
            .setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build()
            )
            .setAudioFormat(
                AudioFormat.Builder()
                    .setSampleRate(SAMPLE_RATE)
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                    .build()
            )
            .setBufferSizeInBytes(minBuf)
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build()
        track = t
        t.play()

        thread(isDaemon = true) {
            val buf = ShortArray(1024)
            val dt = 1.0 / SAMPLE_RATE
            var bgmTimer = 0.0
            var bgmTrackElapsed = 0.0
            var bgmStep = 0
            var melPhase = 0.0
            var bassPhase = 0.0
            var noiseState = 0x12345678

            while (running) {
                for (i in buf.indices) {
                    var s = 0.0
                    if (resetSeqFlag) {
                        resetSeqFlag = false
                        bgmStep = 0
                        bgmTimer = 0.0
                        bgmTrackElapsed = 0.0
                    }
                    if (titleMusic && !bgmPlaying && bgmMode != BgmMode.OFF) {
                        if (bgmStep >= BGM_SEQ_1.size) bgmStep = 0
                        val note = BGM_SEQ_1[bgmStep]
                        val dur = note.beats / TEMPO_1
                        bgmTimer += dt
                        if (bgmTimer >= dur) {
                            bgmTimer -= dur
                            bgmStep = (bgmStep + 1) % BGM_SEQ_1.size
                        }
                        val env = (1.0 - (bgmTimer / dur) * 0.65).coerceAtLeast(0.0)
                        if (note.mel > 0.0) {
                            melPhase += note.mel * dt
                            if (melPhase >= 1.0) melPhase -= 1.0
                            s += (if (melPhase < 0.25) 1.0 else -1.0) * 0.045 * env
                        }
                        if (note.bass > 0.0) {
                            bassPhase += note.bass * dt
                            if (bassPhase >= 1.0) bassPhase -= 1.0
                            s += (4.0 * abs(bassPhase - 0.5) - 1.0) * 0.055
                        }
                    } else if (false && (bgmMode == BgmMode.CHIPTUNE1 || bgmMode == BgmMode.CHIPTUNE2 ||
                            bgmMode == BgmMode.CHIPTUNE3 || bgmMode == BgmMode.CHIPTUNE_MIX) && bgmPlaying) {
                        val track = if (bgmMode == BgmMode.CHIPTUNE_MIX) activeMixTrack else bgmMode.ordinal
                        val seq = when (track) {
                            1 -> BGM_SEQ_2
                            2 -> BGM_SEQ_3
                            else -> BGM_SEQ_1
                        }
                        val bps = when (track) {
                            1 -> TEMPO_2
                            2 -> TEMPO_3
                            else -> TEMPO_1
                        }
                        if (bgmStep >= seq.size) bgmStep = 0
                        val note = seq[bgmStep]
                        val dur = note.beats / bps
                        bgmTimer += dt
                        bgmTrackElapsed += dt
                        if (bgmTimer >= dur) {
                            bgmTimer -= dur
                            bgmStep++
                            if (bgmStep >= seq.size) {
                                bgmStep = 0
                                if (bgmMode == BgmMode.CHIPTUNE_MIX && bgmTrackElapsed >= 120.0) {
                                    bgmTrackElapsed = 0.0
                                    activeMixTrack = (activeMixTrack + 1 + kotlin.random.Random.nextInt(2)) % 3
                                }
                            }
                        }
                        val env = (1.0 - (bgmTimer / dur) * 0.65).coerceAtLeast(0.0)
                        if (note.mel > 0.0) {
                            melPhase += note.mel * dt
                            if (melPhase >= 1.0) melPhase -= 1.0
                            s += (if (melPhase < 0.25) 1.0 else -1.0) * 0.055 * env
                        }
                        if (note.bass > 0.0) {
                            bassPhase += note.bass * dt
                            if (bassPhase >= 1.0) bassPhase -= 1.0
                            s += (4.0 * abs(bassPhase - 0.5) - 1.0) * 0.065
                        }
                    }

                    synchronized(lock) {
                        for (v in voices) {
                            if (!v.active) continue
                            val p = v.elapsed / v.duration
                            if (p >= 1.0) {
                                v.active = false
                                continue
                            }
                            val env = (1.0 - p) * (1.0 - p)
                            val vs = if (v.isNoise) {
                                noiseState = noiseState * 1664525 + 1013904223
                                if (((noiseState ushr 16) and 1) != 0) 1.0 else -1.0
                            } else {
                                val freq = v.f0 + (v.f1 - v.f0) * p
                                v.phase += freq * dt
                                if (v.phase >= 1.0) v.phase -= 1.0
                                if (v.phase < v.duty) 1.0 else -1.0
                            }
                            s += vs * v.volume * env
                            v.elapsed += dt
                        }
                    }

                    buf[i] = (s.coerceIn(-0.85, 0.85) * 32767.0).toInt().toShort()
                }
                try {
                    t.write(buf, 0, buf.size)
                } catch (_: Exception) {
                    break
                }
            }
        }
    }

    fun playSfx(ev: SfxEvent) {
        if (!sfxEnabled) return
        when (ev) {
            SfxEvent.Move -> addVoice(520.0, 560.0, 0.032, 0.09, 0.25)
            SfxEvent.Rotate -> addVoice(660.0, 880.0, 0.050, 0.11, 0.25)
            SfxEvent.SoftDrop -> addVoice(260.0, 220.0, 0.025, 0.06, 0.50)
            SfxEvent.HardDrop -> {
                addVoice(180.0, 65.0, 0.09, 0.18, 0.50)
                addVoice(100.0, 50.0, 0.06, 0.12, 0.50, true)
            }
            SfxEvent.Hold -> addVoice(440.0, 660.0, 0.065, 0.10, 0.25)
            SfxEvent.LineClear -> {
                addVoice(523.25, 783.99, 0.14, 0.16, 0.25)
                addVoice(783.99, 1046.50, 0.18, 0.14, 0.50)
            }
            SfxEvent.Tetris -> {
                addVoice(523.25, 1046.50, 0.24, 0.20, 0.25)
                addVoice(659.25, 1318.51, 0.28, 0.16, 0.50)
            }
            SfxEvent.LevelUp -> addVoice(587.33, 1174.66, 0.22, 0.16, 0.25)
            SfxEvent.GameOver -> addVoice(440.0, 110.0, 0.45, 0.20, 0.50)
        }
    }

    private fun addVoice(f0: Double, f1: Double, dur: Double, vol: Double, duty: Double, noise: Boolean = false) {
        synchronized(lock) {
            for (v in voices) {
                if (!v.active) {
                    v.active = true
                    v.phase = 0.0
                    v.f0 = f0
                    v.f1 = f1
                    v.elapsed = 0.0
                    v.duration = dur
                    v.volume = vol
                    v.duty = duty
                    v.isNoise = noise
                    return
                }
            }
        }
    }

    fun stop() {
        running = false
        try {
            mediaPlayer?.stop()
            mediaPlayer?.release()
        } catch (_: Exception) {}
        mediaPlayer = null
        try {
            track?.stop()
            track?.release()
        } catch (_: Exception) {}
        track = null
    }
}
