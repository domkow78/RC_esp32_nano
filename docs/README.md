# Dokumentacja projektu RC_esp32_nano (V3)

Szczegółowa dokumentacja firmware pojazdu RC opartego na **Arduino Nano ESP32** (wersja V3, podwozie P2, nowa PCB w budowie).
Kolejna wersja **V4** (ESP32-S3-DevKitC-1, podwozie P3) jest opisana w rozdziałach [12](12_plan_rozwoju_platformy.md) i [13](13_lista_czesci_P3.md).
Opisuje **stan faktyczny kodu** (stan na 2026-12-04, commit `970e744`), a nie tylko stan docelowy.

> Starsze dokumenty w katalogu głównym repo (`Software_Architecture_2026.md`, `VCP_Specification_v1.0.md`,
> `Hardware_Architecture_2026.md` i inne) opisują **docelową** wersję V3. Tam, gdzie kod się od nich różni,
> ta dokumentacja mówi to wprost i odsyła do [11. Znane problemy i rozbieżności](11_znane_problemy.md).

## Spis treści

| # | Rozdział | O czym |
|---|---|---|
| 1 | [Przegląd projektu](01_przeglad.md) | cel, wersje V1–V4, co działa, a co jest planowane |
| 2 | [Sprzęt](02_sprzet.md) | moduły, zasilanie, pełna mapa pinów Dx ↔ GPIO, pułapki |
| 3 | [Architektura firmware](03_architektura_firmware.md) | katalogi, warstwy, moduły, zależności, model danych |
| 4 | [Działanie w czasie pracy](04_dzialanie_w_czasie_pracy.md) | start, pętla 20 ms, maszyna stanów, failsafe, napęd |
| 5 | [Protokół VCP](05_protokol_vcp.md) | ramka, CRC, typy pakietów, payloady w implementacji |
| 6 | [WWW i telemetria](06_www_i_telemetria.md) | Wi‑Fi AP, serwer HTTP, WebSocket, format JSON, panel |
| 7 | [Budowanie, wgrywanie, debug](07_budowanie_wgrywanie_debug.md) | PlatformIO, skrypt esptool, logi, odzyskiwanie płytki |
| 8 | [Testy](08_testy.md) | plan testów, wyniki, co zostało do sprawdzenia |
| 9 | [Rozwiązywanie problemów](09_rozwiazywanie_problemow.md) | objaw → przyczyna → rozwiązanie |
| 10 | [Dziennik decyzji](10_dziennik_decyzji.md) | dlaczego zrobiliśmy to tak, a nie inaczej |
| 11 | [Znane problemy i rozbieżności](11_znane_problemy.md) | lista błędów, braków i niezgodności ze specyfikacją |
| 12 | [Plan rozwoju platformy](12_plan_rozwoju_platformy.md) | **plan na przyszłość**: podwozia P1–P5, od platformy domowej do łazika patrolującego |
| 13 | [Lista części P3](13_lista_czesci_P3.md) | proponowane części dla platformy P3, mapa pinów, szacunek kosztów |

## Stan w skrócie

| Obszar | Stan | Szczegóły |
|---|---|---|
| Build i wgrywanie | ✅ działa | [rozdz. 7](07_budowanie_wgrywanie_debug.md) |
| Start systemu, maszyna stanów | ✅ działa, sprawdzone na płytce | [rozdz. 4](04_dzialanie_w_czasie_pracy.md) |
| Pętla sterowania 20 ms | ✅ działa (50 obiegów/s, obieg < 1 ms) | [rozdz. 4](04_dzialanie_w_czasie_pracy.md#2-pętla-sterowania-20-ms) |
| Logi na porcie szeregowym | ✅ działa | [rozdz. 7](07_budowanie_wgrywanie_debug.md#5-logi) |
| PWM ESC i serwa | ⚠️ kod gotowy, niesprawdzony na sprzęcie | [rozdz. 4](04_dzialanie_w_czasie_pracy.md#6-napęd-esc-i-serwo) |
| Radio nRF24 | ❌ sterownik jest atrapą (pętla zwrotna) | [rozdz. 11](11_znane_problemy.md) |
| Protokół VCP | ⚠️ zaimplementowany, ale niezgodny ze specyfikacją | [rozdz. 5](05_protokol_vcp.md) |
| Wi‑Fi AP | ✅ działa, sprawdzone telefonem | [rozdz. 6](06_www_i_telemetria.md) |
| Serwer HTTP `/health` | ✅ działa | [rozdz. 6](06_www_i_telemetria.md) |
| Telemetria WebSocket `/ws` | ⚠️ działa w kodzie, niesprawdzona z klientem | [rozdz. 6](06_www_i_telemetria.md) |
| Panel WWW | ❌ pliki istnieją, ale nie są serwowane | [rozdz. 6](06_www_i_telemetria.md#5-panel-www) |
| TF-Luna, MPU6050, SSD1306, WS2812B, bateria | ❌ niezaimplementowane | [rozdz. 1](01_przeglad.md) |

## Konwencje

- **V** to generacja elektroniki i firmware, **P** to podwozie, **PCB rev** to rewizja płytki (decyzja D12).
- **Dx / Ax** to numery pinów z nadruku na płytce Nano ESP32. **GPIOn** to numer pinu układu ESP32-S3.
  Różnica jest ważna, patrz [2. Sprzęt](02_sprzet.md#4-numeracja-pinów-dx-a-gpio).
- Ścieżki do plików są względne wobec katalogu głównego repozytorium.
- „Tick” albo „obieg” to jedno wykonanie pętli sterowania (co 20 ms).
- Kod komentujemy po angielsku, dokumentację piszemy po polsku.

## Jak utrzymywać tę dokumentację

- Zmiana w kodzie, która zmienia zachowanie opisane tutaj, powinna w tym samym commicie poprawić odpowiedni rozdział.
- Naprawiony problem z [rozdz. 11](11_znane_problemy.md) przenosimy do sekcji „Naprawione” z datą i commitem.
- Nowa decyzja projektowa trafia do [rozdz. 10](10_dziennik_decyzji.md).
