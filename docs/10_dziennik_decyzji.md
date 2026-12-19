# 10. Dziennik decyzji

Każda decyzja: kontekst, decyzja, konsekwencje. Nowe dopisujemy na końcu z kolejnym numerem.

---

## D1. Wgrywanie przez esptool zamiast DFU

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** Standardowe wgrywanie Nano ESP32 w PlatformIO to DFU (`dfu-util`, urządzenie `2341:0070`).
Z naszym firmware 1200 bps touch przełącza płytkę w tryb programowania ROM ESP32-S3 (`303A:1001`), a nie w DFU.
Wgrywanie kończyło się błędem `No DFU capable USB device available`.

**Decyzja.** `upload_protocol = custom` i własny skrypt [tools/upload_nano_esp32.py](../tools/upload_nano_esp32.py):
w razie potrzeby 1200 bps touch, potem esptool przez port ROM. Zapisywany jest **tylko obraz aplikacji**,
do **obu** slotów OTA (0x10000 i 0x310000).

**Dlaczego tylko aplikacja i do obu slotów.**
- Pełne wgranie esptoolem (bootloader + partycje + aplikacja) nadpisałoby bootloader Arduino i mogło wyłączyć
  odzyskiwanie przez DFU z partycji `factory`.
- Który slot jest aktywny, wskazuje `otadata`. Wgrywanie przez DFU mogło przełączyć go na app1.
  Zapis do obu slotów gwarantuje, że uruchomi się nowa wersja. Kosztuje to ok. 5 s dłuższe wgrywanie.

**Konsekwencje.** Upload działa jednym kliknięciem, port wykrywany automatycznie. Zależność od pakietu `tool-esptoolpy`
w PlatformIO. Przy zmianie tablicy partycji trzeba zaktualizować `APP_SLOT_OFFSETS` w skrypcie.

---

## D2. Brak nadpisywania trybu USB

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** `platformio.ini` miał `-DARDUINO_USB_MODE=1` i `-DARDUINO_USB_CDC_ON_BOOT=1`. Pierwsza flaga przełącza USB
na sprzętowy port szeregowy ESP32-S3. Definicja płytki zakłada TinyUSB (tryb 0) i włącza `ARDUINO_USB_DFU_ON_BOOT=1`.
Po wgraniu takiego firmware płytka znikała z komputera.

**Decyzja.** Usunąć obie flagi i zostawić ustawienia USB z definicji płytki.

**Konsekwencje.** Płytka działa jako urządzenie Arduino `2341:0070` z portem szeregowym i interfejsem DFU,
`Serial` to USB CDC (TinyUSB).

---

## D3. Fabryczna tablica partycji

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** Było `board_build.partitions = default_8MB.csv`, a płytka ma 16 MB flash i fabryczną tablicę Arduino
`app3M_fat9M_fact512k_16MB.csv`. Przy wgrywaniu samej aplikacji tablica na płytce się nie zmienia, więc firmware
budowany pod inną tablicę mógłby źle adresować partycje danych.

**Decyzja.** Używać domyślnej tablicy z definicji płytki.

**Konsekwencje.** Slot aplikacji ma 3 MB (zajęte 25%). Dostępna partycja FAT 9,4 MB, np. na pliki panelu WWW.

---

## D4. Jedna pętla o stałym takcie zamiast zadań FreeRTOS

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** `Software_Architecture_2026.md` zakłada osobne zadania FreeRTOS (Radio, Drive, LiDAR…).
Kod ma jedną pętlę `loop()`, która kręciła się bez ograniczeń (ok. 3600 obiegów/s). Radio liczy czas w obiegach,
zakładając 20 ms, więc timeout failsafe 500 ms działałby po ok. 7 ms.

**Decyzja.** Zostawić jedną pętlę (super-loop), ale z **stałym taktem 20 ms** (`kControlLoopPeriodMs`):
- czekanie przez `delay()`, co oddaje procesor zadaniom Wi‑Fi, serwera WWW i USB,
- przy spóźnieniu o cały okres: liczenie (`overruns`) i ponowna synchronizacja bez serii nadrabiających obiegów,
- pomiar najdłuższego obiegu (`max`) w raporcie `STAT`.

