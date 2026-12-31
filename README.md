<p align="right">
  <strong>🇺🇸 English</strong> &nbsp;|&nbsp; <a href="README.pt-BR.md">🇧🇷 Português (Brasil)</a>
</p>

# ///M TELEMETRY — BMW F30 (NBT Evo iDrive 6)

> **OEM BMW M Performance-style Telemetry + N20 Preventive Diagnostics + PC CSV Datalogger** running **100% natively on the 8.8" (`1280×480`) iDrive 6 screen — with or without a paired phone** — and seamlessly integrated with **wireless Android Auto without ever pausing your music (`ZERO AudioFocus`)**.

![BMW F30 N20](https://img.shields.io/badge/BMW-F30%20320i%20N20B20-008AC9?style=for-the-badge)
![NBT Evo ID6](https://img.shields.io/badge/Head%20Unit-NBT%20Evo%20iDrive%206-003D78?style=for-the-badge)
![AudioFocus](https://img.shields.io/badge/Audio-ZERO%20AudioFocus-22C55E?style=for-the-badge)
![Live Demo](https://img.shields.io/badge/Live%20Demo-Try%20in%20Browser-E22718?style=for-the-badge&link=https://luckmita.github.io/bmw-f30-m-telemetry/)

### 👉 [Launch Live Interactive Simulator (GitHub Pages)](https://luckmita.github.io/bmw-f30-m-telemetry/)

---

## Live UI Gallery (`1280×480` OEM Layout)

### 1. Full-Screen M Cockpit · Page 1 — Performance
Slanted segmented BMW OEM-style gauges (**Ice White `#D8E2EC` → M Tricolore `#008AC9 → #1D63B8 → #E22718`**), giant RPM with Shift-Light, ZF8 gear, real bus speed, power, torque, radial **Boost (`bar`)** arc, and N20 oil / coolant temperatures.

![Page 1 — Performance](docs/assets/screen-1-performance.png)

### 2. Full-Screen M Cockpit · Page 2 — Chassis & Engine
Radial **Oil Pressure** gauge, **HPFP Rail Pressure** bar (N20 direct injection), F30 chassis with **4-wheel TPMS (RDC `psi + °C` or RPA ABS)**, **2D G-Meter**, fuel tank / range, and **AGM / IBS battery voltage**.

![Page 2 — Chassis & Engine](docs/assets/screen-2-chassis.png)

### 3. Full-Screen M Cockpit · Page 3 — N20 Diagnostics & Health
Passive preventive health engine calibrated for the **BMW N20 ActiveFlex + IBS**: **Health Score (`0–100`)**, 4 subsystem monitors, smart alerts (thermostat curve, cold-oil RPM protection, AGM/cranking voltage, tires, DTCs), **7-trip history chart**, and automatic **`0–100` / `60–120 km/h`** performance timer.

![Page 3 — N20 Diagnostics & Health](docs/assets/screen-3-diagnostics.png)

### 4. Coolwalk Side Card Mode (Waze + M Telemetry · ZERO AudioFocus)
Replaces the Android Auto side media tile (or runs as a dedicated **`244×480` QNX Split-Screen** alongside Waze + Spotify) **without ever stealing AudioFocus from Spotify, Deezer, YouTube Music, or BMW FM Radio**.

![Coolwalk Side Card Mode](docs/assets/screen-4-coolwalk.png)

---

## Key Features

- **100% Native on the Head Unit (NO Phone Required):** renders directly on QNX Surface `1282` inside `nbt-aad` — in **Full-Screen `1280×480`** (3 pages controlled via the iDrive ZBE rotary knob) or in the **Native iDrive 6 Right Split-Screen (`444×426`)** next to BMW's built-in GPS while FM Radio or Bluetooth audio keeps playing.
- **Automatic Thermal Lifecycle (`Warm-Up → Active → Park Cool-Down → Safe to Shut Off`):**
  - On cold start (`oil < 75°C`), prioritizes **Oil + Coolant** with a **dynamic RPM limit** (`3,000` / `3,500 RPM`, BMW M3/M4 style) and automatically transitions to Power & Torque once warmed up.
  - When shifting ZF8 to **`P`** after hard driving, displays a **radial cool-down countdown (`30s` / `60s`)** to protect the **`TD04L` turbocharger oil line** — and **instantly hides when shifting to Reverse (`R`) / PDC**.
- **Auto Night Dimmer & 3.5s Peak Hold:** dims Surface `1282` to ~72% automatically when headlights turn on and holds peak markers for 3.5 seconds before smooth decay.
- **PC Datalogging (`.csv`, 52 columns):** exports Excel & **[Datazap.me](https://datazap.me/)**-ready logs including `fuel_type` (`GAS`/`ETA`), `iat_delta_c` (intercooler heatsoak), and optional deep **DME `MEVD17.2.9`** channels (**per-cylinder ignition timing corrections `Cyl 1–4`**, AFR/Lambda, STFT/LTFT, WGDC, HPFP target vs. actual, and misfire counters).

---

## Prerequisites

To install wireless native **Android Auto** and **BMW M Telemetry** on a **BMW NBT Evo (iDrive 6)** head unit:

1. **Compatible Head Unit:** BMW **NBT Evo (iDrive 6)** with `8.8"` (`1280×480`) widescreen display — calibrated for **BMW F30 320i (N20B20 2.0T, ZF8)** and adaptable to other F-series NBT Evo vehicles.
2. **Active Apple CarPlay (`S6CP`) + Wi-Fi Antenna *(Strongly Recommended)*:**
   - Enables the native head-unit Wi-Fi AP (`uap0`) for clean, seamless wireless Android Auto & telemetry streaming.
   - *(Vehicles without factory CarPlay can still use USB or Wi-Fi Direct, though `S6CP` + Wi-Fi antenna provides the cleanest factory-like experience.)*
3. **ENET Cable (OBD2 → RJ45)** plugged directly into a Windows/Mac/Linux Ethernet port (set to **automatic DHCP**, no active VPN interfering with `169.254.x.x`).
4. **Temporary SSH Unlock:** BMW locks SSH from the factory; use **[Bavarian SSH](https://ssh.bavarian-aa.uk/)** to safely enable temporary SSH access.
5. **Base Wireless Android Auto (`NBT-AAD`):** this project builds on top of **[`Sq00ky/Supra-iDrive6-Android-Auto`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)** (`NBT-AAD`).

---

## Step-by-Step Setup Guide

> **⚠️ MANDATORY ANTI-BRICK SAFETY NOTICE:** Never write to `/fs/sda0` without first taking a **byte-exact backup** of your original firewall files (`pf*.conf`) and system inventory, ensuring stable power (**engine running** or automotive battery tender), and testing custom binaries from RAM (`/dev/shmem/`) first. Proceed at your own risk.

### Step 1 — Unlock Temporary SSH on NBT Evo
1. Turn on the car (engine/ignition ON; close any other OBD/diagnostic software).
2. Connect your **ENET cable** to the OBD2 port and laptop Ethernet port (wait for `169.254.x.x` link-local IP).
3. Run **[Bavarian SSH](https://ssh.bavarian-aa.uk/)** to unlock temporary SSH on `hu-omap` / `hu-jacinto`.

### Step 2 — Take a Mandatory Pre-Install Backup
Connect via `ssh` and copy your original `pf.conf`, `pf_OBD_dwc0.conf`, `pf_OBD_dwc0_bolo.conf`, and partition inventory to your laptop before writing anything to `/fs/sda0`. **Never skip this step.**

### Step 3 — Install Native Wireless Android Auto (`NBT-AAD`)
Choose either option to install the `NBT-AAD` base:
- **Automated Installer (Easiest):** use **[TurboCode NBT EVO Android Auto Installer](https://turbocode.shop/nbt-evo-android-auto/)** (installs `NBT-AAD`, the `libNbtAad.so` iDrive plugin, and TCP `5277` firewall rules).
- **Manual Install (`ssh`/`scp`):** download the latest official release from **[`Sq00ky/Supra-iDrive6-Android-Auto/releases`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/releases)** and follow its install guide.

Reboot the head unit and pair your phone over BMW's CarPlay Wi-Fi — native wireless Android Auto is now running!

### Step 4 — Clone & Apply BMW M Telemetry
```bash
git clone https://github.com/Luckmita/bmw-f30-m-telemetry.git
cd bmw-f30-m-telemetry
```
1. **Try in browser:** open [`docs/index.html`](docs/index.html) or use the [Live Interactive Demo](https://luckmita.github.io/bmw-f30-m-telemetry/).
2. **QNX Modules (`qnx-protocol/`):** integrate the C++98 headers (`telemetry_protocol.hpp` v3 `68 B`, `zbe_gestures.hpp`, `menu_hold.hpp`) into your `Supra-iDrive6-Android-Auto` fork (`milestone-7/src/car/`), compile with the QNX 6.5.0 (`armv7le`) toolchain, and test from RAM (`/dev/shmem/nbt-aad-test`) first.
   - **Zero extra firewall edits required:** ports **`52780/udp`** (telemetry) and **`52790/tcp`** (log sync) sit inside the `49512:65535` range already permitted by factory `pf.conf` on `uap0`.
3. **Android Companion App (`android/`):** open [`android/`](android/) in Android Studio (or Gradle CLI). Enable **Unknown sources** inside Android Auto Developer Settings on your phone.

---

## The 5 Display Modes

| Mode | Resolution | Phone Needed? | Highlights |
| :--- | :--- | :---: | :--- |
| **1. Full-Screen M Cockpit (3 Pages)** | `1280×480` (Native) or `1208×480` (AA) | **No** | Performance · Chassis & Engine · N20 Diagnostics |
| **2. Native iDrive 6 Side Split-Screen** | `~812px` BMW GPS + **`444×426`** QNX | **No** | Native BMW GPS left + M Telemetry right + FM/BT audio intact |
| **3. Dedicated M Split-Screen (AA)** | `1036×480` AA + **`244×480`** QNX | Yes | Waze/Maps + Spotify Card + M Telemetry simultaneously |
| **4. Coolwalk Side Card** | `400×456` (AA Media Slot) | Yes | Dynamic `512×512` art via `ContentProvider` (`ZERO AudioFocus`) |
| **5. Compact HUD Pill** | `470×54` (Top Right) | **No** | Minimal glanceable bar (`cv · Nm · km/L · °C · Mode`) |

---

## PC Datalogging (`.csv` for Excel & Datazap.me)

[`TelemetryCsvExporter.kt`](android/app/src/main/java/com/bmw/f30telemetry/export/TelemetryCsvExporter.kt) exports a 52-column `Locale.US` `.csv` organized into 3 clear groups:
- **Group A (100% Native QNX — No Phone / No OBD2):** `rpm`, `speed_kmh`, `gear`, `power_cv`, `torque_nm`, `oil_temp_c`, `coolant_temp_c`, `outside_temp_c`, `avg_cons_kml`, `fuel_type`, `fuel_l`, `range_km`, `battery_v`, `tire_fl..rr_psi`, `tire_fl..rr_c`, `health_score`.
- **Group B (Phone IMU Bonus):** `g_lat`, `g_lon`.
- **Group C (Deep DME `MEVD17.2.9` via HSFZ/OBD2):** `ign_corr_cyl1..4_deg`, `ign_timing_deg`, `afr_lambda`, `stft_pct`, `ltft_pct`, `boost_target_bar`, `boost_actual_bar`, `wgdc_pct`, `iat_c`, `iat_delta_c`, `hpfp_target_bar`, `hpfp_actual_bar`, `oil_press_bar`, `misfire_cyl1..4`, `pedal_pct`, `throttle_pct`, `load_actual_pct`, `dtc_count`.

See full Mermaid architecture diagrams, real N20 thermal/IBS thresholds, and technical specs in **[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)**.

---

## Repository Layout

```text
bmw-f30-m-telemetry/
├── README.md                    # English landing page, screenshots & setup guide
├── README.pt-BR.md              # Versão completa em Português (Brasil)
├── LICENSE                      # MIT License (with third-party notice)
├── docs/
│   ├── index.html               # Interactive simulator (GitHub Pages)
│   ├── ARCHITECTURE.md          # Full blueprint, Mermaid diagrams & N20 thresholds
│   └── assets/                  # Real screenshots + 1280x640 Social Preview banner
├── android/                     # Kotlin Companion App (UDP v3, N20HealthAnalyzer, CSV Exporter)
└── qnx-protocol/                # C++98 v3 binary protocol (68 B), ZBE touchpad & MENU Hold
```

---

## Credits & Licenses

- **Android Companion App, Interactive Simulator & Docs (`android/`, `docs/`):** licensed under the **MIT License** (see [`LICENSE`](LICENSE)).
- **QNX C++ Integration Modules (`qnx-protocol/`):** interoperate with **[Sq00ky/Supra-iDrive6-Android-Auto](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)** (`NBT-AAD`, Copyright © 2026 `nanaisu`) and remain governed by **`PolyForm-Noncommercial-1.0.0`** (strictly non-commercial use).
- Not affiliated with or endorsed by BMW AG.
