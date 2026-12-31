# BMW M Telemetry — App Companion Android (Samsung S25+)

Esqueleto estrutural do app companion Android para a **BMW 320i M Sport 2018 (F30 · N20B20 2.0T ActiveFlex · NBT Evo ID6)**, em arquitetura **Carro-Primeiro (Híbrida)**:
- **IHM Nativa BMW (QNX Surface `1282` dentro do `nbt-aad`):** roda **100% autônoma sem celular pareado** em `1280×480` (ou `1208×480` com Android Auto aberto, ou **Janela Lateral Nativa `444×426`** ao lado do GPS da BMW), salvando logs em buffer RAM (`/dev/shmem/nbt-tel-live.csv`) → partição `rw` (`/mnt/share/aa-logs/`, confirmada na sondagem) ao encerrar a viagem.
- **Samsung S25+ (Companion, Sync & Exportador PC):** sincroniza os logs via HTTP/TCP **`52790`**, funde dados IMU (`g_lat`/`g_lon`) e datalog profundo opcional da **DME N20 (`MEVD17.2.9`)** via OBD2 BLE/ENET, exibe o **Card Coolwalk** no Waze e exporta `.csv` para Excel / Datazap.me.

Sincronizado byte-a-byte com `milestone-7/src/car/telemetry_protocol.hpp` (**protocolo v3, 68 bytes, portas `52780/udp` e `52790/tcp` dentro da faixa `49512:65535` já liberada no `pf.conf` em `uap0`**).

## Estrutura do Projeto
- `app/src/main/AndroidManifest.xml` — AGP 8+ (`namespace` no `build.gradle.kts`), `ForegroundService` (`connectedDevice`), `CarAppService` (`IOT`), `MediaBrowserService` (Card Coolwalk, **ZERO `AudioFocus`**), `TelemetryArtProvider` (`exported="false"` + URI grant) e `FileProvider` para compartilhar `.csv`.
- `app/src/main/res/xml/automotive_app_desc.xml` — Declara suporte a `media` e `template`.
- `app/src/main/java/com/bmw/f30telemetry/model/TelemetryState.kt` — Estado, `FuelType` (`FLEX`/`GAS`/`ETA`), `DisplayMode.IDRIVE_SPLIT`, `nightMode`, `turboCooldownSec`, `best0To100Sec`/`best60To120Sec` e limiares térmicos reais N20 (`ideal 80–118°C`, `atenção 119–127°C`, `alerta ≥128°C`).
- `app/src/main/java/com/bmw/f30telemetry/net/UdpTelemetryBridge.kt` — Ponte UDP `172.16.224.1:52780` (**68 bytes, v3**) com `bindWifiNetwork()` (não vaza para o 5G), `ExecutorService` único, `soTimeout` + watchdog (`>2s`), `sendPing()` e **Peak Hold de 3,5 s**.
- `app/src/main/java/com/bmw/f30telemetry/ui/MSportCardRenderer.kt` — Renderizador `Canvas` `512×512` com paleta **Branco Gelo (`#D8E2EC`) → BMW M Tricolore** (`#008AC9`, `#1D63B8`, `#E22718`), ponta branca `#FFFFFF` e semântica térmica N20.
- `app/src/main/java/com/bmw/f30telemetry/diagnostics/N20HealthAnalyzer.kt` — Motor preventivo calibrado para **N20 ActiveFlex + IBS**: água (`108/112/118°C` + queda `<82°C` em rodovia), óleo (`122/128°C`), curva de aquecimento apenas em partida fria (`<50°C`) rodando (`>15 km/h`), bateria separada em repouso (`<12.2V`), *cranking* (`<9.6V`) e IBS (`12.6–15.1V`), baseline por combustível (`GAS`/`ETA`), cronômetro **`0–100 / 60–120 km/h`** e **Turbo Cooldown 45s**.
- `app/src/main/java/com/bmw/f30telemetry/export/TelemetryCsvExporter.kt` — Exportador `.csv` (52 colunas, Excel / Datazap.me) incluindo `fuel_type` e `iat_delta_c`, mais `analyzeCylinderCorrections()`.

## Como compilar o `.apk` (próxima etapa)
1. Após a captura no carro e validação dos códigos MOST/HSFZ, adicionar `build.gradle.kts`, `settings.gradle.kts`, `gradle.properties` e `res/xml/file_paths.xml`.
2. Compilar via CLI (`./gradlew assembleDebug`) usando Android SDK command-line tools.
3. No **Samsung S25+**: instalar o `.apk` e habilitar **Fontes desconhecidas** nas configurações de desenvolvedor do app Android Auto.
