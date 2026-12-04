# 3. Architektura firmware

## 1. Struktura katalogów

```
src/
├── main.cpp                  setup()/loop(), baner startowy, przyczyna restartu
├── config/                   stałe kompilacji (bez logiki)
│   ├── pins.h                mapa pinów (numery Dx, patrz rozdz. 2)
│   ├── constants.h           czasy, zakresy, PWM, limity trybów
│   ├── calibration.h         kalibracja akumulatora, progi LiDAR, wzmocnienie IMU
│   ├── hw_config.h           włączniki modułów, Wi‑Fi AP, prędkość portu szeregowego
│   └── version.h             nazwa i wersja firmware
├── models/                   struktury danych (bez logiki)
│   ├── vehicle_state.h       VehicleState i OperatingMode – wspólny stan pojazdu
│   ├── radio_packet.h        ostatnio odebrane dane radiowe
│   ├── battery_state.h, imu_data.h, lidar_data.h, configuration.h
├── protocol/
│   └── vcp.h                 ramka VCP: typy, flagi, kodowanie, dekodowanie, CRC
├── drivers/                  dostęp do sprzętu
│   ├── esc_driver.*          PWM ESC, uzbrajanie, mapowanie gaz → impuls
│   ├── servo_driver.*        PWM serwa, mapowanie skręt → impuls
│   └── nrf24_driver.*        ATRAPA radia (pętla zwrotna)
├── services/
│   └── radio_service.*       logika radia: nadawanie, odbiór, timeout, failsafe
├── controllers/
│   ├── mission_controller.*  co ma robić napęd (ręcznie / SafeStop)
│   └── drive_controller.*    limity trybów, przekazanie do ESC i serwa
├── managers/
│   ├── system_manager.*      start, pętla 20 ms, tryby, diagnostyka, logi stanu
│   └── wifi_manager.*        punkt dostępowy Wi‑Fi
├── web/
│   ├── api/api.*             cienka warstwa nad publikacją telemetrii
│   ├── websocket/websocket.* serwer HTTP (port 80), /health, WebSocket /ws
│   ├── html/, css/, js/      panel WWW (NIE jest serwowany, patrz rozdz. 6)
├── hal/gpio.h                pusty (zarezerwowany)
└── utils/
    ├── crc.*                 CRC-16/CCITT-FALSE
    └── logger.*              logi na porcie szeregowym
```

## 2. Warstwy i zależności

```mermaid
flowchart TD
    MAIN["main.cpp"] --> SM["SystemManager"]
    SM --> RS["RadioService"]
    SM --> WM["WifiManager"]
    SM --> WSP["WebSocketPublisher"]
    SM --> API["ApiService"]
    SM --> MC["MissionController"]
    SM --> DC["DriveController"]
    API --> WSP
    RS --> NRF["Nrf24Driver (atrapa)"]
    RS --> VCP["protocol/vcp.h"]
    VCP --> CRC["utils/crc"]
    DC --> ESC["EscDriver"]
    DC --> SRV["ServoDriver"]
    SM -.-> VS[("VehicleState")]
    MC -.-> VS
    DC -.-> VS
    WSP -.-> VS
    RS -.-> VS
    LOG["utils/logger"]
    SM --> LOG
    WM --> LOG
    WSP --> LOG
```

Zasady:

- **`SystemManager` jest jedynym właścicielem modułów.** Tworzy je jako pola klasy, uruchamia i wywołuje w każdym obiegu.
  Moduły nie znają się nawzajem, z wyjątkiem `ApiService → WebSocketPublisher`.
- **`VehicleState` to wspólny stan pojazdu.** `SystemManager` przepisuje do niego dane z modułów
  (`syncVehicleStateFrom*`), a kontrolery czytają z niego i piszą do niego polecenia napędu.
- **Konfiguracja to wyłącznie stałe `constexpr`** w przestrzeni nazw `config`. Nie ma konfiguracji w czasie pracy.
- **Kod sprzętowy jest otoczony `#if defined(ARDUINO_ARCH_ESP32)`.** Na innej platformie moduły kompilują się
  bez dostępu do sprzętu. Nie ma jednak jeszcze takiego środowiska ani testów jednostkowych.

## 3. Moduły

### `SystemManager` ([system_manager.h](../src/managers/system_manager.h), [.cpp](../src/managers/system_manager.cpp))

