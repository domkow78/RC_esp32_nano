# 4. Działanie w czasie pracy

## 1. Start systemu

### Kolejność

```mermaid
sequenceDiagram
    participant M as main.cpp setup()
    participant L as logger
    participant S as SystemManager
    participant R as RadioService
    participant W as WifiManager
    participant H as WebSocketPublisher
    participant D as DriveController
    M->>L: begin(115200, 3000 ms)
    Note over L: czeka do 3 s na otwarcie portu USB
    M->>M: logBootBanner()
    M->>S: begin()
    Note over S: Faza Core
    S->>S: initializeCore() → mode = Init
    Note over S: Faza Services
    S->>R: begin()
    S->>W: begin() → Wi‑Fi AP
    S->>H: begin() → serwer HTTP :80
    Note over S: Faza Application
    S->>S: mode = Ready
    S->>D: begin() → PWM ESC i serwa, start uzbrajania
    S-->>M: started, następny tick od razu
```

### Co dokładnie dzieje się w każdej fazie

| Faza | Działania | Czas (zmierzony) |
|---|---|---|
| przed `setup()` | bootloader, start Arduino, USB | ok. 1–2 s |
| `logger::begin` | `Serial.begin`, czekanie na otwarcie portu przez komputer | **0–3000 ms** (patrz uwaga niżej) |
| baner | wersja, data kompilacji, przyczyna restartu, układ, pamięć | < 1 ms |
| Core | `mode = Init`, wyzerowanie diagnostyki | < 1 ms |
| Services | radio (atrapa), Wi‑Fi AP (ok. 44 ms), serwer HTTP | ok. 45 ms |
| Application | `mode = Ready`, kontrolery, PWM, start uzbrajania ESC | ok. 28 ms |
| **razem `SystemManager::begin()`** | | **ok. 73 ms** |

Przykładowy log startu (z płytki, 2026-12-04):

```
[     1.965] I BOOT : RC_esp32_nano V3 v0.1.0
[     1.965] I BOOT : reset reason: unknown (0)
[     1.965] I BOOT : chip: ESP32-S3 rev 0, 2 cores, CPU 240 MHz
[     1.966] I BOOT : flash: 16384 KB, heap free: 320972 B, PSRAM: 8189 KB
[     1.966] I SYS  : startup phase: Core
[     1.966] I SYS  : mode: Init
[     1.966] I SYS  : startup phase: Services
[     1.966] W RADIO: nRF24 driver is a stub (loopback, no RF24 hardware access)
[     1.966] I RADIO: radio service started, link=ON
[     2.010] I WIFI : access point UP: ssid="RC_ESP32_NANO_V3" ip=192.168.4.1 channel=6 ...
[     2.011] I WEB  : HTTP server UP on port 80 (routes: /health, websocket /ws)
[     2.011] I SYS  : startup phase: Application
[     2.012] I SYS  : mode: Init -> Ready
[     2.039] I DRIVE: ESC/servo PWM started (ESC on D5, servo on D6), ESC arming...
[     2.039] I SYS  : startup complete in 73 ms, mode=Ready, control loop period 20 ms
[     2.040] I SYS  : mode: Ready -> Manual
[     3.519] I DRIVE: ESC armed
```

> **Uwaga: czekanie na port USB.** Firmware czeka do 3 s na otwarcie portu szeregowego, żeby logi startu nie
> przepadły. Gdy płytka nie jest podłączona do komputera (np. w pojeździe), **start opóźnia się o pełne 3 s**,
> a przez ten czas piny ESC i serwa nie generują PWM. Większość ESC to akceptuje, ale to trzeba sprawdzić.
> Pozycja w [11. Znane problemy](11_znane_problemy.md).

## 2. Pętla sterowania 20 ms

`loop()` wywołuje `SystemManager::update()`. Ta metoda:

1. **Czeka do terminu następnego obiegu** (`nextTickMs_`) przez `delay()`. Oddaje w tym czasie procesor innym zadaniom
   FreeRTOS: Wi‑Fi, serwerowi WWW, USB.
2. **Przesuwa termin o 20 ms.** Jeśli mimo to termin już minął, czyli spóźnienie wyniosło cały okres, zlicza
   spóźnienie (`overruns`) i ustawia termin od nowa. Nie wykonuje serii obiegów „na nadrobienie”.
3. **Wykonuje obieg** i mierzy jego czas (`max` w raporcie).

