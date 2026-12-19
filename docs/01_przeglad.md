# 1. Przegląd projektu

## 1.1 Cel

Zdalnie sterowany pojazd RC (napęd przez ESC, skręt serwem) z naciskiem na:

- **niskie opóźnienie** sterowania przez radio nRF24L01,
- **bezpieczeństwo**: przy utracie łączności pojazd sam przechodzi w bezpieczne zatrzymanie (`SAFE_STOP`),
- **diagnostykę**: telemetria przez Wi‑Fi i panel WWW,
- **rozbudowę** o czujniki (LiDAR, IMU) i tryby półautonomiczne.

## 1.2 Wersje projektu

| Wersja | Rok | Sprzęt | Sterowanie | Gdzie jest kod |
|---|---|---|---|---|
| V1 | 2024 | ATmega UNO + ESP8266 | Wi‑Fi TCP, komendy `F/B/L/R/S` | [backlog/Receiver/01_rx_atmega_uno](../backlog/Receiver/01_rx_atmega_uno) |
| V2 | 2025 | Arduino Nano (odbiornik i nadajnik) | nRF24L01, opcjonalnie IMU w nadajniku | [backlog/Receiver/02_rx_atmega_nano](../backlog/Receiver/02_rx_atmega_nano), [backlog/Transmitter/02_tx_nano](../backlog/Transmitter/02_tx_nano) |
| **V3** | 2026 | **Arduino Nano ESP32** (ESP32-S3) + nowa PCB, podwozie P2 | nRF24L01 + Wi‑Fi do diagnostyki | [src/](../src) ← **ta dokumentacja** |
| V4 | plan | ESP32-S3-DevKitC-1, podwozie P3 (4WD, napęd różnicowy) | jak V3 + enkodery, PID, odometria | wspólny kod z V3, patrz [12. Plan rozwoju](12_plan_rozwoju_platformy.md) |

Analizy wcześniejszych wersji są w [doc/g_models](../doc/g_models).

Dokumentacja dotyczy **odbiornika V3**, czyli firmware w pojeździe. Nadajnik V3 nie jest jeszcze napisany.

## 1.3 Zakres V3: plan a stan faktyczny

| Funkcja | Plan V3 | Stan (2026-12-04) |
|---|---|---|
| Rdzeń firmware (`SystemManager`, fazy startu) | ✅ | ✅ działa na płytce |
| Pętla sterowania o stałym takcie | ✅ | ✅ 20 ms, sprawdzone |
| Maszyna stanów `Init → Ready → Manual → SafeStop` | ✅ | ✅ działa (bez trybów SemiAuto/Auto/Error) |
| Protokół VCP: ramki, CRC, numer sekwencyjny | ✅ | ⚠️ działa, ale format różni się od specyfikacji |
| Radio nRF24L01 z IRQ | ✅ | ❌ atrapa sterownika, brak komunikacji z modułem |
| Heartbeat timeout i failsafe | ✅ | ⚠️ logika gotowa, nieprzetestowana z prawdziwym radiem |
| ESC: neutral, hamowanie, wsteczny, uzbrajanie | ✅ | ⚠️ kod gotowy, niesprawdzony na ESC |
| Serwo skrętu | ✅ | ⚠️ kod gotowy, niesprawdzony na serwie |
| Limity sterowania zależne od trybu | ✅ | ✅ w kodzie |
| Wi‑Fi AP | ✅ | ✅ działa |
| Telemetria WebSocket | ✅ | ⚠️ wysyłana, brak testu z klientem |
| Panel WWW | ✅ | ❌ nie jest serwowany przez płytkę |
| Logi na porcie szeregowym | — | ✅ działa |
| TF-Luna (LiDAR, przeszkody z przodu) | ✅ | ❌ brak |
| MPU6050 (stabilizacja kierunku) | ✅ | ❌ brak |
| SSD1306 (wyświetlacz statusu) | ✅ | ❌ brak |
| WS2812B (3 kanały LED) | ✅ | ❌ brak |
| Pomiar napięcia akumulatora | ✅ | ❌ brak (jest tylko kalibracja w konfiguracji) |
| FreeRTOS: osobne zadania na moduły | ✅ (w `Software_Architecture_2026.md`) | ❌ jedna pętla, patrz [decyzja D4](10_dziennik_decyzji.md#d4-jedna-pętla-o-stałym-takcie-zamiast-zadań-freertos) |
| OTA (aktualizacja przez Wi‑Fi) | roadmapa | ❌ brak |

Kolejność dalszych prac i postęp są w [TODO.md](../TODO.md) i [TEST_PLAN_ESP32.md](../TEST_PLAN_ESP32.md).

## 1.4 Najważniejsze liczby

| Parametr | Wartość | Źródło |
|---|---|---|
| Okres pętli sterowania | 20 ms (50 Hz) | `kControlLoopPeriodMs` w [constants.h](../src/config/constants.h) |
| Timeout failsafe | 500 ms | `kFailsafeTimeoutMs` |
| Czas uzbrajania ESC | 1500 ms | `kEscArmDurationMs` |
| Częstotliwość PWM | 50 Hz, rozdzielczość 16 bitów | `kPwmFrequencyHz`, `kPwmResolutionBits` |
| Maks. rozmiar ramki VCP | 32 B (nagłówek 6 + dane ≤ 24 + CRC 2) | [vcp.h](../src/protocol/vcp.h) |
| Czas startu firmware | ok. 73 ms od `setup()` (plus do 3 s czekania na port USB) | logi z płytki |
| Czas jednego obiegu pętli | < 1 ms (zmierzone maks. 909 µs) | logi z płytki |
| Zajętość RAM (statycznie) | 56,5 KB z 320 KB (17%) | wynik buildu |
| Zajętość flash | ok. 789 KB z 3 MB slotu aplikacji (25%) | wynik buildu |

## 1.5 Słowniczek

| Pojęcie | Znaczenie |
|---|---|
| **ESC** | Electronic Speed Controller, regulator silnika napędu sterowany sygnałem PWM jak serwo |
| **Uzbrajanie ESC** | podawanie sygnału neutralnego (1500 µs) przez określony czas, żeby ESC zaakceptował sygnał |
| **Failsafe** | automatyczna reakcja na utratę łączności radiowej |
| **SAFE_STOP / SafeStop** | tryb pracy, w którym napęd jest zatrzymany i hamuje |
| **Heartbeat** | okresowy pakiet „żyję” od nadajnika |
| **VCP** | Vehicle Communication Protocol, binarny protokół radiowy projektu |
| **AP** | Access Point, płytka tworzy własną sieć Wi‑Fi |
| **Tick / obieg** | jedno wykonanie pętli sterowania |
| **Pętla zwrotna (loopback)** | tryb atrapy radia: wysłana ramka wraca jako odebrana |
| **DFU** | tryb wgrywania przez USB używany przez Arduino |
| **Tryb programowania ROM** | wbudowany w ESP32-S3 bootloader do wgrywania przez esptool |
