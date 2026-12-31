package com.bmw.f30telemetry.export

import com.bmw.f30telemetry.model.TelemetryState
import java.util.Locale

/**
 * Amostra estendida opcional da DME N20 (MEVD17.2.9) lida no Samsung S25+ via OBD2 BLE/ENET.
 * Fundida com os dados nativos do nbt-aad (QNX) no mesmo arquivo .csv para analise no PC (Excel / Datazap.me).
 */
data class DmeExtendedSample(
    val ignCorrCyl1Deg: Float? = null,
    val ignCorrCyl2Deg: Float? = null,
    val ignCorrCyl3Deg: Float? = null,
    val ignCorrCyl4Deg: Float? = null,
    val ignTimingDeg: Float? = null,
    val afrLambda: Float? = null,
    val stftPct: Float? = null,
    val ltftPct: Float? = null,
    val boostTargetBar: Float? = null,
    val wgdcPct: Float? = null,
    val iatC: Float? = null,
    val hpfpTargetBar: Float? = null,
    val misfireCyl1: Int? = null,
    val misfireCyl2: Int? = null,
    val misfireCyl3: Int? = null,
    val misfireCyl4: Int? = null,
    val pedalPct: Float? = null,
    val throttlePct: Float? = null,
    val loadActualPct: Float? = null,
    val dtcCount: Int? = null
)

/**
 * Linha unificada de log (IHM QNX nativa + IMU S25+ + DME estendida opcional).
 */
data class MergedLogRow(
    val timestampMs: Long,
    val tripId: String,
    val state: TelemetryState,
    val dme: DmeExtendedSample? = null,
    val healthScore: Int? = null
)

/**
 * Resumo da analise de correcao de ignicao por cilindro (detonacao / combustivel / bobinas / velas).
 */
data class CylinderCorrectionSummary(
    val minCylDeg: List<Float>,
    val worstCylinder: Int?,
    val worstPullDeg: Float,
    val knockWarning: Boolean,
    val summaryText: String
)

/**
 * Exportador CSV compativel com Excel e Datazap.me (separador virgula, decimal ponto Locale.US).
 *
 * Agrupa:
 *   - Grupo A: 100% nativo da IHM QNX (sem celular e sem OBD2)
 *   - Grupo B: Bonus S25+ IMU (forca G lateral e longitudinal)
 *   - Grupo C: Datalog profundo DME N20 MEVD17.2.9 (OBD2 BLE/ENET opcional no S25+)
 */
object TelemetryCsvExporter {

    const val CSV_HEADER =
        "timestamp_ms,trip_id,fuel_type,drive_mode,dsc_mode,rpm,speed_kmh,gear,power_cv,torque_nm," +
        "oil_temp_c,coolant_temp_c,outside_temp_c,avg_cons_kml,fuel_l,range_km,battery_v," +
        "tire_fl_psi,tire_fr_psi,tire_rl_psi,tire_rr_psi," +
        "tire_fl_c,tire_fr_c,tire_rl_c,tire_rr_c,health_score," +
        "g_lat,g_lon," +
        "ign_corr_cyl1_deg,ign_corr_cyl2_deg,ign_corr_cyl3_deg,ign_corr_cyl4_deg,ign_timing_deg," +
        "afr_lambda,stft_pct,ltft_pct," +
        "boost_target_bar,boost_actual_bar,wgdc_pct,iat_c,iat_delta_c," +
        "hpfp_target_bar,hpfp_actual_bar,oil_press_bar," +
        "misfire_cyl1,misfire_cyl2,misfire_cyl3,misfire_cyl4," +
        "pedal_pct,throttle_pct,load_actual_pct,dtc_count"

