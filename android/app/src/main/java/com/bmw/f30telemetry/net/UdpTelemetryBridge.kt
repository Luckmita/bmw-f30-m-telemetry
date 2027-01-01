package com.bmw.f30telemetry.net

import android.net.Network
import android.os.ParcelFileDescriptor
import com.bmw.f30telemetry.model.DisplayMode
import com.bmw.f30telemetry.model.DrivingMode
import com.bmw.f30telemetry.model.FuelType
import com.bmw.f30telemetry.model.TelemetryState
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.SocketTimeoutException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executors
import kotlin.math.abs
import kotlin.math.roundToInt
import kotlin.math.sin

/**
 * Ponte UDP bidirecional com o daemon nbt-aad (hu-omap, 172.16.224.1:52780).
 * Portas 52780/udp e 52790/tcp ficam dentro da faixa 49512:65535 ja liberada em pf.conf (uap0).
 * Protocolo binario little-endian v3 (68 bytes, alinhamento natural ARMv7) identico a
 * milestone-7/src/car/telemetry_protocol.hpp.
 *
 * Melhorias de producao (Android 14/15 - Samsung S25+):
 *   - bindWifiNetwork(network) para forcar pacotes no Wi-Fi sem internet do carro (nao vaza pro 5G)
 *   - soTimeout + watchdog (> 2000 ms sem pacote -> connected = false)
 *   - ExecutorService unico + lock de socket (zero vazamento / zero race condition)
 *   - Peak Hold de 3,5 segundos antes de iniciar decaimento suave
 */
