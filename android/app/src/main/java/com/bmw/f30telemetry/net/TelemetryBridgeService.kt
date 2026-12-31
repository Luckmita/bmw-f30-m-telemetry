package com.bmw.f30telemetry.net

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.ConnectivityManager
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
                registerCarWifiCallback()
                startLiveBridge()
            }
        }
        return START_STICKY
    }

    private fun registerCarWifiCallback() {
        if (wifiCallback != null) return
        val cm = getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
        connectivityManager = cm
        val req = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        val cb = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                bridge.bindWifiNetwork(network)
                bridge.sendPing()
            }

            override fun onLost(network: Network) {
                bridge.bindWifiNetwork(null)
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
            .setSmallIcon(android.R.drawable.ic_menu_compass)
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
