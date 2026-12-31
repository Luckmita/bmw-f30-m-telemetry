package com.bmw.f30telemetry.diagnostics

import com.bmw.f30telemetry.model.CockpitPhase
import com.bmw.f30telemetry.model.FuelType
import com.bmw.f30telemetry.model.OilThermalState
import com.bmw.f30telemetry.model.TelemetryState

/**
 * Severidade de um alerta ou subsistema do motor BMW N20 (F30 320i M Sport).
 */
enum class HealthSeverity { OK, INFO, WARN, CRITICAL }

/**
 * Alerta preventivo gerado pelo motor de regras local (espelhado em C++ no QNX e Kotlin no S25+).
 */
data class HealthAlert(
    val id: String,
    val title: String,
    val detail: String,
    val severity: HealthSeverity
)

/**
 * Status consolidado de um dos 4 subsistemas exibidos na Pagina 3 (DIAGNOSTICO).
 */
data class SubsystemStatus(
    val name: String,
    val valueLabel: String,
    val severity: HealthSeverity
)

/**
 * Resumo persistido localmente (QNX /mnt/data/aa-logs + Room/SQLite no S25+) ao final de cada viagem.
 */
data class TripSummary(
    val tripId: Long,
    val label: String,
    val distanceKm: Float,
    val durationMin: Int,
    val avgConsKmL: Float,
    val fuelType: FuelType = FuelType.GASOLINE,
    val peakOilTempC: Int?,
    val peakCoolantTempC: Int?,
    val peakRpm: Int,
    val peakPowerCv: Int,
    val warmupSecondsTo85C: Int?,
    val coldOilHighRpmEvents: Int,
    val minRestBatteryVolts: Float?,
    val minCrankingBatteryVolts: Float? = null,
    val best0To100Sec: Float? = null,
    val best60To120Sec: Float? = null
)

/**
 * Relatorio consolidado exibido na Pagina 3 do Cockpit M Tela Cheia e no app companion S25+.
 */
data class HealthReport(
    val score: Int,
    val overallSeverity: HealthSeverity,
    val overallLabel: String,
    val subsystems: List<SubsystemStatus>,
    val alerts: List<HealthAlert>,
    val activeAlertCount: Int,
    val peakOilTempC: Int?,
    val peakCoolantTempC: Int?,
    val warmupSecondsTo85C: Int?,
    val coldOilHighRpmEvents: Int,
    val baselineConsKmL: Float?,
    val cockpitPhase: CockpitPhase,
    val recommendedRpmLimit: Int,
    val turboCooldownSec: Int,
    val best0To100Sec: Float?,
    val best60To120Sec: Float?
)

/**
 * Analisador preventivo local calibrado para a BMW 320i F30 (motor N20B20 2.0T ActiveFlex + IBS).
 *
 * Limiares reais N20 F30:
 *   - Termostatica mapeada (agua): normal 80..108 C (COMFORT/ECO roda 104..108 C), atencao 112..116 C, critico >= 118 C
 *   - Oleo N20: normal 80..118 C, atencao 122..127 C, critico >= 128 C
 *   - Bateria AGM + IBS (EfficientDynamics):
 *       * Repouso (rpm == 0 estavel >= 2 s): alerta < 12.2 V (critico < 12.0 V)
 *       * Partida / Cranking (rpm 1..450): alerta apenas se cair < 9.6 V
 *       * Em carga IBS (rpm >= 600): faixa normal 12.6..15.1 V (cruzeiro baixa pra 12.8..13.1 V)
 *   - Aquecimento: so mede partida fria real (oleo inicial < 50 C) contando tempo em movimento (> 15 km/h),
 *     alem de detectar termostatica travada aberta (agua < 82 C acima de 80 km/h)
 *   - ActiveFlex: baseline de consumo separado por combustivel (GAS / ETA)
 *   - Bonus gearhead: cronometro 0-100 / 60-120 km/h e aviso de cool-down da turbina (45 s)
 */