    fun formatRow(row: MergedLogRow): String {
        val s = row.state
        val d = row.dme
        val flPsi = s.tirePsi.getOrNull(0)
        val frPsi = s.tirePsi.getOrNull(1)
        val rlPsi = s.tirePsi.getOrNull(2)
        val rrPsi = s.tirePsi.getOrNull(3)
        val flC = s.tireTempC.getOrNull(0)
        val frC = s.tireTempC.getOrNull(1)
        val rlC = s.tireTempC.getOrNull(2)
        val rrC = s.tireTempC.getOrNull(3)
        val iatDeltaC = if (d?.iatC != null && s.outsideTempC != null) d.iatC - s.outsideTempC else null

        return listOf(
            row.timestampMs.toString(),
            escapeCsv(row.tripId),
            escapeCsv(s.fuelType.label),
            escapeCsv(s.drivingMode.name),
            s.dscMode.toString(),
            s.rpm.toString(),
            s.speedKmh.toString(),
            escapeCsv(s.gearLabel),
            s.powerCv.toString(),
            s.torqueNm.toString(),
            optInt(s.oilTempC),
            optInt(s.coolantTempC),
            optInt(s.outsideTempC),
            fmt(s.avgConsKmL, 1),
            optInt(s.fuelLiters),
            optInt(s.rangeKm),
            optFmt(s.batteryVolts, 2),
            optFmt(flPsi, 1),
            optFmt(frPsi, 1),
            optFmt(rlPsi, 1),
            optFmt(rrPsi, 1),
            optInt(flC),
            optInt(frC),
            optInt(rlC),
            optInt(rrC),
            optInt(row.healthScore),
            optFmt(s.gLat, 2),
            optFmt(s.gLon, 2),
            optFmt(d?.ignCorrCyl1Deg, 2),
            optFmt(d?.ignCorrCyl2Deg, 2),
            optFmt(d?.ignCorrCyl3Deg, 2),
            optFmt(d?.ignCorrCyl4Deg, 2),
            optFmt(d?.ignTimingDeg, 2),
            optFmt(d?.afrLambda, 3),
            optFmt(d?.stftPct, 1),
            optFmt(d?.ltftPct, 1),
            optFmt(d?.boostTargetBar, 2),
            optFmt(s.boostBar, 2),
            optFmt(d?.wgdcPct, 1),
            optFmt(d?.iatC, 1),
            optFmt(iatDeltaC, 1),
            optFmt(d?.hpfpTargetBar, 1),
            optInt(s.railPressureBar),
            optFmt(s.oilPressureBar, 2),
            optInt(d?.misfireCyl1),
            optInt(d?.misfireCyl2),
            optInt(d?.misfireCyl3),
            optInt(d?.misfireCyl4),
            optFmt(d?.pedalPct, 1),
            optFmt(d?.throttlePct, 1),
            optFmt(d?.loadActualPct, 1),
            optInt(d?.dtcCount)
        ).joinToString(",")
    }

    fun exportCsv(rows: List<MergedLogRow>): String {
        val sb = StringBuilder(CSV_HEADER.length + rows.size * 180 + 2)
        sb.append(CSV_HEADER).append('\n')
        for (row in rows) {
            sb.append(formatRow(row)).append('\n')
        }
        return sb.toString()
    }

    /**
     * Avalia o pior atraso (pull) de ponto de ignicao em cada cilindro do N20 ao longo do log.
     * Valores mais negativos que warnThresholdDeg (padrao -3.0 graus) sinalizam atencao
     * (combustivel adulterado, vela/bobina cansada ou detonacao).
     */
    fun analyzeCylinderCorrections(
        rows: List<MergedLogRow>,
        warnThresholdDeg: Float = -3.0f
    ): CylinderCorrectionSummary {
        val mins = mutableListOf(0.0f, 0.0f, 0.0f, 0.0f)
        var hasAnySample = false

        for (row in rows) {
            val d = row.dme ?: continue
            val values = listOf(d.ignCorrCyl1Deg, d.ignCorrCyl2Deg, d.ignCorrCyl3Deg, d.ignCorrCyl4Deg)
            for (i in 0..3) {
                val v = values[i] ?: continue
                hasAnySample = true
                if (v < mins[i]) {
                    mins[i] = v
                }
            }
        }

        if (!hasAnySample) {
            return CylinderCorrectionSummary(
                minCylDeg = mins,
                worstCylinder = null,
                worstPullDeg = 0.0f,
                knockWarning = false,
                summaryText = "Sem amostras DME (conecte OBD2 BLE/ENET para correção por cilindro)"
            )
        }

        var worstIdx = 0
        for (i in 1..3) {
            if (mins[i] < mins[worstIdx]) {
                worstIdx = i
            }
        }
        val worstPull = mins[worstIdx]
        val worstCyl = worstIdx + 1
        val warning = worstPull <= warnThresholdDeg
        val summary = if (warning) {
            String.format(
                Locale.US,
                "ATENÇÃO: Cilindro %d puxou %.1f° (limite %.1f°) — checar combustível, vela ou bobina",
                worstCyl,
                worstPull,
                warnThresholdDeg
            )
        } else {
            String.format(
                Locale.US,
                "OK: Pior correção no cilindro %d (%.1f° — dentro da faixa segura)",
                worstCyl,
                worstPull
            )
        }

        return CylinderCorrectionSummary(
            minCylDeg = mins,
            worstCylinder = worstCyl,
            worstPullDeg = worstPull,
            knockWarning = warning,
            summaryText = summary
        )
    }

    private fun fmt(v: Float, decimals: Int): String =
        String.format(Locale.US, "%.${decimals}f", v)

    private fun optFmt(v: Float?, decimals: Int): String =
        if (v == null) "" else fmt(v, decimals)

    private fun optInt(v: Int?): String = v?.toString() ?: ""

    private fun escapeCsv(raw: String): String =
        if (raw.contains(',') || raw.contains('"') || raw.contains('\n')) {
            "\"" + raw.replace("\"", "\"\"") + "\""
        } else {
            raw
        }
}
