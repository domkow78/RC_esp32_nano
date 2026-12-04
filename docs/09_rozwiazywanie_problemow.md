# 9. Rozwiązywanie problemów

Format: **objaw → przyczyna → co zrobić**. Najpierw zawsze warto zajrzeć do logów ([rozdz. 7](07_budowanie_wgrywanie_debug.md#5-logi)).

## Wgrywanie i USB

### Po wgraniu płytka znika z komputera (brak portu COM, brak urządzenia USB)

- **Przyczyna (2026-12-04):** w `platformio.ini` była flaga `-DARDUINO_USB_MODE=1`. Przełączała USB w tryb niezgodny
  z domyślnym trybem tej płytki (TinyUSB).
- **Co zrobić:** nie dodawać flag `ARDUINO_USB_MODE` ani `ARDUINO_USB_CDC_ON_BOOT`. Płytkę odzyskać przez B1 → GND + RST
  i wgrać poprawny firmware.
- **Inne możliwe przyczyny:** firmware zawiesza się lub restartuje w pętli przed uruchomieniem USB.
  Diagnoza: tryb programowania (B1 → GND), wgranie wersji z samym logowaniem.

### `No DFU capable USB device available`

- **Przyczyna:** użyto standardowego wgrywania DFU. Po 1200 bps touch płytka przechodzi w tryb programowania ROM (`303A:1001`),
  a `dfu-util` szuka urządzenia `2341:0070`.
- **Co zrobić:** upewnić się, że `platformio.ini` ma `upload_protocol = custom` i `extra_scripts = tools/pio_upload_esptool.py`.

### `[upload] ERROR: Nano ESP32 not found on USB`

- **Przyczyna:** płytka nie jest podłączona, kabel nie przenosi danych albo firmware się zawiesił.
- **Co zrobić:** sprawdzić kabel i port. Jeśli nie pomaga: B1 → GND, RST, rozłączyć B1, ponowić Upload.

### `[upload] ERROR: download port did not appear within 15 s`

- **Przyczyna:** płytka nie zareagowała na 1200 bps touch, np. firmware się zawiesił albo port jest zajęty przez inny program.
- **Co zrobić:** zamknąć monitor portu i inne terminale. Jeśli nie pomaga: B1 → GND + RST.

### `[upload] (port closed during touch: ... PermissionError ...)`

- **To nie błąd.** Płytka restartuje się w trakcie zamykania portu. Skrypt idzie dalej.

### Płytka „zamarła” po zamknięciu terminala szeregowego; w systemie widać inny COM (`USB JTAG/serial debug unit`)

- **Przyczyna:** terminal przy zamykaniu wysłał sekwencję DTR/RTS, którą płytka rozumie jako polecenie przejścia w tryb
  programowania. Tak robi np. `System.IO.Ports.SerialPort` z .NET (PowerShell), a możliwe, że także niektóre inne terminale.
- **Co zrobić:** nacisnąć RST albo uruchomić Upload. Do logów używać monitora PlatformIO, który tego nie robi.

### Upload działa, ale po resecie płytka nie wraca na COM (ostrzeżenie `application serial port did not appear`)

- **Przyczyna:** nowy firmware nie uruchamia się poprawnie (np. crash na starcie) albo komputer wolno rozpoznaje urządzenie.
- **Co zrobić:** nacisnąć RST. Jeśli dalej nic: B1 → GND + RST, wgrać poprzednią działającą wersję, porównać zmiany.

## Logi

### Monitor nic nie pokazuje

- Firmware loguje dopiero po otwarciu portu, a starsze komunikaty przepadają. Logi pojawiają się co najmniej co 5 s
  (`STAT`). Jeśli przez 5 s nic nie ma:
  - sprawdzić, czy monitor otworzył właściwy port (`pio device list`, szukać `2341:0070`),
  - sprawdzić, czy płytka nie jest w trybie programowania (port `303A:1001`), a jeśli tak, nacisnąć RST.

### Brakuje logów startu

- Firmware czeka na otwarcie portu tylko 3 s. Użyj `pio run -t upload -t monitor`.

### `reset reason: unknown (0)`

- Normalne po resecie przez USB (np. po wgraniu). Po włączeniu zasilania powinno być `power-on`.

### `reset reason: BROWNOUT (power dip)`

- Napięcie zasilania spadło poniżej progu. Typowo przy starcie silnika albo słabym zasilaniu z USB przy pracy Wi‑Fi.
  Sprawdzić zasilanie Buck LOGIC i masy ([rozdz. 2](02_sprzet.md#2-zasilanie)).

### `reset reason: PANIC (crash)` albo `... watchdog`

- Błąd programu albo zawieszenie. Przy `CORE_DEBUG_LEVEL=3` framework wypisuje przed restartem zrzut stosu.
  Trzeba go złapać w monitorze. Do zdekodowania adresów służy `monitor_filters = esp32_exception_decoder` w `platformio.ini`.

## Praca systemu

### `err=1` w raporcie `STAT`

- **Naprawione 2026-12-04.** STATUS z kodem `Ok` (1) był liczony jako błąd. Jeśli wróci, sprawdzić `updateDiagnostics()`.

### `loop=` znacznie więcej niż 50/s

- **Naprawione 2026-12-04.** Brak stałego taktu. Jeśli wróci, sprawdzić `SystemManager::update()`.

### `loop=` mniej niż 50/s albo rośnie `overruns`

- Pętla jest przeciążona: jakiś moduł blokuje (np. `delay()` w sterowniku, długie operacje I²C/UART) albo zadania o wyższym
  priorytecie zabierają czas. Sprawdzić `max` w `STAT`, a zmiany wprowadzone od ostatniej dobrej wersji wyszukać przez `git bisect`.

### Failsafe nigdy się nie włącza

- **Przyczyna:** sterownik nRF24 to atrapa w trybie pętli zwrotnej, więc łącze jest zawsze aktywne.
  Rozwiązanie: implementacja sterownika RF24 ([rozdz. 11](11_znane_problemy.md)).

### ESC nie reaguje

- Pierwsze 1,5 s po starcie ESC dostaje tylko neutral (uzbrajanie). Sprawdzić `ESC armed=ON` w `STAT`.
- Sprawdzić `mode`: w `SafeStop` gaz jest zerowany.
- Z atrapą radia polecenia gazu zawsze wynoszą 0.

## Wi‑Fi i WWW

### Telefon nie otwiera `http://192.168.4.1/health`

- Telefon wysyła zapytanie przez dane komórkowe, bo sieć płytki nie ma internetu. Wybrać „Pozostań połączony” albo
  wyłączyć dane komórkowe.
- Wpisać adres z `http://`.
- Sprawdzić w logach `WIFI : client connected`.

### `http://192.168.4.1/` zwraca 404

- **To nie usterka:** panel nie jest jeszcze serwowany ([rozdz. 6](06_www_i_telemetria.md#5-panel-www)).

### Sieci `RC_ESP32_NANO_V3` nie widać

- Sprawdzić w logach `WIFI : access point UP`. Komunikat `FAILED to start` oznacza problem z Wi‑Fi.
- Słaby sygnał (np. 18% z kilku metrów): antena jest na płytce, więc nie zasłaniać jej metalem ani przewodami.
