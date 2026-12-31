package com.bmw.f30telemetry.auto

import android.content.Intent
import androidx.car.app.CarAppService
import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.car.app.model.Action
import androidx.car.app.model.GridItem
import androidx.car.app.model.GridTemplate
import androidx.car.app.model.ItemList
import androidx.car.app.model.Template
import androidx.car.app.validation.HostValidator
import com.bmw.f30telemetry.model.DisplayMode
import com.bmw.f30telemetry.model.TelemetryRepository
import java.util.Locale

/**
 * CarAppService (categoria IOT) para o Android Auto na tela 8.8" da BMW F30.
 * Permite ler os principais sensores N20 e alternar o modo de exibicao com 1 toque.
 */
class TelemetryCarAppService : CarAppService() {
    override fun createHostValidator(): HostValidator = HostValidator.ALLOW_ALL_HOSTS_VALIDATOR

    override fun onCreateSession(): Session = object : Session() {
        override fun onCreateScreen(intent: Intent): Screen = TelemetryCockpitScreen(carContext)
    }
}

class TelemetryCockpitScreen(carContext: CarContext) : Screen(carContext) {
    override fun onGetTemplate(): Template {
        val st = TelemetryRepository.currentState()
        val health = TelemetryRepository.health.value

        val oilText = st.oilTempC?.let { String.format(Locale.US, "%.0f C", it) } ?: "-- C"
        val coolText = st.coolantTempC?.let { String.format(Locale.US, "%.0f C", it) } ?: "-- C"
        val scoreText = health?.let { "${it.score}/100" } ?: "--"

        val listBuilder = ItemList.Builder()
            .addItem(
                GridItem.Builder()
                    .setTitle("${st.powerCv} cv · ${st.torqueNm} Nm")
                    .setText("${st.rpm} RPM · ${st.gearLabel}")
                    .setOnClickListener { invalidate() }
                    .build()
            )
            .addItem(
                GridItem.Builder()
                    .setTitle("Oleo $oilText · Agua $coolText")
                    .setText("${st.drivingMode.label} · ${st.cockpitPhase.name}")
                    .setOnClickListener { invalidate() }
                    .build()
            )
            .addItem(
                GridItem.Builder()
                    .setTitle("Saude N20: $scoreText")
                    .setText(if (st.connected) "NBT Evo Online" else "Aguardando Carro")
                    .setOnClickListener { invalidate() }
                    .build()
            )
            .addItem(
                GridItem.Builder()
                    .setTitle("Modo: ${st.displayMode.name}")
                    .setText("Toque para alternar tela")
                    .setOnClickListener {
                        val next = when (st.displayMode) {
                            DisplayMode.COOLWALK_CARD -> DisplayMode.SPLIT_SCREEN
                            DisplayMode.SPLIT_SCREEN -> DisplayMode.HUD_PILL
                            DisplayMode.HUD_PILL -> DisplayMode.FULL_COCKPIT
                            DisplayMode.FULL_COCKPIT -> DisplayMode.IDRIVE_SPLIT
                            else -> DisplayMode.COOLWALK_CARD
                        }
                        TelemetryRepository.setDisplayMode(next)
                        invalidate()
                    }
                    .build()
            )

        return GridTemplate.Builder()
            .setTitle("///M Telemetry · BMW 320i F30 N20")
            .setHeaderAction(Action.APP_ICON)
            .setSingleList(listBuilder.build())
            .build()
    }
}