class UdpTelemetryBridge(
    private val headUnitIp: String = "172.16.224.1",
    private val port: Int = UDP_PORT
) {
    companion object {
        const val UDP_PORT = 52780
        const val SYNC_TCP_PORT = 52790
        const val MAGIC_BMWM = 0x424D574D
        const val VERSION = 3
        const val PACKET_BYTES = 68
        const val CMD_BYTES = 16
        const val TEMP_NONE: Short = -32768
        const val BOOST_NONE: Short = -32768
        const val GFORCE_NONE: Short = -32768

        const val SOCKET_TIMEOUT_MS = 1000
        const val DISCONNECT_WATCHDOG_MS = 2000L
        const val PEAK_HOLD_MS = 3500L

        const val CMD_SET_DISPLAY_MODE = 1
        const val CMD_SET_ZBE_GAINS = 2
        const val CMD_PING = 3
        const val CMD_SET_COCKPIT_FOCUS = 4
        const val CMD_SET_PAGE = 5

        const val LIFT_HOLD_MS = 1800L

        const val FLAG_OIL_VALID = 1 shl 3
        const val FLAG_COOLANT_VALID = 1 shl 4
        const val FLAG_OUTSIDE_VALID = 1 shl 5
        const val FLAG_SPEED_VALID = 1 shl 8
        const val FLAG_GEAR_VALID = 1 shl 9
        const val FLAG_FUEL_VALID = 1 shl 10
        const val FLAG_VOLTAGE_VALID = 1 shl 11
        const val FLAG_TPMS_RDC_VALID = 1 shl 12
        const val FLAG_RPA_VALID = 1 shl 13
        const val FLAG_RPM_VALID = 1 shl 14
        const val FLAG_BOOST_VALID = 1 shl 15
        const val FLAG_OIL_PRESS_VALID = 1 shl 16
        const val FLAG_RAIL_PRESS_VALID = 1 shl 17
        const val FLAG_GFORCE_VALID = 1 shl 18
        const val FLAG_NIGHT_MODE = 1 shl 19
    }

    private val socketLock = Any()
    private val txExecutor = Executors.newSingleThreadExecutor { r ->
        Thread(r, "udp-telemetry-tx").apply { isDaemon = true }
    }

    @Volatile
    private var running = false
    @Volatile
    private var wifiNetwork: Network? = null
    @Volatile
    private var lastPacketMs: Long = 0L

    @Volatile
    var boundWifiInfo: String = "nenhum"
    @Volatile
    var txPackets: Int = 0
    @Volatile
    var rxPackets: Int = 0
    @Volatile
    var lastError: String? = null

    private var rxSocket: DatagramSocket? = null

    private var peakPower = 0
    private var peakPowerAtMs = 0L
    private var peakTorque = 0
    private var peakTorqueAtMs = 0L
    private var peakRpm = 0
    private var peakRpmAtMs = 0L
    private var peakBoost = 0.0f
    private var peakBoostAtMs = 0L

    private var dispPowerCv = 0
    private var dispTorqueNm = 0
    private var powerDropAtMs = 0L
    private var torqueDropAtMs = 0L
    private var lastDecodeMs = 0L
    private var powerDropping = false
    private var torqueDropping = false

    private fun bindSocketToWifi(s: DatagramSocket, net: Network?) {
        if (net == null) return
        try {
            net.bindSocket(s)
        } catch (_: Exception) {
            runCatching {
                ParcelFileDescriptor.fromDatagramSocket(s).use { pfd ->
                    net.bindSocket(pfd.fileDescriptor)
                }
            }
        }
    }

    /**
     * Vincula os sockets UDP ao objeto Network do Wi-Fi do carro (ConnectivityManager.NetworkCallback),
     * impedindo o Android 14/15 de rotear os datagramas pela interface 5G/LTE.
     * IMPORTANTE: bindSocket() precisa ser chamado ANTES de DatagramSocket.bind(), entao ao trocar de rede
     * fechamos rxSocket para que o loop RX recrie um socket novo ja vinculado a rede certa.
     */
    fun bindWifiNetwork(network: Network?, label: String = "") {
        val prev = wifiNetwork
        wifiNetwork = network
        boundWifiInfo = if (network != null) (label.ifEmpty { "Wi-Fi ligado" }) else "padrao"
        if (running && network != prev) {
            synchronized(socketLock) {
                rxSocket?.close()
                rxSocket = null
            }
        }
    }

    fun decodePacket(
        bytes: ByteArray,
        length: Int,
        current: TelemetryState,
        nowMs: Long = System.currentTimeMillis()
    ): TelemetryState? {
        if (length < PACKET_BYTES) return null
        val buf = ByteBuffer.wrap(bytes, 0, length).order(ByteOrder.LITTLE_ENDIAN)
        val magic = buf.int                                  //  0..3
        val version = buf.get().toInt() and 0xFF             //  4
        if (magic != MAGIC_BMWM || version != VERSION) return null

        val modeCode = buf.get().toInt() and 0xFF            //  5
        val fuelTypeCode = buf.get().toInt() and 0xFF        //  6
        val cockpitFocused = (buf.get().toInt() and 0xFF) != 0 // 7
        val flags = buf.int                                  //  8..11
        val powerKwTenths = buf.int                          // 12..15
        val torqueNmTenths = buf.int                         // 16..19
        val avgL100Tenths = buf.int                          // 20..23
        val oilTenths = buf.short                            // 24..25
        val coolantTenths = buf.short                        // 26..27
        val outsideTenths = buf.short                        // 28..29
        val speedTenths = buf.short.toInt() and 0xFFFF       // 30..31
        val gearCode = buf.get().toInt() and 0xFF            // 32
        val driveModeCode = buf.get().toInt() and 0xFF       // 33
        val dscMode = buf.get().toInt() and 0xFF             // 34
        val fuelLitersRaw = buf.get().toInt() and 0xFF       // 35
        val rangeKmRaw = buf.short.toInt() and 0xFFFF        // 36..37
        val batteryMv = buf.short.toInt() and 0xFFFF         // 38..39
        val tireKpa = IntArray(4) { buf.short.toInt() and 0xFFFF } // 40..47
        val tireTempRaw = IntArray(4) { buf.get().toInt() }        // 48..51
        val tireMask = buf.get().toInt() and 0xFF            // 52
        val turboCooldownSec = buf.get().toInt() and 0xFF    // 53
        val rpmRaw = buf.short.toInt() and 0xFFFF            // 54..55
        val boostMbar = buf.short                            // 56..57
        val oilPressKpa = buf.short.toInt() and 0xFFFF       // 58..59
        val railBarRaw = buf.short.toInt() and 0xFFFF        // 60..61
        val gLatMilli = buf.short                            // 62..63
        val gLonMilli = buf.short                            // 64..65
        val seq = buf.short.toInt() and 0xFFFF               // 66..67

        val cv = if (powerKwTenths > 0) ((powerKwTenths.toLong() * 13596L + 50000L) / 100000L).toInt() else 0
        val nm = if (torqueNmTenths > 0) (torqueNmTenths + 5) / 10 else 0
        val kmL = if (avgL100Tenths > 0) ((10000 + avgL100Tenths / 2) / avgL100Tenths) / 10.0f else 0.0f
        val dMode = DrivingMode.fromCode(driveModeCode)

        val rpmVal = if ((flags and FLAG_RPM_VALID) != 0) rpmRaw else 0
        val boostVal = if ((flags and FLAG_BOOST_VALID) != 0 && boostMbar != BOOST_NONE) boostMbar / 1000.0f else null
        val oilPressVal = if ((flags and FLAG_OIL_PRESS_VALID) != 0 && oilPressKpa > 0) oilPressKpa / 100.0f else null
        val railBarVal = if ((flags and FLAG_RAIL_PRESS_VALID) != 0 && railBarRaw > 0) railBarRaw else null
        val gForceValid = (flags and FLAG_GFORCE_VALID) != 0

        // Lift-off hold (1.8 s) + smooth glide-down to 0 for Power (cv) and Torque (Nm)
        val dtMs = if (lastDecodeMs > 0L) (nowMs - lastDecodeMs).coerceIn(1L, 250L) else 50L
        lastDecodeMs = nowMs
        if (cv >= dispPowerCv) {
            dispPowerCv = cv
            powerDropping = false
        } else if (!powerDropping) {
            powerDropping = true
            powerDropAtMs = nowMs
        } else if (nowMs - powerDropAtMs >= LIFT_HOLD_MS) {
            val step = maxOf(((dispPowerCv - cv) * dtMs / 320L).toInt(), (current.profile.maxPowerCv * dtMs / 1400L).toInt().coerceAtLeast(1))
            dispPowerCv = (dispPowerCv - step).coerceAtLeast(cv)
            if (dispPowerCv == cv) powerDropping = false
        }

        if (nm >= dispTorqueNm) {
            dispTorqueNm = nm
            torqueDropping = false
        } else if (!torqueDropping) {
            torqueDropping = true
            torqueDropAtMs = nowMs
        } else if (nowMs - torqueDropAtMs >= LIFT_HOLD_MS) {
            val step = maxOf(((dispTorqueNm - nm) * dtMs / 320L).toInt(), (current.profile.maxTorqueNm * dtMs / 1400L).toInt().coerceAtLeast(1))
            dispTorqueNm = (dispTorqueNm - step).coerceAtLeast(nm)
            if (dispTorqueNm == nm) torqueDropping = false
        }

        // Peak Hold 3,5 s antes de iniciar decaimento suave (estilo P3 / conta-giros de corrida)
        if (cv >= peakPower) {
            peakPower = cv
            peakPowerAtMs = nowMs
        } else if (nowMs - peakPowerAtMs >= PEAK_HOLD_MS) {
            peakPower = maxOf(cv, peakPower - 1)
        }

        if (nm >= peakTorque) {
            peakTorque = nm
            peakTorqueAtMs = nowMs
        } else if (nowMs - peakTorqueAtMs >= PEAK_HOLD_MS) {
            peakTorque = maxOf(nm, peakTorque - 1)
        }

        if (rpmVal >= peakRpm) {
            peakRpm = rpmVal
            peakRpmAtMs = nowMs
        } else if (nowMs - peakRpmAtMs >= PEAK_HOLD_MS) {
            peakRpm = maxOf(rpmVal, peakRpm - 40)
        }

        if (boostVal != null) {
            if (boostVal >= peakBoost) {
                peakBoost = boostVal
                peakBoostAtMs = nowMs
            } else if (nowMs - peakBoostAtMs >= PEAK_HOLD_MS) {
                peakBoost = maxOf(boostVal, peakBoost - 0.015f)
            }
        }

        val rdcValid = (flags and FLAG_TPMS_RDC_VALID) != 0
        val rpaValid = (flags and FLAG_RPA_VALID) != 0
        lastPacketMs = nowMs

        return current.copy(
            connected = true,
            displayMode = DisplayMode.fromCode(modeCode),
            fuelType = FuelType.fromCode(fuelTypeCode),
            cockpitFocused = cockpitFocused,
            nightMode = (flags and FLAG_NIGHT_MODE) != 0,
            turboCooldownSec = turboCooldownSec,
            powerCv = dispPowerCv,
            torqueNm = dispTorqueNm,
            peakPowerCv = peakPower,
            peakTorqueNm = peakTorque,
            avgConsKmL = kmL,
            oilTempC = if ((flags and FLAG_OIL_VALID) != 0 && oilTenths != TEMP_NONE) oilTenths / 10 else null,
            oilPressureBar = oilPressVal,
            railPressureBar = railBarVal,
            gLat = if (gForceValid && gLatMilli != GFORCE_NONE) gLatMilli / 1000.0f else null,
            gLon = if (gForceValid && gLonMilli != GFORCE_NONE) gLonMilli / 1000.0f else null,
            coolantTempC = if ((flags and FLAG_COOLANT_VALID) != 0 && coolantTenths != TEMP_NONE) coolantTenths / 10 else null,
            outsideTempC = if ((flags and FLAG_OUTSIDE_VALID) != 0 && outsideTenths != TEMP_NONE) outsideTenths / 10 else null,
            speedKmh = if ((flags and FLAG_SPEED_VALID) != 0) speedTenths / 10 else 0,
            rpm = rpmVal,
            peakRpm = peakRpm,
            boostBar = boostVal,
            peakBoostBar = peakBoost,
            gearLabel = if ((flags and FLAG_GEAR_VALID) != 0) formatGear(gearCode, dMode) else "--",
            dscMode = dscMode,
            fuelLiters = if ((flags and FLAG_FUEL_VALID) != 0) fuelLitersRaw else null,
            rangeKm = if ((flags and FLAG_FUEL_VALID) != 0) rangeKmRaw else null,
            batteryVolts = if ((flags and FLAG_VOLTAGE_VALID) != 0) batteryMv / 1000.0f else null,
            tpmsRdcAvailable = rdcValid,
            rpaAvailable = rpaValid,
            tirePsi = tireKpa.map { kpa -> if (rdcValid && kpa > 0) ((kpa * 14504 + 5000) / 10000) / 10.0f else null },
            tireTempC = tireTempRaw.map { t -> if (rdcValid && t != -128) t else null },
            tireOk = List(4) { i -> ((tireMask shr (i * 2)) and 0x03) == 0 },
            seq = seq,
            drivingMode = dMode
        )
    }

    private fun formatGear(gearCode: Int, mode: DrivingMode): String {
        val sport = mode == DrivingMode.SPORT || mode == DrivingMode.SPORT_PLUS
        return when (gearCode) {
            1 -> "N"
            2 -> "R"
            3 -> "P"
            4 -> "D"
            in 5..12 -> "${if (sport) "S" else "D"}${gearCode - 4}"
            else -> "--"
        }
    }

    fun sendDisplayMode(mode: DisplayMode) {
        sendCmd(cmdType = CMD_SET_DISPLAY_MODE, modeCode = mode.code, cockpitFocused = mode == DisplayMode.FULL_COCKPIT)
    }

    fun sendCockpitFocus(focused: Boolean) {
        sendCmd(cmdType = CMD_SET_COCKPIT_FOCUS, modeCode = 0, cockpitFocused = focused)
    }

    fun sendPageAndPhase(page: Int, phasePreview: Int) {
        val buf = ByteBuffer.allocate(CMD_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(MAGIC_BMWM)
        buf.put(VERSION.toByte())
        buf.put(CMD_SET_PAGE.toByte())
        buf.put(page.coerceIn(0, 2).toByte())
        buf.put(0.toByte())
        buf.putShort(0)
        buf.putShort(0)
        buf.putShort(0)
        buf.put(phasePreview.coerceIn(0, 3).toByte())
        buf.put(0.toByte())
        sendRaw(buf.array())
    }

    /**
     * Envia ping leve ao daemon nbt-aad para registrar o IP DHCP dinamico do S25+ (172.16.224.x).
     */
    fun sendPing() {
        sendCmd(cmdType = CMD_PING, modeCode = 0, cockpitFocused = false)
    }

    fun sendZbeGains(enabled: Boolean, panGainPct: Int, zoomGainPct: Int, deadzone: Int) {
        val buf = ByteBuffer.allocate(CMD_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(MAGIC_BMWM)
        buf.put(VERSION.toByte())
        buf.put(CMD_SET_ZBE_GAINS.toByte())
        buf.put(0.toByte())
        buf.put(if (enabled) 1.toByte() else 0.toByte())
        buf.putShort(panGainPct.coerceIn(25, 300).toShort())
        buf.putShort(zoomGainPct.coerceIn(25, 300).toShort())
        buf.putShort(deadzone.coerceIn(5, 200).toShort())
        buf.put(0.toByte())
        buf.put(0.toByte())
        sendRaw(buf.array())
    }

    private fun sendCmd(cmdType: Int, modeCode: Int, cockpitFocused: Boolean) {
        val buf = ByteBuffer.allocate(CMD_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(MAGIC_BMWM)
        buf.put(VERSION.toByte())
        buf.put(cmdType.toByte())
        buf.put(modeCode.toByte())
        buf.put(1.toByte())
        buf.putShort(100)
        buf.putShort(100)
        buf.putShort(35)
        buf.put(if (cockpitFocused) 1.toByte() else 0.toByte())
        buf.put(0.toByte())
        sendRaw(buf.array())
    }

    private fun sendRaw(payload: ByteArray) {
        if (txExecutor.isShutdown) return
        txExecutor.execute {
            try {
                val existing = synchronized(socketLock) { rxSocket }
                val s = existing ?: DatagramSocket(null).apply {
                    reuseAddress = true
                    bind(InetSocketAddress(0)) // PRIMEIRO bind() para gerar porta valida (evita "port out of range:-1")!
                    bindSocketToWifi(this, wifiNetwork)
                }
                val ownsSocket = (existing == null)
                try {
                    val addr = InetAddress.getByName(headUnitIp)
                    s.send(DatagramPacket(payload, payload.size, addr, port))
                    txPackets++
                    lastError = null
                } finally {
                    if (ownsSocket) s.close()
                }
            } catch (e: Exception) {
                lastError = "TX: ${e.message ?: e.javaClass.simpleName}"
            }
        }
    }

    fun startListening(stateProvider: () -> TelemetryState, onUpdate: (TelemetryState) -> Unit) {
        if (running) return
        running = true
        Thread({
            val buffer = ByteArray(256)
            while (running) {
                var localSocket: DatagramSocket? = null
                try {
                    localSocket = DatagramSocket(null).apply {
                        reuseAddress = true
                        soTimeout = SOCKET_TIMEOUT_MS
                        bind(InetSocketAddress(port)) // PRIMEIRO bind(port) (evita "port out of range:-1" no Android 14/15)!
                        bindSocketToWifi(this, wifiNetwork)
                    }
                    synchronized(socketLock) {
                        rxSocket?.close()
                        rxSocket = localSocket
                    }
                    lastError = null

                    // Anuncia presença imediatamente para o QNX aprender o IP DHCP do celular
                    sendPing()
                    var lastPingMs = System.currentTimeMillis()

                    while (running && synchronized(socketLock) { rxSocket === localSocket }) {
                        try {
                            val pkt = DatagramPacket(buffer, buffer.size)
                            localSocket.receive(pkt)
                            decodePacket(pkt.data, pkt.length, stateProvider())?.let { decoded ->
                                rxPackets++
                                onUpdate(decoded)
                            }
                        } catch (_: SocketTimeoutException) {
                            val now = System.currentTimeMillis()
                            val cur = stateProvider()
                            if (cur.connected && now - lastPacketMs > DISCONNECT_WATCHDOG_MS) {
                                onUpdate(cur.copy(connected = false))
                            }
                            if (now - lastPingMs >= 3000L) {
                                sendPing()
                                lastPingMs = now
                            }
                        }
                    }
                } catch (e: Exception) {
                    if (running) {
                        lastError = "RX: ${e.message ?: e.javaClass.simpleName}"
                        val cur = stateProvider()
                        if (cur.connected) onUpdate(cur.copy(connected = false))
                        try { Thread.sleep(500L) } catch (_: InterruptedException) {}
                    }
                } finally {
                    synchronized(socketLock) {
                        if (rxSocket === localSocket) rxSocket = null
                    }
                    localSocket?.close()
                }
            }
        }, "udp-telemetry-rx").apply { isDaemon = true }.start()
    }

    fun stopListening() {
        running = false
        synchronized(socketLock) {
            rxSocket?.close()
            rxSocket = null
        }
    }

    fun stop() {
        stopListening()
        txExecutor.shutdownNow()
    }

    fun simulateTick(timeSec: Double, current: TelemetryState): TelemetryState {
        val frac = (0.5 + 0.35 * sin(timeSec) + 0.15 * sin(timeSec * 2.3)).coerceIn(0.05, 1.0)
        val cv = (current.profile.maxPowerCv * frac).roundToInt()
        val nm = (current.profile.maxTorqueNm * (frac * 1.1).coerceAtMost(1.0)).roundToInt()
        val baseKmL = if (current.fuelType == FuelType.ETHANOL) 10.0 else 14.2
        val spanKmL = if (current.fuelType == FuelType.ETHANOL) 5.5 else 7.8
        val kmL = ((baseKmL - frac * spanKmL) * 10).roundToInt() / 10.0f
        val speed = (28 + frac * 165).roundToInt()
        val gearNum = (2 + (1.0 - abs(frac - 0.5)) * 4).roundToInt().coerceIn(2, 8)
        val isSport = current.drivingMode == DrivingMode.SPORT || current.drivingMode == DrivingMode.SPORT_PLUS
        val rpmBase = if (isSport) 1650 else 950
        val rpmSim = (rpmBase + frac * (6850 - rpmBase)).roundToInt()
        val boostSim = ((-0.55 + frac * (current.profile.maxBoostBar + 0.55)) * 100).roundToInt() / 100.0f
        return current.copy(
            connected = false,
            powerCv = cv,
            torqueNm = nm,
            peakPowerCv = maxOf(cv, current.peakPowerCv),
            peakTorqueNm = maxOf(nm, current.peakTorqueNm),
            avgConsKmL = kmL,
            oilTempC = 98,
            oilPressureBar = ((1.6 + frac * 3.6) * 10).roundToInt() / 10.0f,
            railPressureBar = (65 + frac * 128).roundToInt(),
            gLat = (sin(timeSec * 1.1) * 0.42 * 100).roundToInt() / 100.0f,
            gLon = (((frac - 0.32) * 0.82) * 100).roundToInt() / 100.0f,
            coolantTempC = if (isSport) 91 else 105,
            outsideTempC = 24,
            speedKmh = speed,
            rpm = rpmSim,
            peakRpm = maxOf(rpmSim, current.peakRpm),
            boostBar = boostSim,
            peakBoostBar = maxOf(boostSim, current.peakBoostBar),
            gearLabel = formatGear(gearNum + 3, current.drivingMode),
            fuelLiters = 43,
            rangeKm = if (current.fuelType == FuelType.ETHANOL) 340 else 478,
            batteryVolts = 13.0f,
            tpmsRdcAvailable = true,
            rpaAvailable = true,
            tirePsi = listOf(32.5f, 32.5f, 34.8f, 35.0f),
            tireTempC = listOf(39, 38, 41, 41),
            tireOk = listOf(true, true, true, true),
            seq = (current.seq + 1) and 0xFFFF
        )
    }
}
