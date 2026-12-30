package com.tetriboy.neo

import java.io.BufferedReader
import java.io.BufferedWriter
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.NetworkInterface
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.ConcurrentLinkedQueue
import kotlin.concurrent.thread

enum class NetStatus { Offline, HostingWait, Connected, Error }

data class OpponentState(
    val valid: Boolean = false,
    val cells: IntArray = IntArray(200) { -1 },
    val score: Int = 0,
    val lines: Int = 0,
    val level: Int = 1,
    val gameOver: Boolean = false
)

class NetworkManager {
    @Volatile var status = NetStatus.Offline
        private set
    @Volatile var isHost = false
        private set
    @Volatile var statusMsg = ""
        private set
    @Volatile var opponent = OpponentState()
        private set

    private val incomingLines = ConcurrentLinkedQueue<String>()
    private var serverSocket: ServerSocket? = null
    private var peerSocket: Socket? = null
    private var writer: BufferedWriter? = null
    @Volatile private var incomingGarbage = 0
    @Volatile private var startSignal = false
    @Volatile private var pauseSignal: Boolean? = null
    @Volatile private var quitSignal = false
    @Volatile private var discoveredIp: String? = null
    @Volatile private var discoveryRunning = false
    private var udpSocket: DatagramSocket? = null

    fun setDiscoveryActive(active: Boolean) {
        if (active == discoveryRunning) return
        discoveryRunning = active
        if (!active) {
            try { udpSocket?.close() } catch (_: Exception) {}
            udpSocket = null
            return
        }
        thread(isDaemon = true) {
            try {
                val ds = DatagramSocket(null).apply {
                    reuseAddress = true
                    bind(InetSocketAddress(7891))
                    soTimeout = 600
                }
                udpSocket = ds
                val buf = ByteArray(128)
                val localIp = getLocalIp()
                while (discoveryRunning) {
                    try {
                        val pkt = DatagramPacket(buf, buf.size)
                        ds.receive(pkt)
                        val msg = String(pkt.data, 0, pkt.length)
                        val sender = pkt.address?.hostAddress ?: ""
                        if (msg.startsWith("TETRIBOY_HOST") && sender.isNotEmpty() && sender != localIp) {
                            discoveredIp = sender
                            statusMsg = "FOUND HOST: $sender"
                        }
                    } catch (_: Exception) {}
                }
            } catch (_: Exception) {
            } finally {
                try { udpSocket?.close() } catch (_: Exception) {}
                udpSocket = null
            }
        }
    }

    fun consumeDiscoveredIp(): String? {
        val ip = discoveredIp
        discoveredIp = null
        return ip
    }

    fun host(port: Int = 7890) {
        disconnect()
        isHost = true
        status = NetStatus.HostingWait
        statusMsg = "WAITING ON ${getLocalIp()}:$port"
        thread(isDaemon = true) {
            var bcastSock: DatagramSocket? = null
            try {
                val ss = ServerSocket(port)
                ss.soTimeout = 1000
                serverSocket = ss
                bcastSock = DatagramSocket().apply { broadcast = true }
                val payload = "TETRIBOY_HOST $port".toByteArray()
                val bcastAddr = InetAddress.getByName("255.255.255.255")
                while (status == NetStatus.HostingWait) {
                    try {
                        val pkt = DatagramPacket(payload, payload.size, bcastAddr, 7891)
                        bcastSock.send(pkt)
                    } catch (_: Exception) {}
                    try {
                        val sock = ss.accept()
                        ss.close()
                        serverSocket = null
                        bcastSock.close()
                        setupPeer(sock, "PLAYER 2: ${sock.inetAddress.hostAddress}")
                        return@thread
                    } catch (_: java.net.SocketTimeoutException) {
                    }
                }
            } catch (_: Exception) {
                if (status == NetStatus.HostingWait) {
                    status = NetStatus.Error
                    statusMsg = "HOST FAILED"
                }
            } finally {
                try { bcastSock?.close() } catch (_: Exception) {}
            }
        }
    }

    fun join(ip: String, port: Int = 7890) {
        disconnect()
        isHost = false
        status = NetStatus.HostingWait
        statusMsg = "CONNECTING..."
        thread(isDaemon = true) {
            try {
                val sock = Socket()
                sock.connect(InetSocketAddress(ip.trim(), port), 2500)
                setupPeer(sock, "CONNECTED TO $ip")
                sendStart()
            } catch (_: Exception) {
                status = NetStatus.Error
                statusMsg = "CONNECT FAILED"
            }
        }
    }

