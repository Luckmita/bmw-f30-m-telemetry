package com.bmw.f30telemetry.net

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.ConnectivityManager
import android.net.LinkProperties
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.os.Build
import android.os.IBinder
import androidx.core.app.NotificationCompat
import androidx.core.app.ServiceCompat
import com.bmw.f30telemetry.R
import com.bmw.f30telemetry.model.TelemetryRepository
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledExecutorService
import java.util.concurrent.TimeUnit

/**
 * ForegroundService (connectedDevice) que mantem a ponte UDP 172.16.224.1:52780 ativa
 * mesmo com o Samsung S25+ com tela apagada no bolso.
 * Faz bind explicito no Wi-Fi do carro (sem exigir NET_CAPABILITY_INTERNET) para nao vazar pro 5G.
 * ZERO AudioFocus.
 */
class TelemetryBridgeService : Service() {

    companion object {
        const val ACTION_START = "com.bmw.f30telemetry.ACTION_START"
        const val ACTION_START_DEMO = "com.bmw.f30telemetry.ACTION_START_DEMO"
        const val ACTION_STOP = "com.bmw.f30telemetry.ACTION_STOP"
        private const val CHANNEL_ID = "bmw_telemetry_bridge"
        private const val NOTIF_ID = 52780
    }

    private val bridge = UdpTelemetryBridge()
    private var scheduler: ScheduledExecutorService? = null
    private var connectivityManager: ConnectivityManager? = null
    private var wifiCallback: ConnectivityManager.NetworkCallback? = null
    private var demoMode = false
    private var demoTimeSec = 0.0

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        createNotificationChannel()
        TelemetryRepository.activeBridge = bridge
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_STOP -> {
                stopSelf()
                return START_NOT_STICKY
            }
            ACTION_START_DEMO -> {
                demoMode = true
                promoteForeground("Modo Simulacao N20 ativo")
                startDemoLoop()
            }
            else -> {
                demoMode = false
                promoteForeground("Conectando a BMW NBT Evo (172.16.224.1:52780)...")
                val cm = getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
                connectivityManager = cm
                findCarWifiNetwork(cm)?.let { (net, label) ->
                    bridge.bindWifiNetwork(net, label)
                }
                registerCarWifiCallback()
                startLiveBridge()
            }
        }
        return START_STICKY
    }

    private fun extractIpv4(cm: ConnectivityManager, network: Network): String? {
        val lp = cm.getLinkProperties(network) ?: return null
        return lp.linkAddresses
            .mapNotNull { it.address?.hostAddress }
            .firstOrNull { it.startsWith("172.16.224.") }
            ?: lp.linkAddresses.mapNotNull { it.address?.hostAddress }.firstOrNull { it.contains('.') }
    }

    @Suppress("DEPRECATION")
    private fun findCarWifiNetwork(cm: ConnectivityManager): Pair<Network, String>? {
        val wifiNets = cm.allNetworks.filter { n ->
            cm.getNetworkCapabilities(n)?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true
        }
        if (wifiNets.isEmpty()) return null
        // Prioridade 1: sub-rede BMW uap0 (172.16.224.x)
        for (n in wifiNets) {
            val ip = extractIpv4(cm, n)
            if (ip != null && ip.startsWith("172.16.224.")) return n to ip
        }
        // Prioridade 2: Wi-Fi sem internet
        for (n in wifiNets) {
            val caps = cm.getNetworkCapabilities(n)
            if (caps != null && !caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)) {
                return n to (extractIpv4(cm, n) ?: "Wi-Fi carro")
            }
        }
        // Prioridade 3: qualquer Wi-Fi ativo
        val first = wifiNets.first()
        return first to (extractIpv4(cm, first) ?: "Wi-Fi")
    }

    private fun registerCarWifiCallback() {
        if (wifiCallback != null) return
        val cm = connectivityManager ?: (getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager).also {
            connectivityManager = it
        }
        val req = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        val cb = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                val ip = extractIpv4(cm, network) ?: "Wi-Fi disponivel"
                if (ip.startsWith("172.16.224.") || bridge.boundWifiInfo == "nenhum" || bridge.boundWifiInfo == "padrao") {
                    bridge.bindWifiNetwork(network, ip)
                    bridge.sendPing()
                }
            }

            override fun onLinkPropertiesChanged(network: Network, linkProperties: LinkProperties) {
                val bmwIp = linkProperties.linkAddresses
                    .mapNotNull { it.address?.hostAddress }
                    .firstOrNull { it.startsWith("172.16.224.") }
                if (bmwIp != null) {
                    bridge.bindWifiNetwork(network, bmwIp)
                    bridge.sendPing()
                }
            }

            override fun onLost(network: Network) {
                findCarWifiNetwork(cm)?.let { (net, label) ->
                    bridge.bindWifiNetwork(net, label)
                } ?: bridge.bindWifiNetwork(null, "sem Wi-Fi")
            }
        }
        wifiCallback = cb
        try {
            cm.registerNetworkCallback(req, cb)
        } catch (_: Exception) {
            // Fallback: usa roteamento padrao se o dispositivo restringir callback
        }
    }

    private fun startLiveBridge() {
        scheduler?.shutdownNow()
        bridge.startListening(
            stateProvider = { TelemetryRepository.currentState() },
            onUpdate = { updated -> TelemetryRepository.updateState(updated) }
        )
        val exec = Executors.newSingleThreadScheduledExecutor()
        scheduler = exec
        exec.scheduleWithFixedDelay({
            bridge.sendPing()
        }, 0L, 4L, TimeUnit.SECONDS)
    }

    private fun startDemoLoop() {
        bridge.stopListening()
        scheduler?.shutdownNow()
        val exec = Executors.newSingleThreadScheduledExecutor()
        scheduler = exec
        exec.scheduleWithFixedDelay({
            demoTimeSec += 0.1
            val next = bridge.simulateTick(demoTimeSec, TelemetryRepository.currentState())
            TelemetryRepository.updateState(next)
        }, 0L, 100L, TimeUnit.MILLISECONDS)
    }

    private fun createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val mgr = getSystemService(NotificationManager::class.java)
            val channel = NotificationChannel(
                CHANNEL_ID,
                getString(R.string.channel_bridge_name),
                NotificationManager.IMPORTANCE_LOW
            ).apply {
                description = getString(R.string.channel_bridge_desc)
            }
            mgr.createNotificationChannel(channel)
        }
    }

    private fun promoteForeground(text: String) {
        val type = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE
        } else {
            0
        }
        ServiceCompat.startForeground(this, NOTIF_ID, buildNotification(text), type)
    }

    private fun buildNotification(text: String): Notification {
        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_stat_telemetry)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(text)
            .setOngoing(true)
            .build()
    }

    override fun onDestroy() {
        scheduler?.shutdownNow()
        scheduler = null
        bridge.stop()
        wifiCallback?.let { cb ->
            try {
                connectivityManager?.unregisterNetworkCallback(cb)
            } catch (_: Exception) {
            }
        }
        wifiCallback = null
        if (TelemetryRepository.activeBridge === bridge) {
            TelemetryRepository.activeBridge = null
        }
        super.onDestroy()
    }
}
