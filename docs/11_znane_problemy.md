# 11. Znane problemy i rozbieżności

Stan na 2026-12-04 (commit `970e744`). Waga:

- 🔴 **wysoka**: blokuje testy albo dotyczy bezpieczeństwa,
- 🟠 **średnia**: błąd albo brak, który trzeba usunąć przed jazdą,
- 🟡 **niska**: porządki, dokumentacja, wydajność.

## 1. Otwarte

| # | Waga | Problem | Skutek | Gdzie | Propozycja |
|---|---|---|---|---|---|
| P1 | 🔴 | **Sterownik nRF24 to atrapa** (pętla zwrotna), biblioteka RF24 nieużywana | brak komunikacji radiowej; łącze zawsze „żywe”, failsafe nigdy się nie włącza; testy 5 i 8 z planu niewykonalne | [nrf24_driver.cpp](../src/drivers/nrf24_driver.cpp) | implementacja na RF24: CE = D9, CSN = D10, IRQ = D2 (`attachInterrupt` ustawia flagę, odczyt w pętli) |
| P2 | 🔴 | **Format VCP w kodzie różni się od specyfikacji v1.0** (SYNC, kolejność pól, numery typów, zakresy, układ danych) | nadajnik napisany wg specyfikacji nie dogada się z pojazdem | [vcp.h](../src/protocol/vcp.h), [VCP_Specification_v1.0.md](../VCP_Specification_v1.0.md) | wybrać jedną wersję przed napisaniem nadajnika; tabela różnic w [rozdz. 5](05_protokol_vcp.md#7-różnice-między-kodem-a-specyfikacją-v10) |
| P3 | 🔴 | **Automatyczne wyjście z SafeStop** po powrocie łącza, bez potwierdzenia operatora | pojazd może ruszyć sam, jeśli nadajnik po odzyskaniu łącza wysyła niezerowy gaz | `updateOperatingMode()` w [system_manager.cpp](../src/managers/system_manager.cpp) | wymagać gazu w neutralu (np. \|gaz\| < martwa strefa) przez kilka obiegów przed powrotem do `Manual` |
| P4 | 🟠 | **Hamowanie stałym impulsem 1350 µs** | zależnie od ESC: hamowanie albo jazda do tyłu w `SafeStop` | [esc_driver.cpp](../src/drivers/esc_driver.cpp), `kEscPulseBrakeUs` | sprawdzić na stanowisku z docelowym ESC; ewentualnie w `SafeStop` dawać neutral 1500 µs |
| P5 | 🟠 | **Start opóźniony o 3 s bez komputera** (czekanie na port USB w `logger::begin`) | w pojeździe PWM pojawia się dopiero po ok. 3 s od zasilenia | [main.cpp](../src/main.cpp), `kSerialWaitForHostMs` | najpierw uruchomić PWM (neutral), potem czekać na port; albo skrócić czekanie |
| P6 | 🟠 | **Brak stopniowania utraty łącza** (100/200/300 ms ze specyfikacji) | od razu 500 ms jazdy na ostatnim poleceniu, potem SafeStop | [radio_service.cpp](../src/services/radio_service.cpp); stałe `kLinkLossWarningMs`, `kLinkHoldMs`, `kLinkNeutralMs` nieużywane | dodać etap „neutral po 300 ms” |
| P7 | 🟠 | **Flaga `FailsafeActive` nigdy nie trafia do wysyłanej ramki** (ustawiana po zakodowaniu, kasowana przed następnym) | nadajnik nie widzi failsafe w nagłówku; informacja jest tylko w STATUS | `RadioService::update()` / `evaluateLinkState()` | ustawiać flagi przed `encodePacket` na podstawie bieżącego stanu |
| P8 | 🟠 | **Każda poprawna ramka odnawia łącze**, nie tylko HEARTBEAT/CONTROL | z prawdziwym radiem np. echo albo cudza ramka z tym samym formatem podtrzyma łącze | `RadioService::update()` | odnawiać łącze tylko na HEARTBEAT i CONTROL |
| P9 | 🟠 | **Panel WWW nie jest serwowany** | `http://192.168.4.1/` daje 404 | [websocket.cpp](../src/web/websocket/websocket.cpp) | osadzić `html/css/js` w firmware, dodać trasy `/`, `/style.css`, `/app.js` ([rozdz. 6](06_www_i_telemetria.md#5-panel-www)) |
| P10 | 🟡 | **Telemetria WebSocket wysyłana 50 razy na sekundę** do wszystkich klientów | ok. 17 KB/s na klienta, obciążenie Wi‑Fi i sterty przy 4 klientach | `ApiService::publishTelemetry()` | ograniczyć do 5–10 Hz, nie wysyłać bez klientów |
| P11 | 🟡 | **Echo TELEMETRY w pętli zwrotnej nadpisuje polecenia gazu i skrętu** zastosowanymi wartościami | sprzężenie zwrotne w trybie atrapy (obecnie stoi na 0) | `processIncomingFrame()` | znika po P1; ewentualnie nie przepisywać throttle/steering z TELEMETRY |
| P12 | 🟡 | **Numer sekwencyjny nie jest sprawdzany** | brak wykrywania duplikatów i liczenia utraconych ramek | `processIncomingFrame()` | liczyć przerwy w numeracji → `packetLoss` |
| P13 | 🟡 | **Tryby SemiAuto, Auto, Error nieosiągalne**; pole `mode` z CONTROL ignorowane | nadajnik nie przełączy trybu, limity SemiAuto/Auto nieużywane | `updateOperatingMode()` | zaprojektować przejścia razem z czujnikami |
| P14 | 🟡 | **Telemetria radiowa opóźniona o jeden obieg** | 20 ms opóźnienia danych w TELEMETRY | kolejność w `runApplicationTick()` | przenieść `setTelemetryData()` przed `radioService_.update()` w następnym obiegu albo zaakceptować |
| P15 | 🟡 | **Nieużywane stałe i włączniki** (`kUse*` poza Wi‑Fi, `kControlDeadzone`, `kHeartbeatPeriodMs`, `kStatusPeriodMs`, kalibracja) | mylące: zmiana nie daje efektu | [config/](../src/config) | używać albo oznaczyć jako zarezerwowane |
| P16 | 🟡 | **`lastLog` wstawiane do JSON bez escapowania** | cudzysłów w treści zepsułby JSON | `publishTelemetry()` | escapować `"` i `\` |
| P17 | 🟡 | **Hasło Wi‑Fi w repozytorium** | widoczne dla każdego z dostępem do repo | [hw_config.h](../src/config/hw_config.h) | dla repo publicznego: przenieść do pliku nieśledzonego przez git |
| P18 | 🟡 | **Brak testów jednostkowych** | regresje w protokole i mapowaniu wykrywane dopiero na sprzęcie | — | środowisko `native` w PlatformIO, kandydaci w [rozdz. 8](08_testy.md#4-testy-automatyczne) |
| P19 | 🟡 | **Brak watchdoga zadania pętli** | zawieszenie pętli nie zrestartuje płytki | — | `esp_task_wdt_add` dla zadania `loop` |

## 2. Rozbieżności w dokumentach

| Dokument | Rozbieżność |
|---|---|
| [README.md](../README.md) | linki do `src/Receiver`, `src/Transmitter` (kod jest w `backlog/`), do `Objectives_for_V3.md` i `G_model_*.md` w katalogu głównym (są w `doc/g_models/`) |
| [Software_Architecture_2026.md](../Software_Architecture_2026.md) | zadania FreeRTOS, `task_manager`, REST API: nie ma ich w kodzie ([rozdz. 3](03_architektura_firmware.md#6-różnice-wobec-software_architecture_2026md)) |
| [Hardware_Architecture_2026.md](../Hardware_Architecture_2026.md) | UART0 jako „Programming / Debug”; na Nano ESP32 programowanie i logi idą przez natywne USB |
| [VCP_Specification_v1.0.md](../VCP_Specification_v1.0.md) | inny format ramki niż w kodzie (P2) |
| [TODO.md](../TODO.md) | „Uruchomienie Wi‑Fi AP i panelu WWW” odznaczone w sekcji 2, a zrobione w etapie D |

## 3. Naprawione

| Data | Commit | Problem | Rozwiązanie |
|---|---|---|---|
| 2026-12-04 | `970e744` | płytka znikała z USB po wgraniu | usunięte `ARDUINO_USB_MODE=1` i `ARDUINO_USB_CDC_ON_BOOT` ([D2](10_dziennik_decyzji.md#d2-brak-nadpisywania-trybu-usb)) |
| 2026-12-04 | `970e744` | `pio upload` kończył się błędem DFU | wgrywanie esptoolem ([D1](10_dziennik_decyzji.md#d1-wgrywanie-przez-esptool-zamiast-dfu)) |
| 2026-12-04 | `970e744` | tablica partycji 8 MB na płytce 16 MB | domyślna tablica płytki ([D3](10_dziennik_decyzji.md#d3-fabryczna-tablica-partycji)) |
| 2026-12-04 | `970e744` | brak jakichkolwiek logów | moduł logger ([D6](10_dziennik_decyzji.md#d6-własny-prosty-logger-na-serial)) |
| 2026-12-04 | `970e744` | pętla bez taktu (ok. 3600/s), timeout 500 ms działałby po ok. 7 ms | stały takt 20 ms ([D4](10_dziennik_decyzji.md#d4-jedna-pętla-o-stałym-takcie-zamiast-zadań-freertos)) |
| 2026-12-04 | `970e744` | fałszywy błąd `err=1` z ramki STATUS | `protocol::StatusCode` ([D7](10_dziennik_decyzji.md#d7-statuscode-to-stan-a-nie-kod-błędu)) |
| 2026-11-30 | `0a38714` | firmware się nie budował (własne `main()`, brak `Arduino.h`, C++11, zła nazwa płytki) | `setup()`/`loop()`, gnu++17, `arduino_nano_esp32` |
