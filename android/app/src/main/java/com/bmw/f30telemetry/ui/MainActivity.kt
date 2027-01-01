package com.bmw.f30telemetry.ui

import android.content.Intent
import android.graphics.Color
import android.os.Bundle
import android.view.Gravity
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.content.FileProvider
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import com.bmw.f30telemetry.export.TelemetryCsvExporter
import com.bmw.f30telemetry.model.DisplayMode
import com.bmw.f30telemetry.model.FuelType
import com.bmw.f30telemetry.model.TelemetryRepository
import com.bmw.f30telemetry.net.TelemetryBridgeService
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import java.io.File
import java.util.Locale

/**
 * Painel de controle no Samsung S25+:
 *   - Conectar a BMW NBT Evo (UDP :52780) ou iniciar Simulacao N20
 *   - Selecionar combustivel ActiveFlex (Flex / Gasolina / Etanol)
 *   - Alternar modo de exibicao na IHM (Coolwalk, Split-Screen, HUD, Tela Cheia, iDrive Split)
 *   - Exportar log .csv de 52 colunas para Excel / Datazap.me via FileProvider
 */
class MainActivity : AppCompatActivity() {

    private val uiScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private lateinit var tvStatus: TextView
    private lateinit var tvLive: TextView
    private lateinit var tvHealth: TextView
    private var curPage = 0
    private var curPhasePreview = 0

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.parseColor("#0B0D10"))
            setPadding(42, 64, 42, 48)
        }
        ViewCompat.setOnApplyWindowInsetsListener(root) { v, windowInsets ->
            val insets = windowInsets.getInsets(WindowInsetsCompat.Type.systemBars())
            v.setPadding(42, 32 + insets.top, 42, 48 + insets.bottom)
            windowInsets
        }

        val title = TextView(this).apply {
            text = "///M TELEMETRY · BMW 320i F30 N20"
            setTextColor(Color.parseColor("#E6EDF3"))
            textSize = 20f
            setPadding(0, 0, 0, 12)
        }
        root.addView(title)

        tvStatus = TextView(this).apply {
            text = "Aguardando conexao com NBT Evo (172.16.224.1:52780)..."
            setTextColor(Color.parseColor("#8B98A5"))
            textSize = 14f
            setPadding(0, 0, 0, 24)
        }
        root.addView(tvStatus)

        tvLive = TextView(this).apply {
            text = "0 cv  ·  0 Nm  ·  0 RPM\nOleo: -- C  ·  Agua: -- C"
            setTextColor(Color.parseColor("#D8E2EC"))
            textSize = 18f
            setBackgroundColor(Color.parseColor("#12161B"))
            setPadding(28, 28, 28, 28)
        }
        root.addView(tvLive)

        tvHealth = TextView(this).apply {
            text = "Saude N20: aguardando leitura..."
            setTextColor(Color.parseColor("#22C55E"))
            textSize = 14f
            setPadding(0, 20, 0, 24)
        }
        root.addView(tvHealth)

        root.addView(makeButton("Conectar ao Carro (UDP :52780)", "#008AC9") {
            val i = Intent(this, TelemetryBridgeService::class.java).setAction(TelemetryBridgeService.ACTION_START)
            ContextCompat.startForegroundService(this, i)
        })

        root.addView(makeButton("Iniciar Simulacao N20 (Demo)", "#1D63B8") {
            val i = Intent(this, TelemetryBridgeService::class.java).setAction(TelemetryBridgeService.ACTION_START_DEMO)
            ContextCompat.startForegroundService(this, i)
        })

        root.addView(makeButton("Alternar Combustivel (Flex / Gasolina / Etanol)", "#1E252E") {
            val cur = TelemetryRepository.currentState().fuelType
            val next = when (cur) {
                FuelType.FLEX_AUTO -> FuelType.GASOLINE
                FuelType.GASOLINE -> FuelType.ETHANOL
                FuelType.ETHANOL -> FuelType.FLEX_AUTO
            }
            TelemetryRepository.setFuelType(next)
            Toast.makeText(this, "Combustivel: ${next.label}", Toast.LENGTH_SHORT).show()
        })

        root.addView(makeButton("Alternar Modo na Tela BMW", "#1E252E") {
            val cur = TelemetryRepository.currentState().displayMode
            val next = when (cur) {
                DisplayMode.COOLWALK_CARD -> DisplayMode.SPLIT_SCREEN
                DisplayMode.SPLIT_SCREEN -> DisplayMode.HUD_PILL
                DisplayMode.HUD_PILL -> DisplayMode.FULL_COCKPIT
                DisplayMode.FULL_COCKPIT -> DisplayMode.IDRIVE_SPLIT
                DisplayMode.IDRIVE_SPLIT -> DisplayMode.OFF
                else -> DisplayMode.HUD_PILL
            }
            TelemetryRepository.setDisplayMode(next)
            Toast.makeText(this, "Modo: ${next.name}", Toast.LENGTH_SHORT).show()
        })

        root.addView(makeButton("Pagina Cockpit (1: Perf / 2: Chassi / 3: Diag)", "#1E252E") {
            curPage = (curPage + 1) % 3
            curPhasePreview = 0
            TelemetryRepository.setCockpitPage(curPage, curPhasePreview)
            Toast.makeText(this, "Cockpit Pagina ${curPage + 1}", Toast.LENGTH_SHORT).show()
        })

        root.addView(makeButton("Testar Fase (Auto / Warmup / Cool-Down / OK)", "#1E252E") {
            curPhasePreview = (curPhasePreview + 1) % 4
            val lbl = when (curPhasePreview) {
                1 -> "WARMUP (Frio)"
                2 -> "COOL-DOWN (Turbina)"
                3 -> "OK PARA DESLIGAR"
                else -> "AUTO"
            }
            TelemetryRepository.setCockpitPage(0, curPhasePreview)
            Toast.makeText(this, "Fase: $lbl", Toast.LENGTH_SHORT).show()
        })

        root.addView(makeButton("Exportar Log .CSV (Excel / Datazap)", "#E22718") {
            exportCsvAndShare()
        })

        root.addView(makeButton("Parar Servico", "#2A1618") {
            stopService(Intent(this, TelemetryBridgeService::class.java))
        })

        val scroll = ScrollView(this).apply { addView(root) }
        setContentView(scroll)

        uiScope.launch {
            TelemetryRepository.state.collectLatest { st ->
                renderStatusAndLive(st)
            }
        }
        // Atualiza contadores TX/RX/Wi-Fi a cada 1 s mesmo enquanto connected == false
        uiScope.launch {
            while (isActive) {
                renderStatusAndLive(TelemetryRepository.currentState())
                delay(1000L)
            }
        }
    }

    private fun renderStatusAndLive(st: com.bmw.f30telemetry.model.TelemetryState) {
        val conn = if (st.connected) "ONLINE (NBT Evo)" else "AGUARDANDO"
        val b = TelemetryRepository.activeBridge
        val diag = if (b != null) {
            val errPart = b.lastError?.let { " · $it" } ?: ""
            "\nWi-Fi: ${b.boundWifiInfo} · TX:${b.txPackets} RX:${b.rxPackets}$errPart"
        } else {
            "\nServico parado"
        }
        tvStatus.text = "$conn · Modo: ${st.displayMode.name} · ${st.fuelType.label}$diag"
        val oil = st.oilTempC?.let { String.format(Locale.US, "%d C", it) } ?: "--"
        val cool = st.coolantTempC?.let { String.format(Locale.US, "%d C", it) } ?: "--"
        tvLive.text = String.format(
            Locale.US,
            "%d cv (pk %d)  ·  %d Nm (pk %d)\n%d RPM  ·  %s  ·  %d km/h\nOleo: %s  ·  Agua: %s  ·  Fase: %s",
            st.powerCv, st.peakPowerCv, st.torqueNm, st.peakTorqueNm,
            st.rpm, st.gearLabel, st.speedKmh, oil, cool, st.cockpitPhase.name
        )
        val rep = TelemetryRepository.health.value
        if (rep != null) {
            val topAlert = rep.alerts.firstOrNull()?.title ?: "Nenhum alerta critico"
            tvHealth.text = "Saude N20: ${rep.score}/100 · $topAlert"
        }
    }

    private fun makeButton(label: String, hexColor: String, onClick: () -> Unit): Button {
        return Button(this).apply {
            text = label
            setTextColor(Color.WHITE)
            setBackgroundColor(Color.parseColor(hexColor))
            gravity = Gravity.CENTER
            val lp = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply { setMargins(0, 14, 0, 0) }
            layoutParams = lp
            setOnClickListener { onClick() }
        }
    }

    private fun exportCsvAndShare() {
        val rows = TelemetryRepository.snapshotLogs()
        if (rows.isEmpty()) {
            Toast.makeText(this, "Sem amostras gravadas ainda. Conecte ao carro ou rode o Demo.", Toast.LENGTH_SHORT).show()
            return
        }
        val csv = TelemetryCsvExporter.exportCsv(rows)
        val dir = File(cacheDir, "exports").apply { mkdirs() }
        val file = File(dir, "bmw_f30_n20_telemetry_${System.currentTimeMillis() / 1000L}.csv")
        file.writeText(csv, Charsets.UTF_8)

        val uri = FileProvider.getUriForFile(this, "${packageName}.fileprovider", file)
        val share = Intent(Intent.ACTION_SEND).apply {
            type = "text/csv"
            putExtra(Intent.EXTRA_STREAM, uri)
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        startActivity(Intent.createChooser(share, "Exportar Telemetria BMW F30 (.csv)"))
    }

    override fun onDestroy() {
        uiScope.cancel()
        super.onDestroy()
    }
}