**Dlaczego nie FreeRTOS teraz.** Obieg trwa < 1 ms z 20 ms dostępnych, więc zapas jest duży. Jedna pętla jest
deterministyczna, łatwa do debugowania i nie wymaga synchronizacji dostępu do `VehicleState`. Serwer WWW i Wi‑Fi i tak
działają we własnych zadaniach.

**Kiedy wrócić do tematu.** Gdy czujniki (UART TF-Luna, I²C MPU6050/SSD1306) zaczną wydłużać obieg albo `overruns`
zacznie rosnąć. Wtedy wolne operacje przenieść do osobnych zadań, a pętlę sterowania zostawić.

---

## D5. Numeracja pinów Dx z przeliczaniem

**Data:** 2026-12-04 (potwierdzenie stanu)

**Kontekst.** Płytka ma flagę `BOARD_HAS_PIN_REMAP`. Wartości w `pins.h` są numerami Dx, a funkcje Arduino same
przeliczają je na GPIO.

**Decyzja.** Zostać przy numerach Dx, zgodnych z nadrukiem i dokumentacją sprzętową.

**Konsekwencje.** Przy bibliotekach, które nie przeliczają pinów (np. FastLED), trzeba podawać numery GPIO.
Szczegóły i tabela: [rozdz. 2](02_sprzet.md#4-numeracja-pinów-dx-a-gpio).

---

## D6. Własny prosty logger na `Serial`

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** Firmware nie wypisywał niczego, więc nie było wiadomo, co się dzieje na płytce.

**Decyzja.** Moduł [logger](../src/utils/logger.h): `Serial.printf` z czasem, poziomem i tagiem. Logowane są zdarzenia
(zmiany stanu), a nie wszystko w każdym obiegu, plus raport co 5 s. Na starcie czekanie do 3 s na otwarcie portu.

**Dlaczego nie `ESP_LOGx` / `log_i`.** Te makra mają inny format w zależności od poziomu kompilacji i mieszają się
z komunikatami frameworka. Własny moduł daje stały format do czytania i ewentualnego parsowania.

**Konsekwencje.** Bez komputera start opóźnia się o 3 s ([rozdz. 11](11_znane_problemy.md)). Wywołanie logu kosztuje
czas obiegu, więc nie logujemy w każdym obiegu.

---

## D7. `StatusCode` to stan, a nie kod błędu

**Data:** 2026-12-04 · **Commit:** `970e744`

**Kontekst.** Bajt 0 ramki STATUS miał wartości 1 (OK) i 2 (failsafe), ale diagnostyka traktowała każdą wartość ≠ 0
jako kod błędu. Stąd stałe, fałszywe `err=1`.

**Decyzja.** Nazwany typ `protocol::StatusCode { Unknown = 0, Ok = 1, Failsafe = 2 }`. Jako błąd liczy się tylko `Failsafe`
i daje kod 2, ten sam co failsafe lokalny.

---

## D8. Dokumentacja w repozytorium, po polsku

**Data:** 2026-12-04

**Kontekst.** Rozważano Confluence.

**Decyzja.** Dokumentacja w `docs/` jako Markdown, po polsku. Opisuje stan faktyczny kodu i oddziela go od planów.

**Dlaczego.** Dokumentacja zmienia się w tym samym commicie co kod, więc się z nim nie rozjeżdża. GitHub wyświetla
Markdown i diagramy Mermaid. W razie potrzeby da się ją później wyeksportować do Confluence albo zrobić z niej stronę (MkDocs).

---

## D9. Napęd różnicowy dla kolejnej platformy (P3)

**Data:** 2026-12-18

**Kontekst.** Podwozie P1 (4 silniki DC, komendy dyskretne) nie dawało płynnej regulacji. Podwozie P2 (BLDC, ESC + serwo)
okazało się za szybkie do precyzyjnej jazdy. Docelowo projekt ma prowadzić do autonomicznego łazika podwórkowego.
Rozważane warianty: crawler z serwem i enkoderem, sensored BLDC o niskim KV, napęd różnicowy na motoreduktorach z enkoderami.

**Decyzja.** Platforma P3 ma napęd różnicowy: motoreduktory z enkoderami, mostki H i PID prędkości na ESP32.
Napęd sterowany poleceniem (v, ω) w jednostkach fizycznych, z odometrią.

**Dlaczego.** Najlepsza precyzja i odometria, obrót w miejscu, prosta fuzja z IMU i LiDAR-em. Ten sam model sterowania
skaluje się do łazika z silnikami piastowymi (P5).

**Konsekwencje.** Nowa warstwa `DriveTrain`, PID w szybszym takcie niż pętla 20 ms, zmiana poleceń w VCP.
Napęd ESC + serwo zostaje jako implementacja zgodności z P2. Plan etapów: [12. Plan rozwoju platformy](12_plan_rozwoju_platformy.md).

---

## D10. P3 jako 4WD skid-steer

**Data:** 2026-12-18

**Kontekst.** Ryzyko R1 z [planu rozwoju](12_plan_rozwoju_platformy.md#7-ryzyka-i-otwarte-pytania): 4WD skid-steer
czy 2WD z kółkiem podporowym. 2WD daje lepszą odometrię w domu i jest tańsze, 4WD lepiej radzi sobie z progami
i ma tę samą kinematykę co docelowy łazik.

**Decyzja.** P3 budujemy od razu jako 4WD skid-steer: 4 motoreduktory z enkoderami, jeden kanał MDD10A na stronę.

**Konsekwencje.** Poślizg przy skręcie trzeba kompensować żyroskopem już w P3. Lista części: [13. Lista części P3](13_lista_czesci_P3.md).

---

## D11. ESP32-S3-DevKitC-1 jako sterownik od P3

**Data:** 2026-12-18

**Kontekst.** W P3 Nano ESP32 nie mieścił wszystkich linii: trzeba było zabrać UART0 i kanał WS2812B,
a enkodery czytać tylko z dwóch kół z czterech. Brakowało też UART-u na przyszły GPS RTK.
Rozważane: ESP32-S3 na płytce z wyprowadzonymi pinami, STM32, RP2350, Teensy 4.1.

**Decyzja.** Od P3 sterownikiem bazy jest **ESP32-S3-DevKitC-1 w wersji N16R8**.

**Dlaczego.**
- Ten sam układ co Nano ESP32: firmware (pętla 20 ms, VCP, Wi-Fi, WebSocket) przechodzi bez przepisywania,
  zmienia się płytka w `platformio.ini` i `pins.h`.
- Numer pinu to numer GPIO, znika pułapka z przeliczaniem pinów (D5).
- 4 liczniki PCNT i dość pinów na 4 enkodery, UART2 w rezerwie na GPS.
- Moduł ESP32-S3-WROOM-1 można później przylutować na własnej płytce PCB (P4, P5).
- STM32 / RP2350 / Teensy oznaczałyby utratę Wi-Fi albo przepisanie warstwy sprzętowej bez wyraźnego zysku w P3.

**Konsekwencje.** Nowe środowisko w `platformio.ini`, nowy `pins.h` (bez `BOARD_HAS_PIN_REMAP`).
WS2812B jako jeden łańcuch, MPU6050 bez linii INT, wolne I/O przez MCP23017.
Nano ESP32 zostaje przy P2 i jako płytka testowa. Mapa pinów: [13. Lista części P3](13_lista_czesci_P3.md#3-połączenia-z-esp32-s3-devkitc-1-propozycja).

---

## D12. Nazewnictwo wersji: V (elektronika i firmware), P (podwozie)

**Data:** 2026-12-18

**Kontekst.** Powstaje nowa PCB pod Nano ESP32 na podwozie P2, a równolegle planowana jest platforma P3
z ESP32-S3. Rozważano oznaczenie nowej płytki jako „V2.5”.

**Decyzja.**
- **V** = generacja elektroniki i firmware, **P** = podwozie, **PCB Vx rev A, B…** = rewizje płytki jednej wersji.
- **V3** = Arduino Nano ESP32 z nową PCB, podwozie P2. Firmware V3 testujemy na nowej płytce z P2.
- **V4** = ESP32-S3-DevKitC-1, podwozie P3.
- Jeden firmware dla V3 i V4, osobne środowiska w `platformio.ini` (`env:v3_nano_p2`, `env:v4_s3_p3`).

**Dlaczego.** Wersje idą w jednej linii bez numerów pośrednich. Wspólny kod sprawia, że poprawki z testów V3
trafiają od razu do V4.

**Konsekwencje.** Wybór platformy przy budowaniu przez środowisko PlatformIO, różnice w `pins.h`,
konfiguracji platformy i implementacji `DriveTrain`.
