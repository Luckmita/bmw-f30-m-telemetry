# ///M TELEMETRY — BMW F30 (NBT Evo iDrive 6)

> **Telemetria estilo BMW M Performance OEM + Diagnóstico Preventivo N20 + Exportador de Logs para PC** rodando **100% nativamente na tela 8.8" (`1280×480`) do iDrive 6 — com ou sem celular pareado** — e integrado ao **Android Auto sem nunca pausar sua música (`ZERO AudioFocus`)**.

![BMW F30 N20](https://img.shields.io/badge/BMW-F30%20320i%20N20B20-008AC9?style=for-the-badge)
![NBT Evo ID6](https://img.shields.io/badge/Head%20Unit-NBT%20Evo%20iDrive%206-003D78?style=for-the-badge)
![AudioFocus](https://img.shields.io/badge/Audio-ZERO%20AudioFocus-22C55E?style=for-the-badge)
![Status](https://img.shields.io/badge/Status-Em%20Desenvolvimento%20Ativo-E22718?style=for-the-badge)

---

## O que este projeto faz?

Se você tem uma **BMW Série 3 F30 (ou outra BMW com NBT Evo iDrive 6)**, o **BMW M Telemetry** transforma a tela widescreen `8.8"` (`1280×480`) em um **Cockpit M Performance real**, com barras inclinadas segmentadas estilo OEM (**Branco Gelo `#D8E2EC` → BMW M Tricolore `#008AC9 → #1D63B8 → #E22718`**) e inteligência preventiva calibrada para o motor **N20 2.0T ActiveFlex**:

- **Funciona 100% nativo no carro (SEM celular pareado):** roda direto no QNX da central (Surface `1282` via `nbt-aad`) — em **Tela Cheia `1280×480`** ou na **Janela Lateral Nativa do iDrive (`444×426`)** ao lado do GPS original da BMW, enquanto o Rádio FM ou Bluetooth continua tocando.
- **Integra com Android Auto (`ZERO AudioFocus`):** quando seu celular conecta, exibe **Card Coolwalk**, **Split-Screen dedicado (`244×480`)** ao lado do Waze/Maps + Spotify, **Pílula HUD** ou **Tela Cheia `1208×480`** sem jamais pausar Spotify, Deezer ou YouTube Music.
- **Ciclo Térmico Automático (`Aquecendo → Normal → Cool-Down em P → OK Desligar`):**
  - Ao ligar o carro frio (`óleo < 75°C`), prioriza **Óleo + Água** e mostra **limite dinâmico de RPM** (`3.000` / `3.500 RPM`) até atingir temperatura ideal, quando libera automaticamente Potência & Torque.
  - Ao parar e colocar o câmbio ZF8 em **`P`** após puxada forte, exibe **arco regressivo de Cool-Down (`30s` / `60s`)** para proteger o óleo da turbina **`TD04L`** — e some na hora se engatar **`R` (câmera de ré / PDC)**.
- **Diagnóstico Preventivo N20 & Exportador `.csv` para PC:** calcula score de saúde `0–100`, histórico das últimas 7 viagens, cronômetro automático **`0–100` e `60–120 km/h`**, e exporta **`.csv` (52 colunas)** compatível com **Excel** e **Datazap.me** (incluindo correção de ignição por cilindro `C1–C4`, AFR, STFT/LTFT, IAT/ΔT, Boost e HPFP via DME/OBD2).

---

## Teste o Simulador Interativo no Navegador

Você pode experimentar todas as telas (3 páginas em Tela Cheia, Janela Lateral do iDrive sem celular, Card Coolwalk, Split-Screen AA, Dimmer Noturno, Flex GAS/ETA, Aquecimento e Cool-Down em `P`) direto no navegador:

- **Online (GitHub Pages):** **[Abrir Simulador Interativo ao Vivo →](https://luckmita.github.io/bmw-f30-m-telemetry/)**
- **Localmente:** abra [`docs/index.html`](docs/index.html) no Chrome/Edge.

---

## Os 5 Modos de Exibição

| Modo | Resolução | Precisa de Celular? | Destaques |
| :--- | :--- | :---: | :--- |
| **1. Cockpit M Tela Cheia (3 Páginas)** | `1280×480` (Nativo) ou `1208×480` (AA) | **Não** | Pág. 1 Performance (RPM, ZF8, cv, Nm, Boost, Óleo/Água) · Pág. 2 Chassi & Motor (Pressão Óleo, Rail HPFP, Pneus RDC/RPA, G-Meter, Tanque, Bateria AGM/IBS) · Pág. 3 Diagnóstico N20 (Score, Alertas, 7 Viagens, `0–100`) |
| **2. Janela Lateral Nativa iDrive 6** | `~812px` GPS BMW + **`444×426`** QNX | **Não** | GPS nativo BMW à esquerda + M Telemetry à direita + Rádio FM/BT intacto (o knob ZBE continua livre para o GPS!) |
| **3. Split-Screen M (Android Auto)** | `1036×480` AA + **`244×480`** QNX | Sim | Waze/Maps + Card do Spotify + Telemetria M simultâneos |
| **4. Card Lateral Coolwalk** | `400×456` (Slot de mídia AA) | Sim | Arte dinâmica `512×512` via `ContentProvider` (`ZERO AudioFocus`) |
| **5. Pílula Flutuante HUD** | `470×54` (Topo direito) | **Não** | Leitura compacta (`cv · Nm · km/L · °C · Modo`) |

---

## Pré-requisitos

1. **Veículo compatível:** BMW com central **NBT Evo (iDrive 6)** e tela `8.8"` (`1280×480`) — projetado e calibrado inicialmente para **BMW 320i M Sport F30 (N20B20 2.0T ActiveFlex, ZF8)**.
2. **Base de software na central:** [`Sq00ky/Supra-iDrive6-Android-Auto`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto) (`NBT-AAD`) instalado e funcional.
3. **Cabo ENET (OBD2 → RJ45)** + notebook Windows/Linux para backup e instalação.
4. **Opcional (Companion & Datalog avançado):** Smartphone Android (Android 12+) para sincronização automática via Wi-Fi (`52780/udp` + `52790/tcp`, dentro da faixa `49512:65535` já liberada no `pf.conf` da central) e adaptador OBD2 BLE/Wi-Fi caso o FEM/ZGW não libere leitura UDS direta da DME `0x12`.

---

## Como Baixar e Aplicar (Passo a Passo)

> **⚠️ AVISO ANTI-BRICK OBRIGATÓRIO:** Nunca escreva em `/fs/sda0` sem antes fazer **backup byte-a-byte** dos arquivos originais (`pf*.conf` e binários), validar energia estável (motor ligado ou carregador automotivo) e testar primeiro o binário customizado a partir da RAM (`/dev/shmem/`). Use por sua conta e risco.

### Passo 1 — Clone o repositório
```bash
git clone https://github.com/Luckmita/bmw-f30-m-telemetry.git
cd bmw-f30-m-telemetry
```

### Passo 2 — Teste o visual e conheça a arquitetura
- Abra [`docs/index.html`](docs/index.html) no navegador para explorar todos os modos e fluxos.
- Leia [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) para entender o protocolo binário v3 (`68 bytes`), os limiares térmicos reais do motor N20 (`água 80–108°C`, `óleo 80–118°C`, `IBS 12.6–15.1V`), o ciclo térmico automático e o esquema das 52 colunas do `.csv`.

### Passo 3 — Módulos QNX (`qnx-protocol/`)
- Integre os headers de [`qnx-protocol/`](qnx-protocol/) ao seu fork do `Supra-iDrive6-Android-Auto` (`milestone-7/src/car/`) e compile com o toolchain QNX 6.5.0 (`armv7le`).
- Teste o binário compilado primeiro em RAM (`/dev/shmem/nbt-aad-test`) antes de promover para `/opt/aa/`.

### Passo 4 — App Companion Android (`android/`)
- Abra a pasta [`android/`](android/) no Android Studio (ou compile via Gradle CLI assim que a camada de UI/services for finalizada).
- No celular Android, habilite **Fontes desconhecidas** nas opções de desenvolvedor do app **Android Auto** para exibir o **BMW M Telemetry** na tela do carro.

---

## Datalog & Exportação `.csv` para Análise no PC

O módulo [`TelemetryCsvExporter.kt`](android/app/src/main/java/com/bmw/f30telemetry/export/TelemetryCsvExporter.kt) gera arquivos `.csv` (`Locale.US`, 52 colunas) prontos para abrir no **Excel** ou subir no **[Datazap.me](https://datazap.me/)**:

- **Grupo A (100% Nativo QNX — sem celular e sem OBD2):** `rpm`, `speed_kmh`, `gear`, `power_cv`, `torque_nm`, `oil_temp_c`, `coolant_temp_c`, `outside_temp_c`, `avg_cons_kml`, `fuel_type`, `fuel_l`, `range_km`, `battery_v`, `tire_fl..rr_psi`, `tire_fl..rr_c`, `health_score`.
- **Grupo B (Bônus IMU do Celular):** `g_lat`, `g_lon`.
- **Grupo C (Datalog Profundo DME `MEVD17.2.9` — HSFZ/OBD2):** `ign_corr_cyl1..4_deg` (correção de ignição por cilindro), `ign_timing_deg`, `afr_lambda`, `stft_pct`, `ltft_pct`, `boost_target_bar`, `boost_actual_bar`, `wgdc_pct`, `iat_c`, `iat_delta_c` (*heatsoak* do intercooler), `hpfp_target_bar`, `hpfp_actual_bar`, `oil_press_bar`, `misfire_cyl1..4`, `pedal_pct`, `throttle_pct`, `load_actual_pct`, `dtc_count`.

---

## Estrutura do Repositório

```text
bmw-f30-m-telemetry/
├── README.md                    # Página inicial e guia rápido
├── LICENSE                      # Licença MIT (com aviso de terceiros)
├── docs/
│   ├── index.html               # Simulador interativo (pronto para GitHub Pages)
│   └── ARCHITECTURE.md          # Blueprint completo, diagramas Mermaid e limiares N20
├── android/                     # App Companion Kotlin (UDP v3, N20HealthAnalyzer, CSV Exporter)
└── qnx-protocol/                # Protocolo binário v3 (68 B), ZBE touchpad e MENU Hold (C++98)
```

---

## Créditos & Licenças

- **App Companion Android, Simulador Interativo e Documentação (`android/`, `docs/`):** licenciados sob **MIT License** (veja [`LICENSE`](LICENSE)).
- **Módulos C++ de integração QNX (`qnx-protocol/`):** interoperam com **[Sq00ky/Supra-iDrive6-Android-Auto](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)** (`NBT-AAD`, Copyright © 2026 `nanaisu`) e seguem a licença **`PolyForm-Noncommercial-1.0.0`** (uso estritamente não-comercial).
- Este projeto não tem afiliação oficial com a BMW AG.
