# BMW M Telemetry — Blueprint de Identidade Visual, Arquitetura & Mapa do App

> **Veículo-alvo:** BMW 320i M Sport 2018 (F30, motor N20B20 2.0T ActiveFlex, tela 8.8" `1280×480` widescreen, NBT Evo ID6 `NBTevo_Y24073J`)
> **Arquitetura:** **Carro-Primeiro (Híbrida)** — Motor principal 100% nativo na IHM (`nbt-aad` QNX 6.5.0 `armv7le`, Surface `1282`, funciona **sem celular pareado**) + App Companion `BMW M Telemetry` (Samsung S25+ para Card Coolwalk, G-Meter IMU, sync de logs e exportação CSV/DME para PC)
> **Restrição inegociável:** `ZERO AudioFocus` — nunca pausar Spotify, Deezer, YouTube Music ou rádio FM nativo da BMW.

---

## 1. Identidade Visual BMW M Sport (Design System)

A linguagem visual une o **M Tricolore oficial** dos mostradores M Performance com as superfícies **Dark Carbon** já presentes no `nbt-aad` (`volume_pill.cpp`), garantindo leitura periférica em `< 0,4s` durante a condução.

### 1.1 Paleta de Cores Oficial

| Token | Hex | RGB | Aplicação |
| :--- | :--- | :--- | :--- |
| **Ice White (Baixa Carga)** | `#D8E2EC` | `216, 226, 236` | Faixa inicial (0–25%) das barras e arcos segmentados — transição suave até o azul claro |
| **M Light Blue** | `#008AC9` | `0, 138, 201` | Faixa média-baixa (25–52%) das barras, destaques ativos, foco de toque |
| **M Dark Blue** | `#1D63B8` / `#003D78` | `29, 99, 184` | Transição central (52–76%) do gradiente M Tricolore e separadores sutis |
| **M Red** | `#E22718` | `226, 39, 24` | Pico de potência/torque (76–100%, redline > 80%), faixa final da assinatura M, botão alerta |
| **iDrive Sport Amber** | `#FF5A00` | `255, 90, 0` | Referência secundária do modo Sport clássico BMW (opcional em tema Clássico) |
| **Dark Carbon Base** | `#0B0D10` | `11, 13, 16` | Fundo profundo de trilhas (`kTrack`) e molduras de alto contraste |
| **Panel Surface** | `#12161B` | `18, 22, 27` | Superfície principal dos cards (`rgba(18, 22, 27, 0.90)` — alinhado com `kPanel` em `volume_pill.cpp`) |
| **Border Hairline** | `#1E252E` | `30, 37, 46` | Borda fina `1px` de separação de blocos (zero poluição visual) |
| **Text Primary** | `#E6EDF3` | `230, 237, 243` | Números principais e leituras instantâneas (`kSpeaker`) |
| **Text Secondary** | `#D3E4F2` | `211, 228, 242` | Rótulos e unidades (`cv`, `Nm`, `km/L`, `°C` — alinhado com `kLabel`) |
| **Text Muted** | `#8B98A5` | `139, 152, 165` | Metadados auxiliares (pico da sessão, escala máxima) |

### 1.2 Semântica Térmica Real do Motor N20 (2.0T ActiveFlex)

> **Calibração real N20B20 F30:** a termostática mapeada opera **de fábrica a `104–108°C` em COMFORT/ECO PRO** (caindo para `~88–95°C` em SPORT). Limiares baixos como `105°C` causariam falsos alarmes de bomba d'água!

| Parâmetro / Faixa | Cor | Hex | Significado / Aviso Visual |
| :--- | :--- | :--- | :--- |
| **Óleo frio (`< 75°C`)** | Azul Gelo | `#38BDF8` | Óleo frio — proteção de giro (evitar `> 3.500 RPM`) |
| **Óleo transição (`75–79°C`)** | Branco Azulado | `#D3E4F2` | Aproximando da faixa ideal |
| **Óleo ideal (`80–118°C`)** | Verde / Neutro | `#22C55E` / `#E6EDF3` | Temperatura normal de operação (sem alerta) |
| **Óleo atenção (`119–127°C`)** | Âmbar | `#FF5A00` | Carga térmica elevada (`≥ 122°C` gera aviso na Pág. 3) |
| **Óleo crítico (`≥ 128°C`)** | Vermelho M | `#EF4444` | Alerta térmico crítico intermitente |
| **Água normal (`80–108°C`)** | Verde | `#22C55E` | Normal (incluindo `104–108°C` em cruzeiro COMFORT/ECO) |
| **Água atenção (`112–116°C`)** | Âmbar | `#FF5A00` | Monitorar carga térmica |
| **Água crítica (`≥ 118°C`)** | Vermelho M | `#EF4444` | Possível falha da bomba d'água elétrica N20 |

### 1.3 Tipografia, Geometria e Ergonomia Automotiva
- **Logo `///M Telemetry` ampliado (+35–40%):** 3 faixas inclinadas individuais (`skewX(-16deg)`) em `#008AC9`, `#003D78` e `#E22718`, acompanhadas do título em peso **Black** com maior destaque visual no cabeçalho do Card Coolwalk, do Split-Screen M e do App S25+.
- **Geometria:** raio de canto **`4px`** (idêntico a `kRefRadius = 4` do `volume_pill.cpp`), cantos inclinados em **-12°** nas barras M Tricolore (assinatura dinâmica Motorsport) e espaçamento amplo para leitura a ~70 cm do motorista.
- **Alinhamento numérico:** **`tabular-nums`** obrigatório em todos os valores (`184`, `270`, `10.4`, `98`) para impedir que o texto "tremule" horizontalmente durante atualizações a 10 Hz.
- **Layout unificado (Card Coolwalk = Split-Screen M):** ambos usam **barras empilhadas de largura total** com número grande **Bold**, unidade **Medium**, marcador de **Peak Hold** (linha branca do pico máximo) e rodapé com `Média (km/L)` + `Óleo (°C · status)`.
- **Legibilidade em movimento:** tamanho mínimo de rótulo equivalente a `>= 12px` no protótipo e escalado para **192 DPI** (+20% acima dos 160 DPI padrão da F30) no Android Auto.

### 1.4 Semântica Visual dos Modos de Condução (`FES` / `CDS driving.mode` + `DSCActive`)

> **Descoberta técnica:** o plugin `libNbtAad.so` (`rhmiapp-109`) já instalado na sua 320i **já assina nativamente** as propriedades CDS `driving.mode` / `driving.mode35up` e `driving.DSCActive`, enviando os valores em tempo real para `g_driveMode` no `main.cpp` do `nbt-aad` (linhas 320–410). Não precisamos recompilar o plugin do iDrive para exibir o card de modo!

Posicionado **abaixo do cabeçalho `///M TELEMETRY`** (largura total, nunca competindo com o título), o card usa o mesmo chassi **Dark Carbon (`#0B0D10`, borda `1px`, raio `4px`) + lâmina lateral esquerda M + 3 segmentos inclinados dinâmicos `///`**, mantendo 100% de coerência visual com o restante do app:

| Modo | Sub-rótulo | Lâmina Esquerda | Wash Horizontal | Borda | Segmentos `///` |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **ECO PRO** | `EFFICIENCY` | `#008AC9` | `rgba(0,138,201,0.22)` | `#008AC9` | `1/3` (`#008AC9`) |
| **COMFORT** | `BALANCED` | `#5B8EC9` | `rgba(0,61,120,0.38)` | `#355A8A` | `2/3` (`#5B8EC9`, `#003D78`) |
| **SPORT** | `DYNAMIC` | `#E22718` | `rgba(226,39,24,0.26)` | `#E22718` | `3/3` (`#E22718`) |
| **SPORT+** | `DSC MDM` | **Tripla `///M`** (`#008AC9`/`#003D78`/`#E22718`) | `rgba(226,39,24,0.30) → rgba(0,61,120,0.22)` | `#E22718` | `3/3` (`#008AC9`, `#003D78`, `#E22718`) |

### 1.5 Os 4 Modos de Exibição na Tela 8.8" (`1280×480`, 192 DPI) — Operação Carro-Primeiro

O **Modo 2 (Split-Screen)**, o **Modo 3 (Pílula HUD)** e o **Modo 4 (Cockpit M Tela Cheia — 3 páginas)** rodam **100% nativos no `nbt-aad` (QNX Surface `1282`) mesmo sem celular pareado**.

| Modo | Resolução / Slot | Como Renderiza | Coexistência com Áudio |
| :--- | :--- | :--- | :--- |
| **Modo 1 — Card Lateral Coolwalk** *(requer AA)* | Slot de mídia (`400×456`) | App Android `BMW M Telemetry` via `MediaBrowserService` + arte dinâmica `512×512` via **`ContentProvider` URI** (evita limite de **1 MB** do Binder IPC) — layout unificado idêntico ao Split-Screen | **ZERO AudioFocus** (nunca pausa o Spotify nem o rádio FM). |
| **Modo 2 — Split-Screen Lateral Dedicado M Performance** *(AA)* | `1036×480` (AA) + **`244×480` (QNX)** | `NBT_VID_INSETS="0,0,0,244"` reserva a faixa direita sem sobrepor 1 pixel do Android Auto. O `nbt-aad` desenha a barra **`244×480`** na **QNX Surface `1282`** a 10–30 Hz | **100% simultâneo:** exibe **Waze/Maps + Card do Spotify + Telemetria M** ao mesmo tempo. |
| **Modo 2B — Janela Lateral Nativa do iDrive 6** *(Sem Celular)* | `~824px` (GPS BMW) + **`~444×426` (QNX)** | Ancora a **QNX Surface `1282`** exatamente no slot direito da Tela Dividida do iDrive 6 (30–60 fps, barras Branco Gelo → M Tricolore, modo de condução, potência, torque, média e óleo N20). **Vantagem vs. widget RHMI nativo:** zero escrita nos arquivos de fábrica do HMI, liberdade gráfica total (barras inclinadas e arcos OEM que o RHMI não permite) e **auto-hide automático em Ré (`g_gear == 2`) e PDC (`g_pdc == 1`)** já rastreados pelo `nbt-aad` (`main.cpp:278-283`). O atalho físico (botão `8` / `OPTION`) cicla: **Tela Cheia (`1280×480`) → Janela Lateral iDrive (`444×426`) → Pílula HUD → Desligado**. | **100% simultâneo:** **GPS nativo BMW à esquerda + M Telemetry à direita + Rádio FM/Bluetooth** sem precisar de celular. |
| **Modo 3 — Pílula Flutuante HUD Compacta** | `470×54` (canto superior direito) | `nbt-aad` desenha a pílula translúcida com `cv | Nm | km/L | °C | Modo` na Surface `1282` | **100% simultâneo** — leitura rápida sob demanda (com ou sem celular). |
| **Modo 4 — Cockpit M Tela Cheia (3 páginas)** | **`1280×480` (sem AA)** ou **`1208×480` (com AA)** | **Sem celular / fora do AA:** segurar o **botão físico `8` do painel** ou **`OPTION` por 1,5s** abre na **QNX Surface `1282` (`1280×480` inteiros)** sobre o iDrive; girar o **botão ZBE** troca entre as páginas **1 ↔ 2 ↔ 3** *(apenas em Tela Cheia — na Janela Lateral iDrive o knob continua livre para o GPS!)*; **`BACK`** (ou mesmo atalho) fecha; **auto-hide imediato ao engatar Ré / PDC** ou chamada + **watchdog anti-congelamento** (limpa `visibility 0` se a thread travar). **Com AA aberto:** tocar no ícone **`M`** envia `kTelCmdSetCockpitFocus=1` (`1208×480`, mantendo o rail esquerdo de `72px` clicável). | **100% simultâneo (`ZERO AudioFocus`)** — Rádio FM, Bluetooth ou Spotify seguem tocando sem interrupção. |

> **Persistência local segura no NBT Evo (`/fs/sda0` e `/mnt/data` são `ro`!):** validado ao vivo na 320i — `/mnt/share` tem **`14 GB` livres e já vem montado `rw` de fábrica**. O logger grava em **buffer na RAM (`/dev/shmem/nbt-tel-live.csv`)** e só descarrega ao encerrar a viagem em **`/mnt/share/aa-logs/`** (rotação circular limitada a **`~5 MB`**). **Jamais** remontar `/fs/sda0` como `rw` em runtime.

> **Dimmer Noturno Automático & Peak Hold 3,5 s:** quando os faróis acendem (`kTelFlagNightMode`), a Surface `1282` reduz brilho para **~70–72%** para evitar ofuscamento à noite. Todos os picos (`cv`, `Nm`, `RPM`, `Boost`) usam **Peak Hold de 3,5 s** antes do decaimento suave.

### 1.6 Cockpit M Tela Cheia em 3 Páginas (`1280×480` Nativo / `1208×480` AA — Estilo Segmentado OEM, Protocolo v3 `68 bytes`)

- **Portas & Segurança de Firewall:** usa **`52780/udp`** (telemetria) e **`52790/tcp`** (sync de logs), ambas **dentro da faixa `49512:65535` já liberada de fábrica em `pf.conf` na interface `uap0`** — zero alteração no firewall da central.
- **Alinhamento ARMv7 seguro:** `NbtTelemetryPacket` v3 (**`68 bytes`**, `uint32_t flags` com bits `0..19` incluindo validade independente de `oilPressure`, `railPressure`, `gForce` e `nightMode`), serializado via `encodeTelemetryPacket()`/`decodeTelemetryPacket()` com **`memcpy`** (zero `SIGBUS` em ARMv7 GCC 4.4.2).
- **Linguagem visual das barras e mostradores (baseada nas telas BMW Performance OEM):**
  - **Barras lineares segmentadas inclinadas (`-14°`):** segmentos apagados sempre visíveis em `#252D38` (zona crítica/redline em `#4A1C22`). Conforme o valor sobe, os segmentos acendem em gradiente **Branco Gelo → BMW M Tricolore** (`#D8E2EC` [0–25%] → `#008AC9` [25–52%] → `#1D63B8` [52–76%] → `#E22718` [76–100%]) com o **segmento da ponta em `#FFFFFF`** e marcador de **Peak Hold (3,5 s)**. Aplicadas em **todos os modos** (Tela Cheia, Card Coolwalk e Split-Screen).
  - **Mostrador circular segmentado (radial 270°, 32 segmentos):** usado para **Boost da Turbina (`bar`)** na Página 1, **Pressão do Óleo (`bar`)** na Página 2 e **Score de Saúde N20 (`0–100`)** na Página 3.
- **Página 1 — `PERFORMANCE`:** RPM gigante + Marcha ZF8 + Velocidade real + barra de 36 segmentos (`REDLINE 6.5k`), Potência (28 segs), Torque (28 segs), Gauge Circular de Boost (`bar`, pico máx / vácuo mín) e Óleo N20 / Água (22 segs).
- **Página 2 — `CHASSI & MOTOR`:** Gauge Circular de Pressão do Óleo (`bar`, `MÍN`/`MÁX`), Pressão de Rail HPFP (`bar`, 24 segs), Chassi F30 + 4 pneus (`RDC S2VB` ou `RPA ABS`), **G-Meter 2D** (acelerômetro `S25+ IMU` quando pareado, ou `ICM / SEM S25+` se indisponível no modo nativo), Tanque/Autonomia (20 segs), Consumo Médio e Bateria AGM/IBS (20 segs).
- **Página 3 — `DIAGNÓSTICO & SAÚDE N20`:** motor preventivo **100% passivo** rodando **nativamente em C++ no QNX** (buffer RAM → `/mnt/share/aa-logs/`, rotação ~5 MB) e espelhado em **`N20HealthAnalyzer.kt`** (Room/SQLite no Samsung S25+, zero escrita na DME):
  - **Score radial `0–100`** (`>= 85` verde `SAUDÁVEL`, `60–84` âmbar `ATENÇÃO`, `< 60` vermelho `CRÍTICO`) + status de 4 subsistemas (**Térmico N20**, **Elétrica AGM**, **Pneus & Chassi**, **DME / Pressões**).
  - **Alertas calibrados para N20 ActiveFlex + IBS:** aquecimento apenas em **partida fria (`óleo < 50°C`) rodando (`> 15 km/h`)** até `85°C` + alerta de **termostática aberta (`água < 82°C` acima de `80 km/h`)**, giro alto com óleo frio (`> 3.500 RPM` com óleo `< 75°C`), picos térmicos reais (`óleo ≥ 122/128°C`, `água ≥ 112/118°C`), bateria AGM separada em **repouso (`rpm == 0` estável ≥ 2s, `< 12.2/12.0V`)**, **cranking (`rpm 1..450`, `< 9.6V`)** e **carga IBS (`12.6–15.1V`)**, pneus RDC/RPA, pressão de óleo baixa a quente (`< 1.2 bar` a `≥ 1.000 RPM`) e desvio de consumo separado por combustível **`GAS` / `ETA`**.
  - **Bônus Gearhead:** cronômetro automático **`0–100 km/h` e `60–120 km/h`** (velocidade real `0x621`) + aviso **`COOL-DOWN 45s`** da turbina ao parar após puxada forte (`óleo ≥ 112°C` ou `boost ≥ 0.9 bar`).
  - **Histórico de 7 viagens:** gráfico vertical segmentado de consumo médio (`km/L`), picos térmicos (`óleo`/`água`) e resumo da sessão (distância, tempo, melhor `0–100 / 60–120`, pico RPM/cv).

| Dado | Origem na 320i F30 | Status / Observação |
| :--- | :--- | :--- |
| **RPM (`0–7.000`, Shift-Light `6.200+`)** | **`MOST 05/00 fkt 0xCD0`** (`uint16_be / 4`, 10 Hz) | **Confirmado ao vivo na 320i** (sem OBD2). |
| **Potência, Torque, Marcha ZF8, Veloc. Real** | **`MOST 05/00 fkt 0xC7B`** (10 Hz) · `0x228` · `0x621` | **Confirmado ao vivo na 320i** (sem OBD2). |
| **Óleo N20 (`°C`), Água (`°C`), Externa (`°C`)** | **`MOST 05/00 fkt 0xCB8`** / `71/00 0x256` | **Confirmado ao vivo na 320i** (`raw - 48°C`). |
| **Pneus (4 rodas: DE/DD/TE/TD)** | `RDC` (`S2VB`) ou `RPA` (ABS) | **Nativo** com auto-detecção (`psi + °C` ou `OK · RPA ABS`). |
| **Tanque (`L`), Autonomia (`km`), Média (`km/L`)** | `CDS vehicle.fuel` / `FBlock 0x05` | **Nativo**. |
| **Força G 2D/3D (`LAT` / `LON`)** | **`MOST 05/00 fkt 0x622/623/624`** (10–20 Hz, `0x8000`) + S25+ IMU | **Confirmado ao vivo na 320i** (nativo sem celular!). |
| **Boost (`bar`), Pressão Óleo (`bar`), Rail HPFP (`bar`)** | `DME` / `PT-CAN` (ou OBD2 BLE opcional) | Protocolo v3 **`68 bytes`** (`kTelFlagOilPressValid`, `kTelFlagRailPressValid`, `kTelFlagGForceValid`, `kTelFlagNightMode`); exibe `--` com elegância se indisponível sem OBD2. |

### 1.7 Ciclo Térmico Automático (`WARMUP → ACTIVE → COOLDOWN → READY_OFF`)

100% passivo e baseado nos sensores nativos (`óleo`, `água`, `RPM`, `velocidade`, marcha `P`/`R` do ZF8 — zero escrita em módulo e fallback automático para `ACTIVE` se algum sensor não responder):

| Fase (`CockpitPhase`) | Condição de Entrada | Tela Exibida | Comportamento / Saída |
| :--- | :--- | :--- | :--- |
| **`WARMUP`** *(Aquecendo)* | Ao ligar com `óleo < 75°C` | **Óleo + Água** com barra Azul Gelo `#38BDF8` → Branco Gelo `#D8E2EC` → Verde `#22C55E` + **limite dinâmico de RPM** (`< 55°C`: **3.000 RPM**, `55–74°C`: **3.500 RPM**) | Ao atingir `75°C`, libera automaticamente **Potência & Torque** (`ACTIVE`). Botão discreto **`Pular →`** sempre disponível. |
| **`ACTIVE`** *(Normal)* | `óleo ≥ 75°C` ou partida já quente | Cockpit normal de **Performance / Chassi / Diagnóstico** | Em movimento (`> 20 km/h`), armazena memória térmica dos últimos **3 min**: moderado (`103–111°C` → `30s`) ou forte (`≥ 112°C` ou `boost ≥ 0.9 bar` → `60s`). |
| **`COOLDOWN`** *(Em `P`)* | Engata **`P`** (`0 km/h`, motor ligado) com memória térmica `> 0s` | **Arco radial regressivo (`30s` / `60s`)** protegendo o óleo da turbina **`TD04L`** + Óleo, Água, RPM e Pressão | Uso leve na cidade (`≤ 102°C`): **`0s`** (não aparece). Se sair de `P` ou engatar **`R`**, sai **na hora** (prioridade absoluta da câmera de ré/PDC). |
| **`READY_OFF`** *(Liberado)* | Contagem regressiva zera ainda em `P` | Arco cheio verde + **`✓ OK PARA DESLIGAR O MOTOR`** | Mantém até desligar o carro ou sair de `P`. |

---

## 2. Fluxogramas de Arquitetura, Sequência e Estados

### 2.1 Arquitetura Ponta-a-Ponta (Carro-Primeiro + Sync PC)

```mermaid
flowchart LR
    subgraph CAR["BMW 320i F30 (Barramentos Internos)"]
        V["MOST FBlock 0x05 (Vehicle: Potencia, Torque, Consumo, Oleo)"]
        CDS["CDS driving.mode / DSC (via libNbtAad.so -> g_driveMode)"]
        Z["MOST FBlock 0xE5 (ZBE Touchpad, MENU, Botao 8 / OPTION)"]
        M["MOST FBlock 0x15 (MFL Volante: PTT Voz)"]
        OBD["OBD2 BLE / ENET Opcional (DME MEVD17.2.9)"]
    end

    subgraph QNX["nbt-aad Custom Daemon (QNX 6.5.0 hu-omap — Funciona SEM Celular)"]
        DEC["Decodificadores MOST (telemetry_protocol.hpp)"]
        ZBE["ZbeGestureSynthesizer (zbe_gestures.hpp)"]
        MH["Atalhos Fisicos (MENU 2s / Botao 8 / OPTION 1.5s)"]
        HEALTH["N20HealthAnalyzer C++ + Logger RAM->RW (/mnt/share/aa-logs <= 5 MB)"]
        OSD["QNX Surface 1282 (1280x480 Nativo / 1208x480 AA / Split 244x480)"]
        CH18["AA Canal 18 (AA_CH_LOCAL_MEDIA)"]
    end

    subgraph PHONE["Samsung S25+ (Companion, Sync & Exportador PC)"]
        UDP["UdpTelemetryBridge (UDP 52780 + bindWifiNetwork)"]
        SYNC["Sync HTTP/TCP 52790 (Puxa Logs CSV/JSON do QNX)"]
        MERGE["TelemetryCsvExporter (Funde QNX + IMU + DME MEVD17.2.9)"]
        APP["BMW M Telemetry (Config, Perfis N20, CarAppService IOT)"]
        MBS["MediaBrowserService + ContentProvider (512x512, ZERO AudioFocus)"]
        SPOT["Spotify / Deezer (AudioFocus Livre e Intacto)"]
    end

    PC["PC (Excel / Datazap.me — Analise Pos-Viagem)"]

    V --> DEC
    CDS --> DEC
    Z --> ZBE
    Z --> MH
    M --> QNX
    DEC --> HEALTH
    HEALTH --> OSD
    DEC --> CH18
    DEC -->|"UDP 52780 (5-10 Hz)"| UDP
    HEALTH -->|"HTTP/TCP 52790"| SYNC
    OBD -.->|"Correcao Cyl 1-4, AFR, STFT/LTFT, WGDC, IAT"| MERGE
    UDP --> APP
    SYNC --> MERGE
    MERGE -->|".CSV Unificado"| PC
    APP -->|"Comando UDP (Modo / Ganho ZBE)"| DEC
    APP --> MBS
    ZBE -->|"TouchContact (1D Pan / 2D Pinca)"| CH18
    SPOT -.->|"Audio e Card Livre"| QNX
```

### 2.2 Sequência — Modo Autônomo (Sem Celular) + Sync para S25+ e PC

```mermaid
sequenceDiagram
    participant C as "BMW F30 (MOST / CDS)"
    participant N as "nbt-aad QNX (Surface 1282)"
    participant T as "Samsung S25+ (Companion)"
    participant S as "Spotify / Radio FM"
    participant P as "PC (Excel / Datazap.me)"

    Note over C,S: Cenario A — 100% Autonomo (Sem celular pareado)
    S->>N: Radio FM / Bluetooth segue tocando normalmente
    C->>N: Frames Potencia/Torque/RPM/Oleo/Pneus/Bateria
    N->>N: Atualiza Buffer RAM (/dev/shmem/nbt-tel-live.csv)
    Note right of N: Usuario segura Botao 8 / OPTION (1.5s) -> Abre 1280x480
    Note right of N: Gira ZBE (Pag 1 <-> 2 <-> 3) | Re/PDC oculta na hora
    N->>N: Fim da viagem -> flush rotativo em /mnt/share/aa-logs (<= 5 MB)

    Note over N,P: Cenario B — Quando o Samsung S25+ conecta (Wi-Fi 172.16.224.x)
    N->>T: Streaming UDP 52780 + Sync HTTP/TCP 52790 (viagens salvas)
    T->>T: Funde log QNX + G-Meter IMU + DME OBD2 opcional (Cyl 1-4)
    T-->>P: Exporta .CSV pronto para Excel / Datazap.me
    Note over T,S: Regra ZERO AudioFocus: T jamais interrompe a musica
```

### 2.3 Máquina de Estados — Touchpad ZBE & Botão `MENU` Hold 2s

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Deadzone1D: "1 dedo toca (fingers == 1)"
    Deadzone1D --> Idle: "Levanta dedo (fingers == 0)"
    Deadzone1D --> Pan1D: "Deslocamento >= deadzone"
    Pan1D --> Pan1D: "Move 1 dedo (TouchContact id=0)"
    Pan1D --> Pinch2D: "2o dedo encosta (re-ancora baseline)"
    Pan1D --> Release: "fingers == 0 (envia UP)"

    Idle --> Pinch2D: "2 dedos tocam (fingers == 2)"
    Pinch2D --> Pinch2D: "Abre/fecha pinca (2 contatos simetricos)"
    Pinch2D --> Release: "Reduz para 1 ou 0 dedos (sem dedo preso)"
    Release --> Idle

    state "MENU Hold (iDrive em primeiro plano)" as MH {
        MIdle --> MHeld: "MENU down (!inputToPhone)"
        MHeld --> MIdle: "MENU up (< 2000 ms) ou cancel"
        MHeld --> MFired: "elapsed >= NBT_MENU_HOLD_MS (2000 ms)"
        MFired --> MIdle: "Dispara g_showReq = 1 -> Abre AA"
    }
```

---

## 3. Mapa Completo do Aplicativo (Sitemap & Telas)

```mermaid
flowchart TD
    ROOT["BMW M Telemetry (Carro-Primeiro + Companion)"]
    ROOT --> HU["IHM Nativa BMW (QNX Surface 1282 — Sem Celular)"]
    ROOT --> PH["Samsung S25+ (Companion, Sync & Exportador PC)"]

    HU --> H1["Atalho Fisico: Botao 8 / OPTION 1.5s (Auto-hide Re/PDC)"]
    HU --> H2["Pag 1: PERFORMANCE (1280x480 | 1208x480 AA)"]
    HU --> H3["Pag 2: CHASSI & MOTOR (Pneus, Rail, Tanque, Bateria)"]
    HU --> H4["Pag 3: DIAGNOSTICO (Score N20, Alertas, 7 Viagens)"]
    HU --> H5["Gravacao Local: RAM -> /mnt/share/aa-logs (rotacao <= 5 MB)"]

    PH --> P1["1. Cockpit Ao Vivo & Card Coolwalk (ZERO AudioFocus)"]
    PH --> P2["2. Motor N20 & Unidades (Stock / Stage 1 / 2 / Custom)"]
    PH --> P3["3. Controles iDrive F30 (ZBE Touchpad & MENU Hold)"]
    PH --> P4["4. Sync Logs QNX (:52790) & G-Meter IMU"]
    PH --> P5["5. Merge OBD2 DME MEVD17.2.9 (Cyl 1-4, AFR, STFT/LTFT)"]
    PH --> P6["6. Exportador .CSV -> PC (Excel / Datazap.me)"]
```

### Detalhamento Funcional por Módulo
- **IHM Nativa BMW (sem celular):** roda 100% dentro do `nbt-aad` (QNX `hu-omap`, Surface `1282`). Abrir/fechar pelo **botão `8` ou `OPTION` (1,5s)**, alternar páginas `1 ↔ 2 ↔ 3` pelo **knob giratório ZBE** (somente em Tela Cheia!), fechar com **`BACK`** e ocultar imediatamente ao engatar **Ré / PDC**. Grava histórico em RAM e só persiste no encerramento da viagem em `/mnt/share/aa-logs/`.
- **S25+ / Tela 1 — Cockpit Ao Vivo & Card Coolwalk:** espelha os indicadores via UDP `52780` (`bindWifiNetwork`), serve o card `512×512` ao lado do Waze/Maps (`ZERO AudioFocus`) e alterna modos na tela da BMW.
- **S25+ / Tela 2 — Motor N20 & Unidades:** ajusta o **100% da escala** das barras Branco Gelo → M Tricolore (`Stock 184/270`, `Stage 1 260/400`, `Stage 2 300/450` ou `Custom`) e combustível ActiveFlex (`GAS`/`ETA`).
- **S25+ / Tela 3 — Controles iDrive F30:** calibra ganho de arraste (1 dedo), zoom (2 dedos), deadzone e tempo do `MENU` segurado (`2000 ms`).
- **S25+ / Tela 4 — Sync, Merge DME & Exportador PC:** puxa as viagens salvas pelo QNX via HTTP/TCP `52790`, funde automaticamente com o acelerômetro do S25+ (`g_lat`/`g_lon`) e com leituras opcionais OBD2 BLE/ENET da **DME N20 (`MEVD17.2.9`)**, e gera `.csv` pronto para **Excel** ou **Datazap.me**.

---

## 4. Datalog Avançado & Exportação `.csv` para Análise no PC (`Excel` / `Datazap.me`)

Implementado em `TelemetryCsvExporter.kt` (separador `,`, decimal `.` `Locale.US`, 52 colunas incluindo `fuel_type` e `iat_delta_c`). Os dados ficam divididos em **3 grupos transparentes** — colunas sem fonte ativa saem vazias sem quebrar o gráfico no Datazap/Excel:

### 4.1 Os 3 Grupos de Colunas do `.csv`

| Grupo | Fonte | Colunas Exportadas |
| :--- | :--- | :--- |
| **Grupo A — 100% Nativo QNX** *(sem celular e sem OBD2)* | `nbt-aad` (`MOST` / `CDS`) | `timestamp_ms`, `trip_id`, `fuel_type`, `drive_mode`, `dsc_mode`, `rpm`, `speed_kmh`, `gear`, `power_cv`, `torque_nm`, `oil_temp_c`, `coolant_temp_c`, `outside_temp_c`, `avg_cons_kml`, `fuel_l`, `range_km`, `battery_v`, `tire_fl..rr_psi`, `tire_fl..rr_c`, `health_score` *(+ `warmup_sec_to_85c`, `cold_oil_rpm_events`, `best_0_100` e `best_60_120` no resumo JSON da viagem)* |
| **Grupo B — Bônus S25+ IMU** *(sem OBD2)* | Acelerômetro do Samsung S25+ | `g_lat`, `g_lon` |
| **Grupo C — Datalog Profundo DME N20 (`MEVD17.2.9`)** *(OBD2 BLE/ENET opcional no S25+)* | DME N20 fundido no mesmo `.csv` | **Ignição:** `ign_corr_cyl1_deg` .. `ign_corr_cyl4_deg`, `ign_timing_deg` · **Mistura/Flex:** `afr_lambda`, `stft_pct`, `ltft_pct` · **Turbo/Admissão:** `boost_target_bar`, `boost_actual_bar`, `wgdc_pct`, `iat_c`, **`iat_delta_c`** · **Combustível/Óleo:** `hpfp_target_bar`, `hpfp_actual_bar`, `oil_press_bar` · **Carga/Falhas:** `misfire_cyl1..4`, `pedal_pct`, `throttle_pct`, `load_actual_pct`, `dtc_count` |

### 4.2 O que Procurar ao Abrir o Log no PC (Referência N20 ActiveFlex)

| Parâmetro no CSV | Faixa Saudável | Sinal de Atenção (Investigar) | Causa Provável no N20 |
| :--- | :--- | :--- | :--- |
| **`ign_corr_cyl1..4_deg`** | `0.0°` a `-2.0°` | **Puxadas `≤ -3.0°`** repetidas (ou 1 cilindro sempre pior) | Combustível ruim/octanagem baixa, velas/bobinas cansadas, detonação |
| **`stft_pct` / `ltft_pct`** | `-8%` a `+8%` | Fora de `±12%` constante | Vazamento de vácuo/boost, bico injetor, ou adaptação ActiveFlex |
| **`boost_target` vs `actual`** | Desvio `< 0.10 bar` | Real bem abaixo do alvo com `wgdc_pct` alto | Vazamento no charge pipe/intercooler ou wastegate fatigada |
| **`iat_c`** (Admissão) | `≤ ambiente + 20°C` | Subindo rapidamente `> 55°C` | *Heatsoak* do intercooler original em puxadas seguidas |
| **`hpfp_target` vs `actual`** | Acompanha alvo (~`50–200 bar`) | Queda súbita em alta carga (`> 4.500 RPM`) | Bomba de alta pressão (HPFP) perdendo vazão |
| **`oil_press_bar`** (quente) | `≥ 1.5 bar` acima de `1.000 RPM` | `< 1.2 bar` com óleo `≥ 80°C` | Bomba de óleo, filtro ou viscosidade comprometida |
| **`misfire_cyl1..4`** | `0` em todas as amostras | `≥ 1` repetido no mesmo cilindro | Bobina/vela (trocar de posição para confirmar) ou bico |
| **`afr_lambda`** (WOT) | `~0.80–0.88` (rico seguro) | `> 0.95` em pé fundo com boost | Mistura pobre perigosa em carga alta |

### 4.3 Acesso Direto à DME `0x12` sem Cabo OBD2 (Sondagem FEM/ZGW HSFZ `TCP 6801`)

- **Topologia real na F30:** a porta OBD2 e o NBT Evo (`dwc0`) compartilham o mesmo **switch Ethernet OABR interno no módulo FEM/ZGW**, que roteia o protocolo **HSFZ/DoIP (`TCP 6801`)** para o barramento **PT-CAN** (onde está a **DME `0x12` / `MEVD17.2.9`**). No backup real do firewall da central (`pf_OBD_dwc0.conf.raw`), a porta **`6801/tcp` já é liberada de fábrica** nos dois sentidos (`pass quick on $obd_if proto tcp from any to any port 6801 keep state`).
- **Cenário 1 — Gateway libera sem cabo OBD2 (melhor caso):** o `nbt-aad` abre conexão **HSFZ (`TCP 6801`)** direto para o FEM/ZGW usando **estritamente UDS somente-leitura** (`0x22 ReadDataByIdentifier` e `0x19 ReadDTCInformation`), trazendo **misfires, correção por cilindro (`C1–C4`), boost alvo/real, HPFP, pressão de óleo, IAT, AFR, STFT/LTFT e DTCs** nativamente na tela da BMW — sem dongle OBD2 e sem celular.
- **Cenário 2 — Trava de segurança do FEM/ZGW:** se o firmware do FEM exigir o resistor de ativação (`511 Ω`, pino 8 da porta OBD2) ou bloquear ECUs internas atuando como tester `0xF4`, o fallback limpo continua sendo um adaptador **OBD2 BLE/Wi-Fi** no Samsung S25+, fundindo os mesmos dados no `.csv`.
- **Política de segurança (zero conflito):** a sondagem/leitura UDS fica **100% read-only (`0x22`/`0x19`)**, ativada **sob demanda** (apenas ao abrir a Pág. 3 / Datalog DME) e encerrando a sessão imediatamente ao fechar, para nunca interferir em ISTA, BimmerLink ou BimmerCode.