Dlaczego to ważne: radio liczy czas w obiegach (`liczba obiegów × 20 ms`). Bez stałego taktu pętla kręciła się
około 3600 razy na sekundę i timeout 500 ms zadziałałby po około 7 ms. Patrz [decyzja D4](10_dziennik_decyzji.md#d4-jedna-pętla-o-stałym-takcie-zamiast-zadań-freertos).

### Kolejność działań w jednym obiegu

```mermaid
flowchart TD
    A["runCoreTick()<br/>(pusty)"] --> B["RadioService.update()<br/>nadanie ramki, odbiór, timeout"]
    B --> C["WifiManager.update()<br/>liczba klientów"]
    C --> D["syncVehicleStateFromRadio()<br/>radio → VehicleState"]
    D --> E["updateOperatingMode()<br/>tryb pracy"]
    E --> F["MissionController.update()<br/>polecenia napędu"]
    F --> G["DriveController.update()<br/>limity → ESC, serwo"]
    G --> H["syncVehicleStateFromDrive()<br/>syncVehicleStateFromWifi()"]
    H --> I["updateDiagnostics()<br/>kod błędu, lastLog, logi trybów"]
    I --> J["RadioService.setTelemetryData()<br/>dane do następnej ramki"]
    J --> K["ApiService.publishTelemetry()<br/>JSON przez WebSocket"]
    K --> L["logStateChanges()<br/>łącze, ESC, klienci"]
    L --> M["logPeriodicStatus()<br/>raport co 5 s"]
```

Konsekwencje tej kolejności:

- **Telemetria radiowa ma opóźnienie jednego obiegu (20 ms).** `setTelemetryData()` wywoływane jest po `RadioService.update()`,
  więc ramka TELEMETRY niesie dane z poprzedniego obiegu.
- **Od odebrania polecenia do zmiany PWM mija mniej niż jeden obieg.** Radio jest czytane na początku obiegu,
  a PWM ustawiane w tym samym obiegu.

### Wyniki pomiarów (2026-12-04, bez czujników i bez klientów)

| Metryka | Wartość |
|---|---|
| obiegi na sekundę | 50 |
| najdłuższy obieg w oknie 5 s | 566–909 µs |
| spóźnienia (`overruns`) | 0 |
| wolna pamięć sterty | ok. 263 KB, minimum ok. 262 KB |

## 3. Maszyna stanów (tryby pracy)

Przejścia realizuje `SystemManager::updateOperatingMode()` w każdym obiegu oraz faza startu.

```mermaid
stateDiagram-v2
    [*] --> Boot
    Boot --> Init : begin() – faza Core
    Init --> Ready : begin() – faza Application
    Ready --> Manual : pierwszy obieg, brak failsafe i e‑stop
    Manual --> SafeStop : failsafe LUB radio.emergencyStop
    Ready --> SafeStop : failsafe LUB radio.emergencyStop
    SafeStop --> Manual : failsafe skasowany I brak e‑stop
    note right of SafeStop
        gaz 0, skręt 0, hamulec ON
    end note
```

Reguły z kodu, sprawdzane w tej kolejności:

1. Jeśli `failsafeActive` **lub** `radio.emergencyStop` → `SafeStop`.
2. W przeciwnym razie, jeśli tryb to `Boot`, `Init`, `Ready` albo `SafeStop` → `Manual`.
3. W pozostałych przypadkach tryb się nie zmienia.

Uwagi:

- **Wyjście z `SafeStop` jest automatyczne.** Gdy łącze wróci i nadajnik nie zgłasza e‑stopu, pojazd wraca do `Manual`
  bez potwierdzenia operatora. Do przeglądu pod kątem bezpieczeństwa: [11. Znane problemy](11_znane_problemy.md).
- **Tryby `SemiAuto`, `Auto` i `Error` są zdefiniowane, ale nieosiągalne.**
- **Pole `mode` z pakietu CONTROL nie jest używane.** Nadajnik nie może przełączać trybu.

## 4. Failsafe i utrata łączności

### Wykrywanie

`RadioService::evaluateLinkState()` w każdym obiegu, w którym nie odebrano poprawnej ramki:

```
czas_od_ostatniej_ramki = (licznik_obiegów − obieg_ostatniej_ramki) × 20 ms
jeśli czas_od_ostatniej_ramki ≥ 500 ms:
    heartbeatTimedOut = true
    failsafeActive    = true
    linkAlive         = false
    latestPacket.emergencyStop = true
    latestPacket.valid         = false
```

### Przebieg w czasie

| Czas od ostatniej ramki | Co się dzieje |
|---|---|
| 0–480 ms | normalna praca, pojazd wykonuje ostatnie polecenie |
| 500 ms | timeout, failsafe, w tym samym obiegu tryb `SafeStop`: gaz 0, skręt 0, hamulec |
| ramka wraca | failsafe i timeout skasowane, ale `emergencyStop` pozostaje `true` |
| ramka CONTROL z `emergencyStop = 0` | tryb wraca do `Manual` |

Wniosek: po utracie łączności pojazd wraca do jazdy dopiero po **pakiecie CONTROL** z wyłączonym e‑stopem.
Sam HEARTBEAT nie wystarczy.

### Czego nie ma, a jest w specyfikacji VCP

Specyfikacja przewiduje stopniowanie: ostrzeżenie po 100 ms, trzymanie ostatniego polecenia do 200 ms,
neutral/hamowanie po 300 ms i `SAFE_STOP` po 500 ms. Stałe są w [constants.h](../src/config/constants.h)
(`kLinkLossWarningMs`, `kLinkHoldMs`, `kLinkNeutralMs`), ale **nie są używane**. Kod przechodzi od razu do `SafeStop` po 500 ms.

### Kody błędów (`systemErrorCode`)

| Kod | Źródło | Znaczenie |
|---|---|---|
| 0 | — | brak błędu |
| 2 | `failsafeActive` albo odebrany STATUS z `StatusCode::Failsafe` | failsafe |
| inny | bajt `errorCode` z ostatniego HEARTBEAT | błąd zgłoszony przez nadajnik |

Priorytet: failsafe → kod z heartbeatu → STATUS.

## 5. Raport stanu i zdarzenia

Szczegółowy opis logów jest w [rozdz. 7](07_budowanie_wgrywanie_debug.md#5-logi). Zdarzenia logowane w czasie pracy:

| Zdarzenie | Poziom | Przykład |
|---|---|---|
| zmiana trybu | I (W dla SafeStop) | `SYS : mode: Manual -> SafeStop` |
| failsafe włączony / wyłączony | W / I | `SYS : FAILSAFE ACTIVATED` |
| zmiana kodu błędu | E / I | `SYS : error code: 0 -> 2` |
| łącze radiowe | I / W | `RADIO: link DOWN` |
| timeout heartbeatu | W / I | `RADIO: heartbeat TIMEOUT` |
| uzbrojenie ESC | I / W | `DRIVE: ESC armed` |
| klient Wi‑Fi | I | `WIFI : client connected, clients=1` |
| klient WebSocket | I / W | `WEB  : websocket client #1 connected from 192.168.4.2, clients=1` |
| raport co 5 s | I | `STAT : mode=Manual failsafe=OFF err=0 ...` |

## 6. Napęd: ESC i serwo

### Parametry PWM

| Parametr | Wartość |
|---|---|
| Częstotliwość | 50 Hz (okres 20 000 µs) |
| Rozdzielczość | 16 bitów (0–65 535), krok ok. 0,305 µs |
| Kanały LEDC | ESC: 0, serwo: 1 |
| Wzór | `duty = impuls_µs × 65535 / 20000` (np. 1500 µs → 4915) |

### Limity zależne od trybu (`DriveController`)

| Tryb | Gaz (±) | Skręt (±) |
|---|---|---|
| Auto | 140 | 50 |
| SemiAuto | 180 | 70 |
| wszystkie pozostałe (Manual, SafeStop, Ready…) | 255 | 100 |

Najpierw działają limity trybu, potem zakresy sterowników: gaz −255…255, skręt −100…100.

### ESC

| Stan | Impuls | Warunek |
|---|---|---|
| nieuzbrojony | 1500 µs (neutral) | przez pierwsze 1500 ms od `begin()`, niezależnie od poleceń, także hamowania |
| hamowanie | 1350 µs | `driveBrakeCommand = true` (np. w `SafeStop`) |
| gaz do przodu | 1500 + gaz × 500 / 255 µs | gaz 0…255 → 1500…2000 µs |
| gaz do tyłu | 1500 + gaz × 500 / 255 µs | gaz −255…0 → 1000…1500 µs |

> **Do sprawdzenia na stanowisku:** stały impuls 1350 µs jako „hamulec” zachowa się różnie w zależności od ESC.
> Jedne ESC hamują, inne po chwili jadą do tyłu. Jest to punkt „neutral / brake / reverse” w planie testów.

### Serwo

| Skręt | Impuls |
|---|---|
| −100 | 1000 µs |
| 0 | 1500 µs (środek, także od razu po starcie) |
| +100 | 2000 µs |

Wzór: `1500 + skręt × 500 / 100`. Serwo nie ma uzbrajania ani trymu. Kalibracja środka i zakresu to kandydat na
przyszłe rozszerzenie.