| Odpowiedzialność | Metoda |
|---|---|
| start w fazach Core → Services → Application | `begin()`, `initialize*()` |
| pętla o stałym takcie 20 ms, pomiar czasu obiegu | `update()` |
| przepisanie danych modułów do `VehicleState` | `syncVehicleStateFromRadio/Drive/Wifi()` |
| przejścia między trybami pracy | `updateOperatingMode()` |
| kod błędu systemu, wpis do `lastLog` | `updateDiagnostics()` |
| logi zmian stanu i raport co 5 s | `logStateChanges()`, `logPeriodicStatus()` |

Szczegóły działania: [4. Działanie w czasie pracy](04_dzialanie_w_czasie_pracy.md).

### `RadioService` ([radio_service.h](../src/services/radio_service.h), [.cpp](../src/services/radio_service.cpp))

- W każdym obiegu buduje ramkę do wysłania: co 5. obieg TELEMETRY, w pozostałych STATUS.
- Koduje ją (`protocol::encodePacket`) i przekazuje do sterownika.
- Jeśli sterownik zgłasza przerwanie (odebraną ramkę), odczytuje ją, dekoduje i sprawdza CRC.
- Poprawna ramka dowolnego typu odnawia łącze (`linkAlive`) i kasuje timeout oraz failsafe.
- Brak poprawnej ramki przez 500 ms włącza timeout heartbeatu i failsafe.
- Odebrane dane trafiają do `RadioPacket latestPacket_`.

### `Nrf24Driver` ([nrf24_driver.cpp](../src/drivers/nrf24_driver.cpp)): ATRAPA

Nie komunikuje się z modułem nRF24L01 i nie używa biblioteki RF24, choć jest ona w zależnościach.
Działa jak pętla zwrotna: ramka przekazana do `write()` trafia do bufora odbiorczego i ustawia flagę przerwania.
Skutek: łącze jest zawsze „żywe”, a failsafe nigdy się nie włącza. Patrz [11. Znane problemy](11_znane_problemy.md).

### `MissionController` ([mission_controller.cpp](../src/controllers/mission_controller.cpp))

Decyduje, jakie polecenia dostaje napęd:

- w trybie `SafeStop`: gaz 0, skręt 0, hamulec włączony,
- w każdym innym trybie: gaz i skręt z ostatniego pakietu radiowego, hamulec wyłączony.

Wyniki zapisuje w `VehicleState::driveThrottleCommand`, `driveSteeringCommand`, `driveBrakeCommand`.

### `DriveController` ([drive_controller.cpp](../src/controllers/drive_controller.cpp))

