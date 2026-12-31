# QNX Protocol & iDrive Input Modules (`nbt-aad` / QNX 6.5.0 `armv7le`)

Estes arquivos C++98 (sem alocação em heap, testáveis em host e compatíveis com GCC 4.4.2 / QNX SDP 6.5.0) integram-se ao fork de [`Sq00ky/Supra-iDrive6-Android-Auto`](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto) (`milestone-7/src/car/`).

## Arquivos
- `f30_most_telemetry.hpp` — Decodificador **validado ao vivo na BMW 320i F30 (N20B20)** para os canais MOST `FB=05/00`: `0xCD0` (RPM `uint16_be/4`, 10 Hz), `0xC7B` (Sport Displays Torque/Potência, 10 Hz), `0xCB8` (Água/Óleo `raw-48°C`), `0x228` (ZF8), `0x622/623/624` (G-Meter 3 eixos nativo centrado em `0x8000`).
- `telemetry_protocol.hpp` — Protocolo binário v3 (**68 bytes**, alinhamento natural ARMv7, `encodeTelemetryPacket`/`decodeTelemetryPacket` via `memcpy`, portas **`52780/udp`** e **`52790/tcp`** dentro da faixa `49512:65535` já liberada no `pf.conf` em `uap0`).
- `zbe_gestures.hpp` — Máquina de estados para o touchpad capacitivo ZBE do iDrive: arraste com 1 dedo (pan re-ancorado sem salto), pinça com 2 dedos (zoom em centro configurável Coolwalk-safe) e cooldown de `150 ms` na transição `2 → 1` dedo.
- `menu_hold.hpp` — Detector de `MENU` segurado (`NBT_MENU_HOLD_MS`, padrão `2000 ms`) enquanto o iDrive está em primeiro plano para abrir o Android Auto.
- `tests/` — Testes unitários em C++ (`test_f30_most_telemetry.cpp`, `test_telemetry_protocol.cpp`, `test_zbe_gestures.cpp`).

## Licença
Estes arquivos interoperam com e derivam da estrutura do projeto **NBT-AAD (`Sq00ky/Supra-iDrive6-Android-Auto`)** e permanecem sob a licença **`PolyForm-Noncommercial-1.0.0`** (`Copyright (c) 2026 nanaisu - NBT-AAD`, uso estritamente não-comercial).