class N20HealthAnalyzer(
    private val coldStartOilMaxC: Int = 50,
    private val coldOilThresholdC: Int = 75,
    private val coldOilRpmLimit: Int = 3500,
    private val slowWarmupLimitSec: Int = 720,
    private val highwayThermostatMinCoolantC: Int = 82,
    private val highOilTempWarnC: Int = 122,
    private val highOilTempCritC: Int = 128,
    private val highCoolantWarnC: Int = 112,
    private val highCoolantCritC: Int = 118,
    private val minHotOilPressureBar: Float = 1.2f,
    private val tireDeltaWarnPsi: Float = 3.0f,
    private val tireDeltaCritPsi: Float = 5.0f,
    private val tireFloorWarnPsi: Float = 28.0f,
    private val restBatteryWarnV: Float = 12.2f,
    private val restBatteryCritV: Float = 12.0f,
    private val crankingBatteryCritV: Float = 9.6f,
    private val runningBatteryMinV: Float = 12.6f,
    private val runningBatteryMaxV: Float = 15.1f,
    private val consDriftWarnPct: Float = 15.0f,
    private val turboCooldownTriggerOilC: Int = 112,
    private val turboCooldownModerateOilC: Int = 103,
    private val turboCooldownTriggerBoostBar: Float = 0.9f,
    private val thermalMemoryWindowMs: Long = 180_000L
) {
    private var lastUpdateMs: Long? = null
    private var coldStartDetected: Boolean = false
    private var initialOilChecked: Boolean = false
    private var movingWarmupSec: Float = 0f
    private var warmupSecondsTo85C: Int? = null
    private var coolantReached85C: Boolean = false
    private var thermostatOpenDetected: Boolean = false

    private var coldOilHighRpmEvents: Int = 0
    private var inColdHighRpmEvent: Boolean = false
    private var peakOilTempC: Int? = null
    private var peakCoolantTempC: Int? = null

    private var zeroRpmSinceMs: Long? = null
    private var minRestBatteryVolts: Float? = null
    private var minCrankingBatteryVolts: Float? = null

    private var peakRpm: Int = 0
    private var peakPowerCv: Int = 0

    // Performance timers (0-100 and 60-120 km/h)
    private var launch0Armed: Boolean = false
    private var launch0StartMs: Long? = null
    private var best0To100Sec: Float? = null
    private var pull60StartMs: Long? = null
    private var best60To120Sec: Float? = null

    // Turbo cooldown timer (TD04L protection after recent thermal load in the last 3 minutes)
    private var requiredCooldownSec: Int = 0
    private var lastThermalLoadMs: Long? = null
    private var cooldownEndMs: Long? = null
    private var cooldownCompletedInPark: Boolean = false

    private val recentTrips = ArrayDeque<TripSummary>()

    fun resetSession() {
        lastUpdateMs = null
        coldStartDetected = false
        initialOilChecked = false
        movingWarmupSec = 0f
        warmupSecondsTo85C = null
        coolantReached85C = false
        thermostatOpenDetected = false
        coldOilHighRpmEvents = 0
        inColdHighRpmEvent = false
        peakOilTempC = null
        peakCoolantTempC = null
        zeroRpmSinceMs = null
        minRestBatteryVolts = null
        minCrankingBatteryVolts = null
        peakRpm = 0
        peakPowerCv = 0
        launch0Armed = false
        launch0StartMs = null
        best0To100Sec = null
        pull60StartMs = null
        best60To120Sec = null
        requiredCooldownSec = 0
        lastThermalLoadMs = null
        cooldownEndMs = null
        cooldownCompletedInPark = false
    }

    fun recordTripHistory(trips: List<TripSummary>, maxKeep: Int = 14) {
        recentTrips.clear()
        trips.takeLast(maxKeep).forEach { recentTrips.addLast(it) }
    }

    /**
     * Atualiza metricas da viagem atual e gera o HealthReport pronto para UI.
     */
    fun update(state: TelemetryState, timestampMs: Long = System.currentTimeMillis()): HealthReport {
        val prevMs = lastUpdateMs
        val dtSec = if (prevMs != null && timestampMs > prevMs) {
            ((timestampMs - prevMs) / 1000f).coerceAtMost(2.0f)
        } else {
            0f
        }
        lastUpdateMs = timestampMs

        // Detecta se a viagem realmente comecou fria (oleo < 50 C)
        state.oilTempC?.let { temp ->
            if (!initialOilChecked) {
                initialOilChecked = true
                coldStartDetected = temp < coldStartOilMaxC
            }
            peakOilTempC = peakOilTempC?.let { maxOf(it, temp) } ?: temp

            if (coldStartDetected && warmupSecondsTo85C == null) {
                if (temp >= 85) {
                    warmupSecondsTo85C = movingWarmupSec.toInt().coerceAtLeast(1)
                } else if (state.speedKmh > 15) {
                    movingWarmupSec += dtSec
                }
            }
        }

        state.coolantTempC?.let { cTemp ->
            peakCoolantTempC = peakCoolantTempC?.let { maxOf(it, cTemp) } ?: cTemp
            if (cTemp >= 85) coolantReached85C = true
            // Sintoma classico de termostatica travada aberta no N20: queda em velocidade de rodovia
            if (coolantReached85C && state.speedKmh >= 80 && cTemp < highwayThermostatMinCoolantC) {
                thermostatOpenDetected = true
            }
        }

        peakRpm = maxOf(peakRpm, state.rpm)
        peakPowerCv = maxOf(peakPowerCv, state.powerCv)

        // Deteccao com debounce de giro alto com oleo frio (N20 < 75 C e > 3500 RPM)
        val oilTemp = state.oilTempC
        if (oilTemp != null && oilTemp < coldOilThresholdC && state.rpm > coldOilRpmLimit) {
            if (!inColdHighRpmEvent) {
                coldOilHighRpmEvents++
                inColdHighRpmEvent = true
            }
        } else {
            inColdHighRpmEvent = false
        }

        // Bateria AGM / IBS separada em repouso vs cranking vs carga em movimento
        val batt = state.batteryVolts
        if (batt != null) {
            when {
                state.rpm == 0 -> {
                    if (zeroRpmSinceMs == null) zeroRpmSinceMs = timestampMs
                    if (timestampMs - (zeroRpmSinceMs ?: timestampMs) >= 2000L) {
                        minRestBatteryVolts = minRestBatteryVolts?.let { minOf(it, batt) } ?: batt
                    }
                }
                state.rpm in 1..450 -> {
                    zeroRpmSinceMs = null
                    minCrankingBatteryVolts = minCrankingBatteryVolts?.let { minOf(it, batt) } ?: batt
                }
                else -> {
                    zeroRpmSinceMs = null
                }
            }
        }

        // Cronometro automatico 0-100 km/h
        when {
            state.speedKmh == 0 -> {
                launch0Armed = true
                launch0StartMs = null
            }
            launch0Armed && launch0StartMs == null && state.speedKmh >= 2 -> {
                launch0StartMs = timestampMs
            }
            launch0StartMs != null && state.speedKmh >= 100 -> {
                val elapsed = (timestampMs - launch0StartMs!!) / 1000f
                if (elapsed in 3.0f..25.0f) {
                    best0To100Sec = best0To100Sec?.let { minOf(it, elapsed) } ?: elapsed
                }
                launch0Armed = false
                launch0StartMs = null
            }
        }

        // Cronometro automatico 60-120 km/h
        when {
            state.speedKmh in 50..59 -> pull60StartMs = null
            pull60StartMs == null && state.speedKmh >= 60 && state.speedKmh < 70 -> pull60StartMs = timestampMs
            pull60StartMs != null && state.speedKmh >= 120 -> {
                val elapsed = (timestampMs - pull60StartMs!!) / 1000f
                if (elapsed in 2.0f..25.0f) {
                    best60To120Sec = best60To120Sec?.let { minOf(it, elapsed) } ?: elapsed
                }
                pull60StartMs = null
            }
            state.speedKmh < 50 -> pull60StartMs = null
        }

        // Memoria de carga termica recente (ultimos 3 min) para Cool-Down inteligente em P
        if (state.speedKmh > 20) {
            val hardLoadNow = (oilTemp != null && oilTemp >= turboCooldownTriggerOilC) ||
                (state.boostBar != null && state.boostBar >= turboCooldownTriggerBoostBar)
            val moderateLoadNow = oilTemp != null && oilTemp in turboCooldownModerateOilC..(turboCooldownTriggerOilC - 1)
            when {
                hardLoadNow -> {
                    requiredCooldownSec = 60
                    lastThermalLoadMs = timestampMs
                }
                moderateLoadNow -> {
                    requiredCooldownSec = maxOf(requiredCooldownSec, 30)
                    lastThermalLoadMs = timestampMs
                }
            }
        }
        val lastLoad = lastThermalLoadMs
        if (lastLoad != null && timestampMs - lastLoad > thermalMemoryWindowMs && (oilTemp == null || oilTemp <= 102)) {
            requiredCooldownSec = 0
            lastThermalLoadMs = null
        }

        val recommendedRpmLimit = when {
            oilTemp != null && oilTemp < 55 -> 3000
            oilTemp != null && oilTemp < coldOilThresholdC -> 3500
            else -> 7000
        }

        // Prioridade absoluta: Re (R) nunca fica atras de overlay termico
        var cooldownSec = 0
        val phase: CockpitPhase
        if (state.gearLabel == "R") {
            cooldownEndMs = null
            cooldownCompletedInPark = false
            phase = CockpitPhase.ACTIVE
        } else {
            if (state.gearLabel != "P") {
                cooldownEndMs = null
                cooldownCompletedInPark = false
            }

            val inParkRunning = state.gearLabel == "P" && state.speedKmh == 0 && state.rpm > 400
            phase = when {
                inParkRunning && requiredCooldownSec > 0 -> {
                    val end = cooldownEndMs ?: (timestampMs + requiredCooldownSec * 1000L).also { cooldownEndMs = it }
                    val rem = ((end - timestampMs) / 1000L).toInt().coerceAtLeast(0)
                    if (rem == 0) {
                        cooldownEndMs = null
                        requiredCooldownSec = 0
                        lastThermalLoadMs = null
                        cooldownCompletedInPark = true
                        CockpitPhase.READY_OFF
                    } else {
                        cooldownSec = rem
                        CockpitPhase.COOLDOWN
                    }
                }
                inParkRunning && cooldownCompletedInPark -> CockpitPhase.READY_OFF
                oilTemp != null && oilTemp < coldOilThresholdC -> CockpitPhase.WARMUP
                else -> CockpitPhase.ACTIVE
            }
        }

        return buildReport(state, cooldownSec, phase, recommendedRpmLimit)
    }

    /**
     * Consolida os dados atuais em um HealthReport (score 0..100, subsistemas e alertas).
     */
    fun buildReport(
        state: TelemetryState,
        cooldownSec: Int = 0,
        cockpitPhase: CockpitPhase = CockpitPhase.ACTIVE,
        recommendedRpmLimit: Int = 7000
    ): HealthReport {
        val alerts = mutableListOf<HealthAlert>()
        var penalty = 0

        // 1. Termico N20 (aquecimento frio em movimento, termostatica aberta, picos reais N20)
        var thermalSeverity = HealthSeverity.OK
        val oil = state.oilTempC
        val coolant = state.coolantTempC

        val warmup = warmupSecondsTo85C
        if (coldStartDetected && warmup != null && warmup > slowWarmupLimitSec) {
            penalty += 10
            thermalSeverity = maxSeverity(thermalSeverity, HealthSeverity.WARN)
            alerts += HealthAlert(
                id = "slow_warmup",
                title = "Aquecimento Lento (Em Movimento)",
                detail = "Levou ${formatDuration(warmup)} rodando até 85°C — avaliar válvula termostática N20",
                severity = HealthSeverity.WARN
            )
        }

        if (thermostatOpenDetected) {
            penalty += 12
            thermalSeverity = maxSeverity(thermalSeverity, HealthSeverity.WARN)
            alerts += HealthAlert(
                id = "thermostat_open",
                title = "Termostática Possivelmente Aberta",
                detail = "Água caiu abaixo de ${highwayThermostatMinCoolantC}°C acima de 80 km/h",
                severity = HealthSeverity.WARN
            )
        }

        if (coldOilHighRpmEvents > 0) {
            penalty += minOf(16, coldOilHighRpmEvents * 6)
            thermalSeverity = maxSeverity(thermalSeverity, HealthSeverity.WARN)
            alerts += HealthAlert(
                id = "cold_oil_rpm",
                title = "Giro Alto com Óleo Frio",
                detail = "$coldOilHighRpmEvents pico(s) > $coldOilRpmLimit RPM com óleo < ${coldOilThresholdC}°C",
                severity = HealthSeverity.WARN
            )
        }

        when {
            state.oilThermalState == OilThermalState.HOT || (oil != null && oil >= highOilTempCritC) -> {
                penalty += 22
                thermalSeverity = HealthSeverity.CRITICAL
                alerts += HealthAlert(
                    id = "oil_overheat",
                    title = "Temperatura de Óleo Crítica",
                    detail = "Óleo N20 em ${oil}°C — reduzir carga e arrefecer imediatamente",
                    severity = HealthSeverity.CRITICAL
                )
            }
            state.oilThermalState == OilThermalState.ELEVATED || (oil != null && oil >= highOilTempWarnC) -> {
                penalty += 8
                thermalSeverity = maxSeverity(thermalSeverity, HealthSeverity.WARN)
                alerts += HealthAlert(
                    id = "oil_elevated",
                    title = "Carga Térmica Elevada",
                    detail = "Óleo N20 em ${oil}°C — faixa de atenção (122–127°C)",
                    severity = HealthSeverity.WARN
                )
            }
        }

        when {
            coolant != null && coolant >= highCoolantCritC -> {
                penalty += 25
                thermalSeverity = HealthSeverity.CRITICAL
                alerts += HealthAlert(
                    id = "coolant_high",
                    title = "Água / Arrefecimento Crítico",
                    detail = "Líquido em ${coolant}°C (limite ${highCoolantCritC}°C) — avaliar bomba d'água elétrica N20",
                    severity = HealthSeverity.CRITICAL
                )
            }
            coolant != null && coolant >= highCoolantWarnC -> {
                penalty += 8
                thermalSeverity = maxSeverity(thermalSeverity, HealthSeverity.WARN)
                alerts += HealthAlert(
                    id = "coolant_warn",
                    title = "Água Acima do Normal",
                    detail = "Líquido em ${coolant}°C (normal N20: 80–108°C em COMFORT / 88–95°C em SPORT)",
                    severity = HealthSeverity.WARN
                )
            }
        }

        if (cooldownSec > 0) {
            alerts += HealthAlert(
                id = "turbo_cooldown",
                title = "COOL-DOWN DA TURBINA (${cooldownSec}s)",
                detail = "Aguarde em marcha lenta após puxada forte para proteger a turbina",
                severity = HealthSeverity.INFO
            )
        }

        // 2. Eletrica AGM / IBS (EfficientDynamics)
        var electricalSeverity = HealthSeverity.OK
        val restBatt = minRestBatteryVolts
        val crankBatt = minCrankingBatteryVolts
        val runBatt = if (state.rpm >= 600) state.batteryVolts else null

        if (restBatt != null) {
            when {
                restBatt < restBatteryCritV -> {
                    penalty += 18
                    electricalSeverity = HealthSeverity.CRITICAL
                    alerts += HealthAlert(
                        id = "batt_rest_crit",
                        title = "Bateria AGM Baixa (Repouso)",
                        detail = "%.1fV em repouso estável — avaliar carga, IBS ou fim de vida".format(restBatt),
                        severity = HealthSeverity.CRITICAL
                    )
                }
                restBatt < restBatteryWarnV -> {
                    penalty += 8
                    electricalSeverity = maxSeverity(electricalSeverity, HealthSeverity.WARN)
                    alerts += HealthAlert(
                        id = "batt_rest_warn",
                        title = "Bateria AGM em Atenção",
                        detail = "%.1fV em repouso — monitorar partidas frias".format(restBatt),
                        severity = HealthSeverity.WARN
                    )
                }
            }
        }
        if (crankBatt != null && crankBatt < crankingBatteryCritV) {
            penalty += 16
            electricalSeverity = HealthSeverity.CRITICAL
            alerts += HealthAlert(
                id = "batt_crank_low",
                title = "Queda Severa na Partida (Cranking)",
                detail = "Caiu para %.1fV na partida (mínimo saudável %.1fV)".format(crankBatt, crankingBatteryCritV),
                severity = HealthSeverity.CRITICAL
            )
        }
        if (runBatt != null && (runBatt < runningBatteryMinV || runBatt > runningBatteryMaxV)) {
            penalty += 12
            electricalSeverity = maxSeverity(electricalSeverity, HealthSeverity.WARN)
            alerts += HealthAlert(
                id = "batt_charge_range",
                title = "Alternador / IBS Fora da Faixa",
                detail = "%.1fV com motor ligado (esperado IBS %.1f–%.1fV)".format(runBatt, runningBatteryMinV, runningBatteryMaxV),
                severity = HealthSeverity.WARN
            )
        }

        // 3. Pneus & Chassi (RDC S2VB ou RPA ABS)
        var tireSeverity = HealthSeverity.OK
        var tireLabel = "OK"
        if (state.tpmsRdcAvailable) {
            val validPsi = state.tirePsi.mapIndexedNotNull { idx, psi -> psi?.let { idx to it } }
            if (validPsi.isNotEmpty()) {
                val minEntry = validPsi.minByOrNull { it.second }!!
                val maxEntry = validPsi.maxByOrNull { it.second }!!
                val delta = maxEntry.second - minEntry.second
                val wheelName = listOf("DE", "DD", "TE", "TD").getOrElse(minEntry.first) { "--" }

                when {
                    delta >= tireDeltaCritPsi || minEntry.second < tireFloorWarnPsi -> {
                        penalty += 12
                        tireSeverity = HealthSeverity.WARN
                        tireLabel = "$wheelName %.1f psi".format(minEntry.second)
                        alerts += HealthAlert(
                            id = "tire_low_rdc",
                            title = "Pneu $wheelName Abaixo do Ideal",
                            detail = "%.1f psi (-%.1f psi vs maior) · verificar calibragem/furo".format(minEntry.second, delta),
                            severity = HealthSeverity.WARN
                        )
                    }
                    delta >= tireDeltaWarnPsi -> {
                        penalty += 5
                        tireSeverity = HealthSeverity.WARN
                        tireLabel = "Δ %.1f psi".format(delta)
                        alerts += HealthAlert(
                            id = "tire_delta_rdc",
                            title = "Diferença de Pressão RDC",
                            detail = "Variação de %.1f psi entre pneus ($wheelName mais baixo)".format(delta),
                            severity = HealthSeverity.WARN
                        )
                    }
                    else -> {
                        tireLabel = "OK · RDC"
                    }
                }
            } else {
                tireLabel = "RDC --"
            }
        } else if (state.rpaAvailable) {
            val badIdx = state.tireOk.indexOfFirst { !it }
            if (badIdx >= 0) {
                val wheelName = listOf("DE", "DD", "TE", "TD").getOrElse(badIdx) { "--" }
                penalty += 14
                tireSeverity = HealthSeverity.CRITICAL
                tireLabel = "ALERTA $wheelName"
                alerts += HealthAlert(
                    id = "tire_rpa_alert",
                    title = "Alerta RPA (ABS) — Pneu $wheelName",
                    detail = "Diferença de rotação detectada · calibrar e resetar no iDrive",
                    severity = HealthSeverity.CRITICAL
                )
            } else {
                tireLabel = "OK · RPA"
            }
        } else {
            tireLabel = "SEM LEIT."
        }

        // 4. DME / Pressao de oleo quente & desvio de consumo separado por combustivel (ActiveFlex)
        var dmeSeverity = HealthSeverity.OK
        val oilP = state.oilPressureBar
        if (oil != null && oil >= 80 && state.rpm >= 1000 && oilP != null && oilP < minHotOilPressureBar) {
            penalty += 30
            dmeSeverity = HealthSeverity.CRITICAL
            alerts += HealthAlert(
                id = "oil_press_low",
                title = "Pressão de Óleo Baixa (Quente)",
                detail = "%.1f bar a %d RPM — parar e inspecionar imediatamente".format(oilP, state.rpm),
                severity = HealthSeverity.CRITICAL
            )
        }

        val matchingFuelTrips = recentTrips.filter {
            it.fuelType == state.fuelType && it.avgConsKmL > 1.0f
        }
        val baselineCons = matchingFuelTrips
            .map { it.avgConsKmL }
            .takeIf { it.size >= 3 }
            ?.average()
            ?.toFloat()
        if (baselineCons != null && state.avgConsKmL > 1.0f) {
            val dropPct = ((baselineCons - state.avgConsKmL) / baselineCons) * 100f
            if (dropPct >= consDriftWarnPct) {
                penalty += 6
                dmeSeverity = maxSeverity(dmeSeverity, HealthSeverity.INFO)
                alerts += HealthAlert(
                    id = "cons_drift",
                    title = "Consumo Acima da Média (${state.fuelType.label})",
                    detail = "%.1f km/L (média %.1f km/L em ${state.fuelType.label}, %.0f%% pior)".format(state.avgConsKmL, baselineCons, dropPct),
                    severity = HealthSeverity.INFO
                )
            }
        }

        val activeAlertCount = alerts.count { it.severity != HealthSeverity.OK && it.severity != HealthSeverity.INFO }

        if (alerts.isEmpty()) {
            val warmupText = if (coldStartDetected) {
                warmup?.let { "Aqueceu até 85°C em ${formatDuration(it)} rodando (normal N20)" }
                    ?: "Partida fria detectada — monitorando curva até 85°C"
            } else {
                "Partida com motor morno/quente — sem falso alerta de termostática"
            }
            alerts += HealthAlert("ok_thermo", "Termostática OK", warmupText, HealthSeverity.OK)
            alerts += HealthAlert("ok_cold", "Proteção Óleo Frio", "0 acelerações > $coldOilRpmLimit RPM abaixo de ${coldOilThresholdC}°C", HealthSeverity.OK)
            val battText = state.batteryVolts?.let { "%.1fV (faixa IBS %.1f–%.1fV)".format(it, runningBatteryMinV, runningBatteryMaxV) } ?: "Sem leitura de tensão"
            alerts += HealthAlert("ok_batt", "Bateria AGM / IBS Estável", battText, HealthSeverity.OK)
            alerts += HealthAlert("ok_dme", "Pressões & Saúde DME", "Faixa nominal N20 (${state.fuelType.label})", HealthSeverity.OK)
        }

        val score = (100 - penalty).coerceIn(0, 100)
        val overallSeverity = when {
            alerts.any { it.severity == HealthSeverity.CRITICAL } || score < 60 -> HealthSeverity.CRITICAL
            activeAlertCount > 0 || score < 85 -> HealthSeverity.WARN
            else -> HealthSeverity.OK
        }
        val overallLabel = when (overallSeverity) {
            HealthSeverity.OK, HealthSeverity.INFO -> "SAUDÁVEL"
            HealthSeverity.WARN -> "ATENÇÃO"
            HealthSeverity.CRITICAL -> "CRÍTICO"
        }

        val thermalValue = oil?.let { if (thermalSeverity == HealthSeverity.OK) "OK · ${it}°C" else "ALERTA · ${it}°C" } ?: "--°C"
        val electricalValue = state.batteryVolts?.let { "%.1fV".format(it) } ?: "--V"
        val dmeValue = if (dmeSeverity == HealthSeverity.OK) "OK · NOMINAL" else "VERIFICAR"

        val subsystems = listOf(
            SubsystemStatus("Térmico N20", thermalValue, thermalSeverity),
            SubsystemStatus("Elétrica AGM", electricalValue, electricalSeverity),
            SubsystemStatus("Pneus & Chassi", tireLabel, tireSeverity),
            SubsystemStatus("DME / Pressões", dmeValue, dmeSeverity)
        )

        return HealthReport(
            score = score,
            overallSeverity = overallSeverity,
            overallLabel = overallLabel,
            subsystems = subsystems,
            alerts = alerts.sortedByDescending { it.severity.ordinal },
            activeAlertCount = activeAlertCount,
            peakOilTempC = peakOilTempC,
            peakCoolantTempC = peakCoolantTempC,
            warmupSecondsTo85C = warmupSecondsTo85C,
            coldOilHighRpmEvents = coldOilHighRpmEvents,
            baselineConsKmL = baselineCons,
            cockpitPhase = cockpitPhase,
            recommendedRpmLimit = recommendedRpmLimit,
            turboCooldownSec = cooldownSec,
            best0To100Sec = best0To100Sec,
            best60To120Sec = best60To120Sec
        )
    }

    fun closeCurrentTrip(
        tripId: Long,
        label: String,
        distanceKm: Float,
        durationMin: Int,
        avgConsKmL: Float,
        fuelType: FuelType = FuelType.GASOLINE
    ): TripSummary {
        val summary = TripSummary(
            tripId = tripId,
            label = label,
            distanceKm = distanceKm,
            durationMin = durationMin,
            avgConsKmL = avgConsKmL,
            fuelType = fuelType,
            peakOilTempC = peakOilTempC,
            peakCoolantTempC = peakCoolantTempC,
            peakRpm = peakRpm,
            peakPowerCv = peakPowerCv,
            warmupSecondsTo85C = warmupSecondsTo85C,
            coldOilHighRpmEvents = coldOilHighRpmEvents,
            minRestBatteryVolts = minRestBatteryVolts,
            minCrankingBatteryVolts = minCrankingBatteryVolts,
            best0To100Sec = best0To100Sec,
            best60To120Sec = best60To120Sec
        )
        recentTrips.addLast(summary)
        while (recentTrips.size > 14) recentTrips.removeFirst()
        return summary
    }

    fun getRecentTrips(): List<TripSummary> = recentTrips.toList()

    private fun maxSeverity(a: HealthSeverity, b: HealthSeverity): HealthSeverity =
        if (a.ordinal >= b.ordinal) a else b

    private fun formatDuration(totalSec: Int): String {
        val m = totalSec / 60
        val s = totalSec % 60
        return if (m > 0) "${m}m%02ds".format(s) else "${s}s"
    }
}
