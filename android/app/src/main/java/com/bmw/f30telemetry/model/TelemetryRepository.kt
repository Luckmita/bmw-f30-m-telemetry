package com.bmw.f30telemetry.model

import com.bmw.f30telemetry.diagnostics.N20HealthAnalyzer
import com.bmw.f30telemetry.diagnostics.N20HealthReport
import com.bmw.f30telemetry.export.MergedLogRow
import com.bmw.f30telemetry.net.UdpTelemetryBridge
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import java.util.ArrayDeque

/**
 * Estado compartilhado em memoria entre TelemetryBridgeService (UDP),
 * TelemetryMediaService (Card Coolwalk), TelemetryCarAppService (Android Auto IOT) e MainActivity.
 */
object TelemetryRepository {
    private const val MAX_LOG_ROWS = 3600 // ~1h @ 1 Hz

    private val _state = MutableStateFlow(TelemetryState())
    val state: StateFlow<TelemetryState> = _state.asStateFlow()

    private val _health = MutableStateFlow<N20HealthReport?>(null)
    val health: StateFlow<N20HealthReport?> = _health.asStateFlow()

    private val analyzer = N20HealthAnalyzer()
    private val logLock = Any()
    private val logBuffer = ArrayDeque<MergedLogRow>(MAX_LOG_ROWS)
    private var lastLogMs = 0L
    private var tripId: String = "f30-n20-${System.currentTimeMillis() / 1000L}"

    @Volatile
    var activeBridge: UdpTelemetryBridge? = null

    fun currentState(): TelemetryState = _state.value

    fun updateState(newState: TelemetryState) {
        val report = analyzer.evaluate(newState)
        val enriched = newState.copy(cockpitPhase = report.cockpitPhase)
        _state.value = enriched
        _health.value = report

        val now = System.currentTimeMillis()
        if (now - lastLogMs >= 1000L) {
            lastLogMs = now
            synchronized(logLock) {
                if (logBuffer.size >= MAX_LOG_ROWS) logBuffer.removeFirst()
                logBuffer.addLast(
                    MergedLogRow(
                        timestampMs = now,
                        tripId = tripId,
                        state = enriched,
                        dme = null,
                        healthScore = report.score
                    )
                )
            }
        }
    }

    fun setFuelType(fuelType: FuelType) {
        _state.value = _state.value.copy(fuelType = fuelType)
    }

    fun setDisplayMode(mode: DisplayMode) {
        _state.value = _state.value.copy(displayMode = mode)
        activeBridge?.sendDisplayMode(mode)
    }

    fun setCockpitFocus(focused: Boolean) {
        activeBridge?.sendCockpitFocus(focused)
    }

    fun snapshotLogs(): List<MergedLogRow> = synchronized(logLock) {
        logBuffer.toList()
    }

    fun resetTrip() {
        synchronized(logLock) {
            logBuffer.clear()
            tripId = "f30-n20-${System.currentTimeMillis() / 1000L}"
        }
    }
}
