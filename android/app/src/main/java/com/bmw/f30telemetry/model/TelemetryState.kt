package com.bmw.f30telemetry.model

/**
 * Perfis de escala para o motor BMW N20 (N20B20 2.0T ActiveFlex - 320i F30).
 * Define o valor 100% das barras Branco Gelo -> M Tricolore.
 */
enum class EngineProfile(
    val displayName: String,
    val maxPowerCv: Int,
    val maxTorqueNm: Int,
    val maxBoostBar: Float
) {
    STOCK("Stock N20 (184 cv / 270 Nm)", 184, 270, 1.25f),
    STAGE1("Stage 1 (260 cv / 400 Nm)", 260, 400, 1.55f),
    STAGE2("Stage 2 (300 cv / 450 Nm)", 300, 450, 1.75f),
    CUSTOM("Custom", 220, 350, 1.50f)
}

/**
 * Modos de exibicao na tela 8.8" (1280x480) da NBT Evo ID6.
 * Espelha enum TelemetryDisplayMode em milestone-7/src/car/telemetry_protocol.hpp.
 */
enum class DisplayMode(val code: Int, val label: String) {
    OFF(0, "Tela Cheia Normal"),
    COOLWALK_CARD(1, "Card Coolwalk"),
    SPLIT_SCREEN(2, "Split-Screen M (244x480)"),
    HUD_PILL(3, "Pilula HUD"),
    FULL_COCKPIT(4, "Cockpit M Tela Cheia (1280x480 / 1208x480)"),
    IDRIVE_SPLIT(5, "Janela Lateral iDrive (444x426)");

    companion object {
        fun fromCode(code: Int): DisplayMode =
            values().firstOrNull { it.code == code } ?: SPLIT_SCREEN
    }
}

/**
 * Tipo de combustivel para baseline separado de consumo (BMW 320i N20 ActiveFlex).
 * Espelha enum TelemetryFuelType em telemetry_protocol.hpp.
 */
enum class FuelType(val code: Int, val label: String) {
    FLEX_AUTO(0, "FLEX"),
    GASOLINE(1, "GAS"),
    ETHANOL(2, "ETA");

    companion object {
        fun fromCode(code: Int): FuelType =
            values().firstOrNull { it.code == code } ?: GASOLINE
    }
}

enum class OilThermalState { COLD, WARMING, IDEAL, ELEVATED, HOT, UNKNOWN }

/**
 * Fase automatica do cockpit termico do motor N20:
 *   - WARMUP: oleo < 75 C ao ligar frio -> prioriza oleo, agua e limite dinamico de RPM
 *   - ACTIVE: operacao normal (Potencia & Torque)
 *   - COOLDOWN: carro em P apos carga termica recente -> contagem regressiva (30s / 60s)
 *   - READY_OFF: cool-down concluido -> "OK PARA DESLIGAR O MOTOR"
 */
enum class CockpitPhase { WARMUP, ACTIVE, COOLDOWN, READY_OFF }

/**
 * Modo de conducao da BMW F30 (espelha TelemetryDriveMode em telemetry_protocol.hpp).
 */
enum class DrivingMode(val code: Int, val label: String) {
    UNKNOWN(0, "--"),
    COMFORT(1, "COMFORT"),
    ECO_PRO(2, "ECO PRO"),
    SPORT(3, "SPORT"),
    SPORT_PLUS(4, "SPORT+ DSC"),
    DSC_OFF(5, "DSC OFF");

    companion object {
        fun fromCode(code: Int): DrivingMode =
            values().firstOrNull { it.code == code } ?: UNKNOWN
    }
}

/**
 * Snapshot de telemetria recebido do daemon nbt-aad via UDP 52780 (68 bytes, v3).
 * Limiares termicos reais do motor BMW N20: ideal 80..118 C, atencao 119..127 C, alerta >= 128 C.
 */
data class TelemetryState(
    val connected: Boolean = false,
    val displayMode: DisplayMode = DisplayMode.SPLIT_SCREEN,
    val fuelType: FuelType = FuelType.GASOLINE,
    val cockpitFocused: Boolean = false,
    val nightMode: Boolean = false,
    val cockpitPhase: CockpitPhase = CockpitPhase.ACTIVE,
    val recommendedRpmLimit: Int = 7000,
    val turboCooldownSec: Int = 0,
    val powerCv: Int = 0,
    val torqueNm: Int = 0,
    val peakPowerCv: Int = 0,
    val peakTorqueNm: Int = 0,
    val avgConsKmL: Float = 0.0f,
    val oilTempC: Int? = null,
    val oilPressureBar: Float? = null,
    val railPressureBar: Int? = null,
    val gLat: Float? = null,
    val gLon: Float? = null,
    val coolantTempC: Int? = null,
    val outsideTempC: Int? = null,
    val speedKmh: Int = 0,
    val rpm: Int = 0,
    val peakRpm: Int = 0,
    val boostBar: Float? = null,
    val peakBoostBar: Float = 0.0f,
    val gearLabel: String = "--",
    val dscMode: Int = 0,
    val fuelLiters: Int? = null,
    val rangeKm: Int? = null,
    val batteryVolts: Float? = null,
    val tpmsRdcAvailable: Boolean = false,
    val rpaAvailable: Boolean = false,
    val tirePsi: List<Float?> = listOf(null, null, null, null), // FL, FR, RL, RR
    val tireTempC: List<Int?> = listOf(null, null, null, null), // FL, FR, RL, RR
    val tireOk: List<Boolean> = listOf(true, true, true, true),
    val best0To100Sec: Float? = null,
    val best60To120Sec: Float? = null,
    val seq: Int = 0,
    val profile: EngineProfile = EngineProfile.STOCK,
    val drivingMode: DrivingMode = DrivingMode.SPORT
) {
    val oilThermalState: OilThermalState
        get() = when {
            oilTempC == null -> OilThermalState.UNKNOWN
            oilTempC < 75 -> OilThermalState.COLD
            oilTempC < 80 -> OilThermalState.WARMING
            oilTempC <= 118 -> OilThermalState.IDEAL
            oilTempC <= 127 -> OilThermalState.ELEVATED
            else -> OilThermalState.HOT
        }

    val powerFraction: Float
        get() = (powerCv.toFloat() / profile.maxPowerCv.coerceAtLeast(1)).coerceIn(0f, 1f)

    val torqueFraction: Float
        get() = (torqueNm.toFloat() / profile.maxTorqueNm.coerceAtLeast(1)).coerceIn(0f, 1f)
}
