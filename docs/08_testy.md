# 8. Testy

Plan testów pierwszego uruchomienia na płytce: [TEST_PLAN_ESP32.md](../TEST_PLAN_ESP32.md).
Etap 2 tego planu dotyczy nowej płytki **PCB V3 rev A** z podwoziem P2 (decyzja [D12](10_dziennik_decyzji.md#d12-nazewnictwo-wersji-v-elektronika-i-firmware-p-podwozie)).
Ten rozdział zbiera wyniki i opisuje, jak przeprowadzić kolejne testy.

## 1. Stan planu testów (2026-12-04)

| Sekcja planu | Stan | Dowód / uwagi |
|---|---|---|
| 1. Konfiguracja builda | ✅ | build bez błędów |
| 2. Weryfikacja kompilacji, start na ESP32 | ✅ | baner i fazy startu w logach, sieć Wi‑Fi widoczna |
| 3. Konfiguracja pinów | ✅ | przegląd `pins.h` z wariantem płytki, brak konfliktów ([rozdz. 2](02_sprzet.md#4-numeracja-pinów-dx-a-gpio)) |
| 4. Inicjalizacja systemu | ⚠️ częściowo | ✅ `SystemManager`, ✅ `Init → Ready → Manual`, ✅ logi; ❌ failsafe (wymaga prawdziwego radia) |
| 5. Radio nRF24 | ❌ zablokowane | sterownik to atrapa |
| 6. Sterowanie napędem | ❌ | wymaga ESC i serwa na stanowisku |
| 7. Wi‑Fi i diagnostyka | ⚠️ częściowo | ✅ AP, ✅ `/health` z telefonu; ❌ panel (nie jest serwowany), ❌ test WebSocket z klientem |
| 8. Testy bezpieczeństwa | ❌ | wymaga radia i napędu |
| 9. Testy na stole | ❌ | |

## 2. Przeprowadzone testy

| Data | Test | Wynik | Uwagi |
|---|---|---|---|
| 2026-12-04 | Wgranie przez DFU (pierwotna konfiguracja) | ⚠️ | wgrało się, ale płytka zniknęła z USB (flaga `ARDUINO_USB_MODE=1`) |
| 2026-12-04 | Wgranie esptoolem po usunięciu flag USB | ✅ | płytka wraca jako `2341:0070` z COM i DFU |
| 2026-12-04 | Start firmware | ✅ | sieć `RC_ESP32_NANO_V3` widoczna, MAC zgodny z układem |
| 2026-12-04 | Logi startu i raport `STAT` | ✅ | wszystkie fazy, przejścia trybów, uzbrojenie ESC po ok. 1,5 s |
| 2026-12-04 | Takt pętli przed poprawką | ❌ | ok. 3600 obiegów/s zamiast 50 |
| 2026-12-04 | Takt pętli po poprawce | ✅ | 50 obiegów/s, maks. obieg 566–909 µs, 0 spóźnień |
| 2026-12-04 | `err` po poprawce `StatusCode` | ✅ | `err=0` (wcześniej fałszywe `err=1`) |
| 2026-12-04 | `pio run -t upload` z działającego firmware | ✅ | 1200 bps touch → COM3 → esptool → COM4, ok. 20 s |
| 2026-12-04 | `pio run -t upload` z trybu programowania | ✅ | wgranie od razu |
| 2026-12-04 | Zamknięcie portu przez pyserial (jak monitor PlatformIO) | ✅ | płytka działa dalej |
| 2026-12-04 | Zamknięcie portu przez .NET `SerialPort` | ⚠️ | płytka przechodzi w tryb programowania |
| 2026-12-04 | `http://192.168.4.1/health` z telefonu | ✅ | odpowiedź `ok` |

## 3. Jak testować kolejne punkty

### Failsafe (po podłączeniu prawdziwego radia)

1. Nadajnik wysyła CONTROL i HEARTBEAT. W logach `radio link=ON`, `mode=Manual`.
2. Wyłącz nadajnik. Oczekiwane po ok. 500 ms:
   ```
   W SYS  : mode: Manual -> SafeStop
   W SYS  : FAILSAFE ACTIVATED
   E SYS  : error code: 0 -> 2
   W RADIO: link DOWN
   W RADIO: heartbeat TIMEOUT
   ```
   Wszystkie pięć linii ma ten sam znacznik czasu, bo powstają w jednym obiegu.
   `STAT` pokazuje `brake=ON thr=0 steer=0`.
3. Zmierz czas od wyłączenia nadajnika do zmiany trybu. Wymaganie: ≤ 500 ms + 1 obieg.
4. Włącz nadajnik. Tryb powinien wrócić do `Manual` dopiero po pakiecie CONTROL z e‑stopem = 0.

### ESC i serwo na stanowisku (bez kół na ziemi!)

1. Podłącz oscyloskop albo analizator stanów logicznych do D5 i D6. Oczekiwane: 50 Hz, ESC 1500 µs przez pierwsze 1,5 s,
   serwo 1500 µs od startu.
2. Sprawdź skrajne wartości: gaz ±255 → 2000/1000 µs, skręt ±100 → 2000/1000 µs.
3. Hamowanie (1350 µs): sprawdź, czy dany ESC hamuje, czy jedzie do tyłu.
4. Obserwuj, czy przy zmianach trybu nie pojawiają się skoki PWM.

### Obciążenie pętli przez WWW

1. Podłącz 2–4 klientów WebSocket (np. kilka kart przeglądarki z kodem z [rozdz. 6](06_www_i_telemetria.md#4-jak-sprawdzić-telemetrię-bez-panelu)).
2. Obserwuj `max` i `overruns` w `STAT`. Wymaganie: `overruns` nie rośnie, `max` wyraźnie poniżej 20 000 µs.

### Test długotrwały

Zostaw płytkę na kilka godzin z podłączonym klientem. Obserwuj `heap` / `min` (wycieki pamięci) i to, czy nie
pojawiają się restarty: baner `BOOT` w środku logu, przyczyna `watchdog` albo `PANIC`.

## 4. Testy automatyczne

Nie ma testów jednostkowych. Najlepsi kandydaci, bo nie wymagają sprzętu:

- `protocol::encodePacket` / `decodePacket` / CRC (wektor kontrolny `crc16("123456789") = 0x29B1`),
- mapowanie gazu i skrętu na impulsy (`EscDriver::throttleToPulseUs`, `ServoDriver::steeringToPulseUs`),
- przejścia trybów (`SystemManager::updateOperatingMode`),
- timeout w `RadioService` (z atrapą sterownika z wyłączoną pętlą zwrotną).

Kod ma już osłony `#if defined(ARDUINO_ARCH_ESP32)`, więc da się go skompilować w środowisku `native` PlatformIO.