    private fun setupPeer(sock: Socket, msg: String) {
        sock.tcpNoDelay = true
        peerSocket = sock
        writer = BufferedWriter(OutputStreamWriter(sock.getOutputStream()))
        status = NetStatus.Connected
        statusMsg = msg
        thread(isDaemon = true) {
            try {
                val reader = BufferedReader(InputStreamReader(sock.getInputStream()))
                while (status == NetStatus.Connected) {
                    val line = reader.readLine() ?: break
                    if (line.isNotEmpty()) incomingLines.add(line)
                }
            } catch (_: Exception) {
            } finally {
                if (status == NetStatus.Connected) {
                    disconnect()
                    status = NetStatus.Error
                    statusMsg = "PEER DISCONNECTED"
                }
            }
        }
    }

    fun poll() {
        while (true) {
            val line = incomingLines.poll() ?: break
            handleLine(line)
        }
    }

    private fun handleLine(line: String) {
        val parts = line.trim().split(' ')
        when (parts.firstOrNull()) {
            "G" -> {
                val count = parts.getOrNull(1)?.toIntOrNull() ?: 0
                if (count > 0) incomingGarbage += count
            }
            "B" -> {
                val grid = parts.getOrNull(1) ?: return
                if (grid.length != 200) return
                val sc = parts.getOrNull(2)?.toIntOrNull() ?: 0
                val ln = parts.getOrNull(3)?.toIntOrNull() ?: 0
                val lv = parts.getOrNull(4)?.toIntOrNull() ?: 1
                val cells = IntArray(200) { i ->
                    val ch = grid[i]
                    if (ch in '0'..'7') ch - '0' else -1
                }
                opponent = opponent.copy(valid = true, cells = cells, score = sc, lines = ln, level = lv)
            }
            "S" -> {
                startSignal = true
                opponent = opponent.copy(gameOver = false)
            }
            "X" -> {
                opponent = opponent.copy(gameOver = true)
            }
            "P" -> {
                val v = parts.getOrNull(1)?.toIntOrNull()
                if (v != null) pauseSignal = (v != 0)
            }
            "Q" -> {
                quitSignal = true
            }
        }
    }

    fun sendGarbage(count: Int) {
        if (count > 0) sendLine("G $count")
    }

    fun sendBoard(grid200: String, score: Int, lines: Int, level: Int) {
        sendLine("B $grid200 $score $lines $level")
    }

    fun sendStart() = sendLine("S")
    fun sendGameOver() = sendLine("X")
    fun sendPause(paused: Boolean) = sendLine(if (paused) "P 1" else "P 0")
    fun sendQuit() {
        val w = writer
        val s = peerSocket
        if (status == NetStatus.Connected && w != null) {
            status = NetStatus.Offline
            val t = thread(isDaemon = true) {
                try {
                    synchronized(w) {
                        w.write("Q")
                        w.newLine()
                        w.flush()
                    }
                } catch (_: Exception) {
                } finally {
                    try { s?.close() } catch (_: Exception) {}
                }
            }
            try { t.join(150) } catch (_: Exception) {}
        }
        disconnect()
    }

    private fun sendLine(line: String) {
        val w = writer ?: return
        if (status != NetStatus.Connected) return
        thread(isDaemon = true) {
            try {
                synchronized(w) {
                    w.write(line)
                    w.newLine()
                    w.flush()
                }
            } catch (_: Exception) {
            }
        }
    }

    fun consumeIncomingGarbage(): Int {
        val g = incomingGarbage
        incomingGarbage = 0
        return g
    }

    fun consumeStartSignal(): Boolean {
        val s = startSignal
        startSignal = false
        return s
    }

    fun consumePauseSignal(): Boolean? {
        val p = pauseSignal
        pauseSignal = null
        return p
    }

    fun consumeQuitSignal(): Boolean {
        val q = quitSignal
        quitSignal = false
        return q
    }

    fun resetOpponentState() {
        opponent = OpponentState()
    }

    fun disconnect() {
        status = NetStatus.Offline
        isHost = false
        statusMsg = ""
        incomingGarbage = 0
        startSignal = false
        pauseSignal = null
        quitSignal = false
        opponent = OpponentState()
        incomingLines.clear()
        discoveryRunning = false
        discoveredIp = null
        try { udpSocket?.close() } catch (_: Exception) {}
        udpSocket = null
        try { serverSocket?.close() } catch (_: Exception) {}
        try { peerSocket?.close() } catch (_: Exception) {}
        serverSocket = null
        peerSocket = null
        writer = null
    }

    companion object {
        fun getLocalIp(): String {
            try {
                val en = NetworkInterface.getNetworkInterfaces()
                while (en.hasMoreElements()) {
                    val intf = en.nextElement()
                    val addrs = intf.inetAddresses
                    while (addrs.hasMoreElements()) {
                        val addr = addrs.nextElement()
                        if (!addr.isLoopbackAddress && addr is Inet4Address) {
                            return addr.hostAddress ?: "127.0.0.1"
                        }
                    }
                }
            } catch (_: Exception) {}
            return "127.0.0.1"
        }
    }
}
