<p align="right">
  <a href="README.md">🇺🇸 English</a> &nbsp;|&nbsp; <strong>🇧🇷 Português (Brasil)</strong>
</p>

# ///M TELEMETRY — BMW F30 (NBT Evo iDrive 6)

> **Telemetria estilo BMW M Performance OEM + Diagnóstico Preventivo N20 + Exportador de Logs para PC** rodando **100% nativamente na tela 8.8" (`1280×480`) do iDrive 6 — com ou sem celular pareado** — e integrado ao **Android Auto sem fio sem nunca pausar sua música (`ZERO AudioFocus`)**.

![BMW F30 N20](https://img.shields.io/badge/BMW-F30%20320i%20N20B20-008AC9?style=for-the-badge)
![NBT Evo ID6](https://img.shields.io/badge/Head%20Unit-NBT%20Evo%20iDrive%206-003D78?style=for-the-badge)
![AudioFocus](https://img.shields.io/badge/Audio-ZERO%20AudioFocus-22C55E?style=for-the-badge)
![Live Demo](https://img.shields.io/badge/Simulador-Testar%20no%20Navegador-E22718?style=for-the-badge&link=https://luckmita.github.io/bmw-f30-m-telemetry/)

### 👉 [Abrir Simulador Interativo ao Vivo (GitHub Pages)](https://luckmita.github.io/bmw-f30-m-telemetry/)

---

## Galeria das Telas Principais (1280×480 OEM)

### 1. Cockpit M Tela Cheia · Página 1 — Performance
Barras inclinadas segmentadas estilo BMW OEM (**Branco Gelo `#D8E2EC` → M Tricolore `#008AC9 → #1D63B8 → #E22718`**), RPM gigante com Shift-Light, marcha ZF8, velocidade real, potência, torque, arco radial de **Boost (`bar`)** e temperaturas de óleo N20 / água.

![Página 1 — Performance](docs/assets/screen-1-performance.png)

### 2. Cockpit M Tela Cheia · Página 2 — Chassi & Motor
Arco radial de **Pressão do Óleo**, barra de **Rail HPFP (injeção direta N20)**, chassi F30 com **4 pneus (RDC `psi + °C` ou RPA ABS)**, **G-Meter 2D**, tanque/autonomia e tensão da bateria **AGM / IBS**.

![Página 2 — Chassi e Motor](docs/assets/screen-2-chassis.png)

### 3. Cockpit M Tela Cheia · Página 3 — Diagnóstico & Saúde N20
Motor preventivo passivo calibrado para o **N20 ActiveFlex + IBS**: **Score `0–100`**, 4 subsistemas, alertas inteligentes (termostática, óleo frio, bateria AGM/cranking, pneus e DTCs), **histórico das últimas 7 viagens** e cronômetro automático **`0–100` / `60–120 km/h`**.

![Página 3 — Diagnóstico e Saúde N20](docs/assets/screen-3-diagnostics.png)

### 4. Modo Card Coolwalk (Waze + M Telemetry · ZERO AudioFocus)
Substitui o card lateral do Android Auto (ou roda em Split-Screen dedicado `244×480` junto com Waze + Spotify) **sem jamais pausar Spotify, Deezer, YouTube Music ou Rádio FM**.

![Modo Card Coolwalk](docs/assets/screen-4-coolwalk.png)

---

## Destaques do Projeto

- **Funciona 100% nativo no carro (SEM celular pareado):** roda direto na QNX Surface `1282` dentro do `nbt-aad` — em **Tela Cheia `1280×480`** (3 páginas navegadas pelo knob ZBE) ou na **Janela Lateral Nativa do iDrive (`444×426`)** ao lado do GPS original da BMW, enquanto Rádio FM/Bluetooth continuam tocando.
- **Ciclo Térmico Automático (`Aquecendo → Normal → Cool-Down em P → OK Desligar`):**
  - Ao ligar o carro frio (`óleo < 75°C`), prioriza **Óleo + Água** com **limite dinâmico de RPM** (`3.000` / `3.500 RPM`) até atingir temperatura ideal, quando libera automaticamente Potência & Torque.
  - Ao parar e engatar **`P`** após puxada forte, exibe **arco regressivo de Cool-Down (`30s` / `60s`)** para proteger o óleo da turbina **`TD04L`** — e **some na hora ao engatar Ré (`R`) / PDC**.
- **Dimmer Noturno Automático & Peak Hold 3,5 s:** reduz brilho para ~72% ao acender os faróis e segura os picos por 3,5 segundos antes de decair.
- **Datalog `.csv` para PC (52 colunas):** exporta logs compatíveis com **Excel** e **Datazap.me**, incluindo `fuel_type` (ActiveFlex `GAS`/`ETA`), `iat_delta_c` (*heatsoak* do intercooler) e canais profundos opcionais da DME `MEVD17.2.9` (**correção de ignição por cilindro `C1–C4`**, AFR, STFT/LTFT, WGDC, HPFP e misfires).

---

## O que você precisa antes de começar (Pré-requisitos)

Para instalar o **Android Auto nativo sem fio** e o **BMW M Telemetry** na sua BMW com **NBT Evo (iDrive 6)**, você vai precisar de:

1. **Central BMW NBT Evo (iDrive 6)** com tela `8.8"` (`1280×480`) — projetado para **BMW F30 (320i N20B20)** e compatível com outros chassis F-series com NBT Evo.
2. **Apple CarPlay ativado (`S6CP`) + Antena Wi-Fi instalada na central *(Altamente Recomendado)*:**
   - É o que habilita o **Wi-Fi interno da central (`uap0`)** no fluxo padrão sem fio, estável e sem gambiarras.
   - *(Carros sem CarPlay ativo ainda podem rodar via USB ou Wi-Fi Direct, mas ter o `S6CP` + antena Wi-Fi torna tudo nativo e instantâneo ao entrar no carro.)*
3. **Cabo ENET (OBD2 → RJ45)** conectado direto na porta Ethernet do seu notebook Windows/Mac/Linux (placa de rede em **DHCP automático**, sem VPN ativa para alcançar `169.254.x.x`).
4. **Liberação temporária do SSH na central:** a BMW bloqueia SSH de fábrica; para acessar a central com segurança, usamos o **[Bavarian SSH](https://ssh.bavarian-aa.uk/)**.
5. **Base do Android Auto Nativo (`NBT-AAD`):** este projeto roda sobre o excelente **[`Sq00ky/Supra-iDrive6-Android-Auto`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)** (`NBT-AAD`).

---

## Guia Passo a Passo — Do Zero até Rodar no Carro

> **⚠️ AVISO ANTI-BRICK OBRIGATÓRIO:** Nunca escreva em `/fs/sda0` sem fazer **backup byte-a-byte** dos arquivos originais (`pf*.conf` e inventário) antes, garanta energia estável (**motor ligado** ou carregador automotivo) e teste sempre binários customizados primeiro na RAM (`/dev/shmem/`). Use por sua conta e risco.

### Etapa 1 — Liberar o SSH temporário da central
1. Ligue o carro (ignição/motor ligado — garanta que nenhum outro software de diagnóstico esteja usando o cabo).
2. Conecte o **cabo ENET** na porta OBD2 do carro e na porta Ethernet do notebook (aguarde o Windows pegar IP `169.254.x.x`).
3. Abra o **[Bavarian SSH](https://ssh.bavarian-aa.uk/)** e libere o SSH temporário na central (`hu-omap` / `hu-jacinto`).

### Etapa 2 — Fazer o Backup Obrigatório (Anti-Brick)
Antes de instalar qualquer coisa, conecte via `ssh` e salve uma cópia local dos arquivos originais de firewall (`pf.conf`, `pf_OBD_dwc0.conf`, `pf_OBD_dwc0_bolo.conf`) e do inventário da central (`/fs/sda0`). **Nunca pule esta etapa.**

### Etapa 3 — Instalar o Android Auto Nativo sem fio (`NBT-AAD`)
Você tem **2 formas** de instalar a base do Android Auto nativo na sua NBT Evo:
- **Forma rápida (Instalador Automático):** usar o **[TurboCode NBT EVO Android Auto Installer](https://turbocode.shop/nbt-evo-android-auto/)** (instala o `NBT-AAD`, o plugin iDrive `libNbtAad.so` e as regras de firewall da porta `5277/tcp`).
- **Forma manual (via `ssh`/`scp`):** baixar a última release oficial diretamente em **[`Sq00ky/Supra-iDrive6-Android-Auto/releases`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/releases)** e seguir o guia de instalação oficial do repositório.

Após reiniciar a central e parear seu celular no Wi-Fi/CarPlay da BMW, o **Android Auto nativo sem fio** já estará funcionando em tela cheia na sua iDrive 6!

### Etapa 4 — Baixar e aplicar o BMW M Telemetry
```bash
git clone https://github.com/Luckmita/bmw-f30-m-telemetry.git
cd bmw-f30-m-telemetry
```
1. **Teste no navegador:** abra [`docs/index.html`](docs/index.html) ou acesse o [Simulador ao Vivo](https://luckmita.github.io/bmw-f30-m-telemetry/).
2. **Módulos QNX (`qnx-protocol/`):** integre os headers C++98 (`telemetry_protocol.hpp` v3 `68 B`, `zbe_gestures.hpp`, `menu_hold.hpp`) ao seu fork do `Supra-iDrive6-Android-Auto` (`milestone-7/src/car/`), compile com o toolchain QNX 6.5.0 (`armv7le`) e teste primeiro em RAM (`/dev/shmem/nbt-aad-test`).
   - **Zero mexida extra no firewall:** as portas **`52780/udp`** (telemetria) e **`52790/tcp`** (sync de logs) ficam dentro da faixa `49512:65535` já liberada de fábrica em `pf.conf` na interface `uap0`.
3. **App Companion Android (`android/`):** importe a pasta [`android/`](android/) no Android Studio (ou Gradle CLI). No celular Android, habilite **Fontes desconhecidas** nas opções de desenvolvedor do app **Android Auto**.

---

## Os 5 Modos de Exibição

| Modo | Resolução | Precisa de Celular? | Destaques |
| :--- | :--- | :---: | :--- |
| **1. Cockpit M Tela Cheia (3 Páginas)** | `1280×480` (Nativo) ou `1208×480` (AA) | **Não** | Performance · Chassi & Motor · Diagnóstico N20 |
| **2. Janela Lateral Nativa iDrive 6** | `~812px` GPS BMW + **`444×426`** QNX | **Não** | GPS nativo BMW à esquerda + M Telemetry à direita + Rádio FM/BT intacto |
| **3. Split-Screen M (Android Auto)** | `1036×480` AA + **`244×480`** QNX | Sim | Waze/Maps + Card do Spotify + Telemetria M simultâneos |
| **4. Card Lateral Coolwalk** | `400×456` (Slot de mídia AA) | Sim | Arte dinâmica `512×512` via `ContentProvider` (`ZERO AudioFocus`) |
| **5. Pílula Flutuante HUD** | `470×54` (Topo direito) | **Não** | Leitura compacta (`cv · Nm · km/L · °C · Modo`) |

---

## Datalog & Exportação `.csv` para PC (`Excel` / `Datazap.me`)

O [`TelemetryCsvExporter.kt`](android/app/src/main/java/com/bmw/f30telemetry/export/TelemetryCsvExporter.kt) gera arquivos `.csv` (`Locale.US`, 52 colunas) organizados em 3 grupos:
- **Grupo A (100% Nativo QNX — sem celular e sem OBD2):** `rpm`, `speed_kmh`, `gear`, `power_cv`, `torque_nm`, `oil_temp_c`, `coolant_temp_c`, `outside_temp_c`, `avg_cons_kml`, `fuel_type`, `fuel_l`, `range_km`, `battery_v`, `tire_fl..rr_psi`, `tire_fl..rr_c`, `health_score`.
- **Grupo B (Bônus IMU do Celular):** `g_lat`, `g_lon`.
- **Grupo C (Datalog Profundo DME `MEVD17.2.9` — HSFZ/OBD2):** `ign_corr_cyl1..4_deg`, `ign_timing_deg`, `afr_lambda`, `stft_pct`, `ltft_pct`, `boost_target_bar`, `boost_actual_bar`, `wgdc_pct`, `iat_c`, `iat_delta_c`, `hpfp_target_bar`, `hpfp_actual_bar`, `oil_press_bar`, `misfire_cyl1..4`, `pedal_pct`, `throttle_pct`, `load_actual_pct`, `dtc_count`.

Veja todos os diagramas Mermaid, limiares reais do motor N20 e especificação completa em **[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)**.

---

## Estrutura do Repositório

```text
bmw-f30-m-telemetry/
├── README.md                    # Página inicial, prints e guia passo a passo
├── LICENSE                      # Licença MIT (com aviso de terceiros)
├── docs/
│   ├── index.html               # Simulador interativo (GitHub Pages)
│   ├── ARCHITECTURE.md          # Blueprint completo, diagramas Mermaid e limiares N20
│   └── assets/                  # Capturas reais das 4 telas principais
├── android/                     # App Companion Kotlin (UDP v3, N20HealthAnalyzer, CSV Exporter)
└── qnx-protocol/                # Protocolo binário v3 (68 B), ZBE touchpad e MENU Hold (C++98)
```

---

## Créditos & Licenças

- **App Companion Android, Simulador Interativo e Documentação (`android/`, `docs/`):** licenciados sob **MIT License** (veja [`LICENSE`](LICENSE)).
- **Módulos C++ de integração QNX (`qnx-protocol/`):** interoperam com **[Sq00ky/Supra-iDrive6-Android-Auto](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)** (`NBT-AAD`, Copyright © 2026 `nanaisu`) e seguem a licença **`PolyForm-Noncommercial-1.0.0`** (uso estritamente não-comercial).
- Este projeto não tem afiliação oficial com a BMW AG.
