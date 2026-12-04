# 7. Budowanie, wgrywanie, debug

## 1. Wymagania

- **VS Code** z rozszerzeniem **PlatformIO IDE** (rekomendacja jest w [.vscode/extensions.json](../.vscode/extensions.json)).
- Kabel USB-C **z liniami danych** (sam kabel do ładowania nie wystarczy).
- Windows: sterowniki instalują się same (urządzenie Arduino `2341:0070` i port ESP32-S3 `303A:1001`).

Pierwszy build pobiera platformę `espressif32`, framework Arduino (pakiet 4.20017, Arduino core 2.0.17) i biblioteki.
Trwa to kilka minut.

## 2. Konfiguracja PlatformIO

[platformio.ini](../platformio.ini), środowisko `nano_esp32`:

| Ustawienie | Wartość | Po co |
|---|---|---|
| `board` | `arduino_nano_esp32` | definicja płytki (16 MB flash, PSRAM, przeliczanie pinów, TinyUSB) |
| `framework` | `arduino` | |
| `build_unflags` / `build_flags` | `-std=gnu++11` → `-std=gnu++17` | kod używa `inline constexpr` |
| `build_flags` | `-DCORE_DEBUG_LEVEL=3` | komunikaty frameworka ESP32 do poziomu INFO |
| `monitor_speed` | 115200 | prędkość monitora |
| `upload_protocol` | `custom` | wgrywanie naszym skryptem zamiast DFU |
| `extra_scripts` | `tools/pio_upload_esptool.py` | podpina skrypt wgrywania |
| `lib_deps` | RF24, ESPAsyncWebServer | |
| `lib_ldf_mode` | `deep+` | wykrywanie zależności bibliotek przez `#if` |

**Czego tu celowo nie ma** (patrz [rozdz. 10](10_dziennik_decyzji.md)):

- `-DARDUINO_USB_MODE=1` i `-DARDUINO_USB_CDC_ON_BOOT=1`: wyłączały normalny tryb USB płytki i płytka znikała z komputera,
- `board_build.partitions = default_8MB.csv`: płytka ma 16 MB i fabryczną tablicę partycji.

Flagi dodawane przez samą definicję płytki: `ARDUINO_NANO_ESP32`, `BOARD_HAS_PIN_REMAP`, `BOARD_HAS_PSRAM`,
`ARDUINO_USB_CDC_ON_BOOT=1`, `ARDUINO_USB_DFU_ON_BOOT=1`, `ARDUINO_RUNNING_CORE=1`, `ARDUINO_EVENT_RUNNING_CORE=1`.

## 3. Najczęstsze polecenia

| Cel | VS Code (pasek PlatformIO) | Terminal |
|---|---|---|
| zbudowanie | ✓ Build | `pio run` |
| wgranie | → Upload | `pio run -t upload` |
| wgranie i logi od startu | — | `pio run -t upload -t monitor` |
| monitor portu | 🔌 Serial Monitor | `pio device monitor` |
| lista urządzeń | — | `pio device list` |
| wyczyszczenie buildu | 🗑 Clean | `pio run -t clean` |

Jeśli `pio` nie jest rozpoznawane w zwykłym terminalu, użyj terminala PlatformIO albo pełnej ścieżki
`%USERPROFILE%\.platformio\penv\Scripts\pio.exe`.

Ostrzeżenia `'void AsyncClient::close(bool)' is deprecated` pochodzą z biblioteki ESPAsyncWebServer. Są nieszkodliwe.

## 4. Wgrywanie

### Jak to działa

Standardowe wgrywanie Nano ESP32 przez DFU **nie działa** z tym firmware.
Przed wgraniem PlatformIO wysyła „1200 bps touch”, a płytka przechodzi wtedy w **tryb programowania ROM** ESP32-S3
(`303A:1001`) zamiast w Arduino DFU (`2341:0070`). Kończy się to błędem `No DFU capable USB device available`.

Dlatego używamy własnego skryptu [tools/upload_nano_esp32.py](../tools/upload_nano_esp32.py),
podpiętego przez [tools/pio_upload_esptool.py](../tools/pio_upload_esptool.py):

```mermaid
flowchart TD
    A["pio run -t upload"] --> B{"Płytka w trybie<br/>programowania (303A)?"}
    B -- tak --> E
    B -- nie --> C{"Płytka działa<br/>jako Arduino (2341)?"}
    C -- nie --> X["Błąd: płytki nie ma na USB<br/>+ instrukcja B1 → GND"]
    C -- tak --> D["1200 bps touch<br/>czekanie do 15 s na port 303A"]
    D --> E["esptool: zapis firmware.bin<br/>pod 0x10000 i 0x310000"]
    E --> F["reset, czekanie do 15 s<br/>na port aplikacji (2341)"]
    F --> G["„firmware running, serial log on COMx”"]
```

- Port jest wykrywany po identyfikatorze USB, więc nie trzeba go podawać. Podany ręcznie (`--upload-port COMx`)
  też zadziała.
- Zapisywany jest **tylko program**, do obu slotów aplikacji. Bootloader Arduino, tablica partycji i partycja
  awaryjna `factory` zostają nietknięte.
- Prędkość zapisu: 921 600 bodów. Pełne wgranie trwa ok. 20–25 s.

Przykładowy wynik:

```
[upload] 1200 bps touch on COM4 -> reboot into download mode
[upload] (port closed during touch: ... PermissionError ...)   ← normalne
[upload] download mode on COM3
Hash of data verified.
Hash of data verified.
[upload] firmware running, serial log on COM4
```

### Ręczne wgranie esptoolem (gdy PlatformIO nie jest dostępne)

```
python %USERPROFILE%\.platformio\packages\tool-esptoolpy\esptool.py --chip esp32s3 --port COM3 --baud 921600 ^
  --before default_reset --after hard_reset write_flash -z 0x10000 .pio\build\nano_esp32\firmware.bin ^
  0x310000 .pio\build\nano_esp32\firmware.bin
```

### Odzyskiwanie płytki

Gdy płytka nie pojawia się na USB albo program się zawiesza:

1. **Dwukrotne szybkie naciśnięcie RST.** Metoda zalecana przez Arduino. U nas płytka pokazała się wtedy jako port
   ESP32-S3 (`303A:1001`). Skrypt obsługuje oba przypadki, wystarczy uruchomić Upload.
2. **Zawsze skuteczne:** połącz pin **B1 z GND**, naciśnij **RST**, rozłącz B1. Uruchamia to bootloader zapisany na stałe
   w układzie (tryb programowania ROM). Potem Upload.

## 5. Logi

### Format

```
[   12.345] I SYS  : mode: Ready -> Manual
 └─ czas od startu [s.ms]
            └─ poziom: D debug, I info, W ostrzeżenie, E błąd
              └─ tag (moduł), do 5 znaków
                     └─ treść
```

- Wyjście: `Serial`, czyli USB CDC, 115200 (prędkość nie ma znaczenia dla USB, ale monitor musi być ustawiony).
- Długość treści: do 191 znaków. Dłuższa zostanie ucięta.
- Makra: `LOGD`, `LOGI`, `LOGW`, `LOGE` z [logger.h](../src/utils/logger.h). Filtrowania poziomów jeszcze nie ma.

### Tagi

| Tag | Moduł | Co loguje |
|---|---|---|
| `BOOT` | main.cpp | baner, wersja, przyczyna restartu, układ, pamięć |
| `SYS` | SystemManager | fazy startu, tryby, failsafe, kody błędów |
| `RADIO` | SystemManager / radio | start radia, łącze UP/DOWN, timeout heartbeatu |
| `WIFI` | WifiManager / SystemManager | start AP (SSID, IP, kanał, MAC), klienci |
| `WEB` | WebSocketPublisher | start serwera, klienci WebSocket |
| `DRIVE` | SystemManager | start PWM, uzbrojenie ESC |
| `STAT` | SystemManager | raport co 5 s |

### Raport `STAT` (co 5 s)

```
I STAT : mode=Manual failsafe=OFF err=0 | radio link=ON | ESC armed=ON thr=0 brake=OFF steer=0 |
         wifi=ON clients=0 | loop=50/s max=566us overruns=0 | heap=263292 (min 262624)
```

| Pole | Znaczenie | Wartość prawidłowa |
|---|---|---|
| `mode` | tryb pracy | `Manual` w normalnej jeździe |
| `failsafe` | failsafe | `OFF` |
| `err` | kod błędu | `0` |
| `radio link` | łącze radiowe | `ON` (z atrapą zawsze `ON`) |
| `ESC armed` | ESC uzbrojony | `ON` po 1,5 s od startu |
| `thr` / `steer` | gaz / skręt faktycznie podane | zgodne z nadajnikiem |
| `brake` | hamowanie | `OFF` poza SafeStop |
| `wifi` / `clients` | sieć Wi‑Fi / liczba klientów | `ON` / 0–4 |
| `loop` | obiegi pętli na sekundę | **50** |
| `max` | najdłuższy obieg w oknie 5 s [µs] | **daleko poniżej 20 000** |
| `overruns` | licznik obiegów spóźnionych o cały okres (od startu) | **0**, a rosnący oznacza przeciążenie pętli |
| `heap` / `min` | wolna sterta / jej minimum od startu [B] | stabilne; spadające `min` sugeruje wyciek |

### Przyczyny restartu (baner `BOOT`)

| Komunikat | Znaczenie | Poziom |
|---|---|---|
| `power-on` | włączenie zasilania | I |
| `external pin` | przycisk RST | I |
| `software` | `ESP.restart()` | I |
| `unknown (0)` | zwykle reset przez USB po wgraniu | I |
| `PANIC (crash)` | wyjątek, błąd programu | **W** |
| `interrupt watchdog`, `task watchdog`, `other watchdog` | zawieszenie | **W** |
| `BROWNOUT (power dip)` | spadek napięcia, np. przy starcie silnika | **W** |

### Jak czytać logi

- **Monitor PlatformIO** (zalecany): `pio device monitor` albo ikona wtyczki. Wyjście: `Ctrl+C`.
- **Logi od samego startu:** `pio run -t upload -t monitor`. Firmware czeka po starcie do 3 s na otwarcie portu.
- **Inne terminale** (PuTTY, monitor Arduino IDE, własne skrypty): niektóre przy zamykaniu portu wysyłają taką
  sekwencję sygnałów DTR/RTS, że płytka przechodzi w tryb programowania i program staje.
  Monitor PlatformIO i pyserial tego nie robią (sprawdzone). Jeśli płytka „zamarła” po zamknięciu terminala,
  naciśnij RST. Szczegóły: [rozdz. 9](09_rozwiazywanie_problemow.md).
