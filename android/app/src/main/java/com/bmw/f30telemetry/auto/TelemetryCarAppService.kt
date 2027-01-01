package com.bmw.f30telemetry.auto

import android.content.Intent
import androidx.car.app.CarAppService
import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.car.app.model.Action
import androidx.car.app.model.ActionStrip
import androidx.car.app.model.ItemList
import androidx.car.app.model.ListTemplate
import androidx.car.app.model.Row
import androidx.car.app.model.Template
import androidx.car.app.validation.HostValidator
import androidx.core.content.ContextCompat
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import com.bmw.f30telemetry.model.DisplayMode
import com.bmw.f30telemetry.model.TelemetryRepository
import com.bmw.f30telemetry.net.TelemetryBridgeService
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.launch
import java.util.Locale

/**
 * Servico Android Auto nativo (categoria IOT, estilo Car Scanner ELM OBD2).
 * - ZERO MediaBrowserService, ZERO Play/Pause, ZERO conflito com Spotify no Coolwalk!
 * - Exibe telemetria ao vivo da BMW 320i F30 N20 (MOST + DME HSFZ) e controla a Surface 1285 nativa QNX.
 */
class TelemetryCarAppService : CarAppService() {
    override fun createHostValidator(): HostValidator = HostValidator.ALLOW_ALL_HOSTS_VALIDATOR

    override fun onCreateSession(): Session = TelemetryCarSession()
}

class TelemetryCarSession : Session() {
    override fun onCreateScreen(intent: Intent): Screen {
        // Garante ponte UDP ativa ao abrir o app pelo painel do carro
        val svc = Intent(carContext, TelemetryBridgeService::class.java)
            .setAction(TelemetryBridgeService.ACTION_START)
        runCatching { ContextCompat.startForegroundService(carContext, svc) }
        return TelemetryCarScreen(carContext)
    }
}

class TelemetryCarScreen(carContext: CarContext) : Screen(carContext), DefaultLifecycleObserver {

    private var screenScope: CoroutineScope? = null
    private var lastInvalidateMs = 0L
    private var curPage = 0

    init {
        lifecycle.addObserver(this)
    }

    override fun onStart(owner: LifecycleOwner) {
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
        screenScope = scope
        scope.launch {
            TelemetryRepository.state.collectLatest {
                val now = System.currentTimeMillis()
                if (now - lastInvalidateMs >= 1000L) {
                    lastInvalidateMs = now
                    invalidate()
                }
            }
        }
    }

    override fun onStop(owner: LifecycleOwner) {
        screenScope?.cancel()
        screenScope = null
    }

    override fun onGetTemplate(): Template {
        val st = TelemetryRepository.currentState()
        val connStr = if (st.connected) "ONLINE" else "AGUARDANDO"
        val oilStr = st.oilTempC?.let { String.format(Locale.US, "%d°C", it) } ?: "--°C"
        val coolStr = st.coolantTempC?.let { String.format(Locale.US, "%d°C", it) } ?: "--°C"
        val boostStr = st.boostBar?.let { String.format(Locale.US, "%+.2f bar", it) } ?: "-- bar"
        val railStr = st.railPressureBar?.let { String.format(Locale.US, "%d bar", it) } ?: "-- bar"
        val battStr = st.batteryVolts?.let { String.format(Locale.US, "%.1f V", it) } ?: "-- V"
        val fuelStr = st.fuelLiters?.let { String.format(Locale.US, "%d L", it) } ?: "-- L"
        val rangeStr = st.rangeKm?.let { String.format(Locale.US, "%d km", it) } ?: "-- km"
        val tireStr = when {
            st.tpmsRdcAvailable -> "RDC"
            st.rpaAvailable -> "RPA OK"
            else -> "--"
        }

        val listBuilder = ItemList.Builder()
            .addItem(
                Row.Builder()
                    .setTitle(
                        String.format(
                            Locale.US,
                            "%d cv (pk %d) · %d Nm (pk %d)",
                            st.powerCv, st.peakPowerCv, st.torqueNm, st.peakTorqueNm
                        )
                    )
                    .addText(
                        String.format(
                            Locale.US,
                            "%d RPM · %s · %d km/h · %s",
                            st.rpm, st.gearLabel, st.speedKmh, st.drivingMode.label
                        )
                    )
                    .build()
            )
            .addItem(
                Row.Builder()
                    .setTitle("Boost: $boostStr · Rail HPFP: $railStr")
                    .addText("Óleo: $oilStr · Água: $coolStr · Bateria: $battStr")
                    .build()
            )
            .addItem(
                Row.Builder()
                    .setTitle("Tanque: $fuelStr · Autonomia: $rangeStr")
                    .addText("Pneus: $tireStr · ${st.fuelType.label} · $connStr")
                    .build()
            )
            .addItem(
                Row.Builder()
                    .setTitle("Abrir Cockpit M (Tela Cheia)")
                    .addText("Surface 1285 opaca · 3 páginas (use o knob ROTARY)")
                    .setOnClickListener {
                        TelemetryRepository.setDisplayMode(DisplayMode.FULL_COCKPIT)
                        invalidate()
                    }
                    .build()
            )
            .addItem(
                Row.Builder()
                    .setTitle("Alternar Modo: ${st.displayMode.name}")
                    .addText("Cicla: Pílula HUD · Split AA · iDrive Split · Tela Cheia · Off")
                    .setOnClickListener {
                        val next = when (TelemetryRepository.currentState().displayMode) {
                            DisplayMode.HUD_PILL -> DisplayMode.SPLIT_SCREEN
                            DisplayMode.SPLIT_SCREEN -> DisplayMode.IDRIVE_SPLIT
                            DisplayMode.IDRIVE_SPLIT -> DisplayMode.FULL_COCKPIT
                            DisplayMode.FULL_COCKPIT -> DisplayMode.OFF
                            else -> DisplayMode.HUD_PILL
                        }
                        TelemetryRepository.setDisplayMode(next)
                        invalidate()
                    }
                    .build()
            )
            .addItem(
                Row.Builder()
                    .setTitle("Trocar Página Cockpit (Atual: ${curPage + 1}/3)")
                    .addText("1: Performance · 2: Chassi & Motor · 3: Diagnóstico N20")
                    .setOnClickListener {
                        curPage = (curPage + 1) % 3
                        TelemetryRepository.setCockpitPage(curPage, 0)
                        invalidate()
                    }
                    .build()
            )

        val actionStrip = ActionStrip.Builder()
            .addAction(
                Action.Builder()
                    .setTitle("Tela M")
                    .setOnClickListener {
                        val cur = TelemetryRepository.currentState().displayMode
                        val next = if (cur == DisplayMode.FULL_COCKPIT) DisplayMode.OFF else DisplayMode.FULL_COCKPIT
                        TelemetryRepository.setDisplayMode(next)
                        invalidate()
                    }
                    .build()
            )
            .addAction(
                Action.Builder()
                    .setTitle("Pag ${curPage + 1}")
                    .setOnClickListener {
                        curPage = (curPage + 1) % 3
                        TelemetryRepository.setCockpitPage(curPage, 0)
                        invalidate()
                    }
                    .build()
            )
            .build()

        return ListTemplate.Builder()
            .setSingleList(listBuilder.build())
            .setTitle("///M Telemetry · BMW 320i N20")
            .setHeaderAction(Action.APP_ICON)
            .setActionStrip(actionStrip)
            .build()
    }
}