- ogranicza gaz i skręt do limitów bieżącego trybu (tabela w [rozdz. 4](04_dzialanie_w_czasie_pracy.md#6-napęd-esc-i-serwo)),
- przekazuje polecenia do `EscDriver` i `ServoDriver`,
- udostępnia faktycznie zastosowane wartości (`appliedThrottle`, `appliedSteering`, `brakeActive`, `escArmed`).

### `EscDriver` i `ServoDriver` ([esc_driver.cpp](../src/drivers/esc_driver.cpp), [servo_driver.cpp](../src/drivers/servo_driver.cpp))

Generują PWM sprzętowym modułem LEDC ESP32 (50 Hz, 16 bitów). ESC ma dodatkowo uzbrajanie i hamowanie.
Mapowanie wartości na impulsy: [rozdz. 4](04_dzialanie_w_czasie_pracy.md#6-napęd-esc-i-serwo).

### `WifiManager` ([wifi_manager.cpp](../src/managers/wifi_manager.cpp))

Uruchamia punkt dostępowy Wi‑Fi (parametry w [hw_config.h](../src/config/hw_config.h)) i co obieg odczytuje liczbę klientów.

### `WebSocketPublisher` i `ApiService` ([websocket.cpp](../src/web/websocket/websocket.cpp), [api.cpp](../src/web/api/api.cpp))

Serwer HTTP na porcie 80 (biblioteka ESPAsyncWebServer) z adresami `/health` i `/ws`.
W każdym obiegu składa JSON z `VehicleState` i wysyła go wszystkim klientom WebSocket.
`ApiService` jedynie przekazuje wywołanie dalej. Szczegóły: [6. WWW i telemetria](06_www_i_telemetria.md).

### `logger` ([logger.h](../src/utils/logger.h), [logger.cpp](../src/utils/logger.cpp))

Makra `LOGD/LOGI/LOGW/LOGE(tag, format, ...)` piszą sformatowaną linię na `Serial`.
Format i znaczenie logów: [7. Budowanie, wgrywanie, debug](07_budowanie_wgrywanie_debug.md#5-logi).

## 4. Model danych `VehicleState`

Zdefiniowany w [vehicle_state.h](../src/models/vehicle_state.h). Jedna instancja, własność `SystemManager`.

| Pole | Typ | Kto zapisuje | Kto czyta | Znaczenie |
|---|---|---|---|---|
| `mode` | `OperatingMode` | SystemManager | wszyscy | tryb pracy |
| `failsafeActive` | bool | SystemManager (z radia) | tryby, diagnostyka, JSON | failsafe aktywny |
| `radio` | `RadioPacket` | SystemManager (z radia) | MissionController, diagnostyka | ostatnie dane radiowe |
| `driveThrottleCommand` | int | MissionController | DriveController, JSON | polecenie gazu przed limitami |
| `driveSteeringCommand` | int | MissionController | DriveController, JSON | polecenie skrętu przed limitami |
| `driveBrakeCommand` | bool | MissionController | DriveController | polecenie hamowania |
| `escAppliedThrottle` | int | SystemManager (z napędu) | radio, JSON, logi | gaz faktycznie podany na ESC |
| `servoAppliedSteering` | int | SystemManager (z napędu) | radio, JSON, logi | skręt faktycznie podany na serwo |
| `escBrakeActive` | bool | SystemManager (z napędu) | radio, JSON, logi | ESC hamuje |
| `escArmed` | bool | SystemManager (z napędu) | radio, JSON, logi | ESC uzbrojony |
| `wifiApActive` | bool | SystemManager (z Wi‑Fi) | JSON, logi | sieć Wi‑Fi działa |
| `wifiStationCount` | int | SystemManager (z Wi‑Fi) | JSON, logi | liczba klientów Wi‑Fi |
| `webSocketServerActive` | bool | SystemManager | — | serwer WWW działa |
| `systemErrorCode` | uint8 | SystemManager | JSON, logi | 0 = brak błędu, 2 = failsafe, inne = kod z heartbeatu |
| `logCount`, `lastLog` | ulong, char[96] | SystemManager | JSON | licznik i treść ostatniego zdarzenia |
| `battery`, `imu`, `lidar` | struktury | nikt (brak czujników) | radio, JSON | zawsze zera |
| `configuration` | `Configuration` | nikt | nikt | przygotowane na przyszłość |

### `OperatingMode`

| Wartość | Nazwa | Używany? |
|---|---|---|
| 0 | Boot | tylko wartość początkowa |
| 1 | Init | podczas startu |
| 2 | Ready | koniec startu |
| 3 | Manual | normalna jazda |
| 4 | SemiAuto | ❌ żadna ścieżka w kodzie do niego nie prowadzi |
| 5 | Auto | ❌ jak wyżej |
| 6 | Error | ❌ jak wyżej |
| 7 | SafeStop | failsafe lub awaryjne zatrzymanie |

Liczby mają znaczenie: tak tryb jest wysyłany w JSON (`"mode":3`), a panel WWW tłumaczy je na nazwy.

## 5. Zależności zewnętrzne

| Biblioteka | Wersja | Użycie |
|---|---|---|
| Arduino core ESP32 (`framework-arduinoespressif32`) | 2.0.17 (pakiet 4.20017) | całe API Arduino, Wi‑Fi, LEDC |
| `me-no-dev/ESPAsyncWebServer` | ^3.0.4 | serwer HTTP i WebSocket |
| `nrf24/RF24` | ^1.4.2 | **zadeklarowana, ale nieużywana** (sterownik to atrapa) |

Biblioteki zaplanowane (zakomentowane w [platformio.ini](../platformio.ini)): FastLED, Adafruit SSD1306, Adafruit GFX,
Adafruit MPU6050, Adafruit Unified Sensor.

## 6. Różnice wobec `Software_Architecture_2026.md`

| Dokument docelowy | Kod |
|---|---|
| zadania FreeRTOS z priorytetami (Radio, Drive, LiDAR…) | jedna pętla `loop()` o stałym takcie, patrz [decyzja D4](10_dziennik_decyzji.md#d4-jedna-pętla-o-stałym-takcie-zamiast-zadań-freertos) |
| moduły Power Manager, Battery Monitor, LiDAR/IMU/OLED/RGB Driver | brak |
| Failsafe jako osobny moduł z watchdogiem | logika w `RadioService` i `SystemManager`, bez watchdoga sprzętowego |
| Web Interface: REST API + WebSocket | tylko `/health` i WebSocket, bez REST |
| `task_manager` | brak |
