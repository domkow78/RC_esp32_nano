# 2. Sprzęt

Źródła: [Hardware_Architecture_2026.md](../Hardware_Architecture_2026.md), [Hardware_Design_Rules_2026.md](../Hardware_Design_Rules_2026.md),
[pins.h](../src/config/pins.h), definicja płytki w PlatformIO (`arduino_nano_esp32`) i plik wariantu
`variants/arduino_nano_nora/pins_arduino.h` z pakietu `framework-arduinoespressif32`.

## 1. Moduły

| Moduł | Interfejs | Zasilanie | Stan w firmware |
|---|---|---|---|
| Arduino Nano ESP32 (ESP32-S3, 16 MB flash, 8 MB PSRAM) | — | VIN z Buck LOGIC 6 V | ✅ |
| nRF24L01 | SPI + CE, CSN, IRQ | osobne LDO 3,3 V | ❌ atrapa sterownika |
| ESC (napęd) | PWM 50 Hz | z akumulatora | ⚠️ kod gotowy |
| Serwo skrętu | PWM 50 Hz | Buck AUX 5 V | ⚠️ kod gotowy |
| TF-Luna (LiDAR) | UART1 | Buck AUX 5 V | ❌ brak |
| MPU6050 (IMU) | I²C + INT | 3,3 V z Arduino | ❌ brak |
| SSD1306 (OLED) | I²C | 3,3 V z Arduino | ❌ brak |
| WS2812B, 3 kanały | GPIO (dane przez bufor 5 V) | Buck AUX 5 V | ❌ brak |
| Pomiar akumulatora | ADC | dzielnik 33 kΩ / 10 kΩ | ❌ brak |

Parametry układu odczytane z działającej płytki: ESP32-S3 rev 0, 2 rdzenie, 240 MHz, flash 16 384 KB, PSRAM 8189 KB.

## 2. Zasilanie

```mermaid
flowchart LR
    BAT["LiPo 3S<br/>(9,0–12,6 V)"] --> FER["Ferryt wejściowy"]
    FER --> ESC["ESC"]
    FER --> BL["Buck LOGIC 6 V"]
    FER --> BA["Buck AUX 5 V"]
    BL --> NANO["Nano ESP32 (VIN)"]
    BL --> LDO["LDO 3,3 V"] --> FRF["Ferryt + 100 µF + 100 nF"] --> RF["nRF24L01"]
    NANO -- "3,3 V" --> I2C["MPU6050, SSD1306"]
    BA --> AUX["Serwo, TF-Luna, WS2812B"]
    BAT --> DIV["Dzielnik 33k/10k"] --> ADC["A0 (ADC)"]
```

- **Masa w gwiazdę** z osobnymi gałęziami dla ESC, Buck LOGIC i Buck AUX. Każdy sygnał zewnętrzny prowadzony razem z GND.
- **nRF24L01 ma osobne LDO.** Moduł jest wrażliwy na zakłócenia zasilania; zasilanie z pinu 3,3 V Arduino często powoduje zrywanie łącza.
- **Pomiar akumulatora:** dzielnik 33 kΩ / 10 kΩ daje współczynnik 4,3 (`kBatteryDividerRatio` w [calibration.h](../src/config/calibration.h)).
  Przy pełnym akumulatorze 12,6 V na A0 jest 2,93 V, czyli w zakresie ADC.
  Progi z konfiguracji: niski poziom 10,8 V, krytyczny 10,2 V. Pomiar nie jest jeszcze zaimplementowany.

## 3. Kondycjonowanie sygnałów

| Sygnał | Tor | Po co |
|---|---|---|
| PWM ESC | ESP32 → SN74LVC2G17 (3,3 V) → 47 Ω → ESC | bufor chroni pin ESP32, rezystor tłumi odbicia |
| PWM serwa | ESP32 → SN74LVC2G17 (3,3 V) → 47 Ω → serwo | jak wyżej |
| WS2812B (×3) | ESP32 → SN74AHCT1G125 (5 V) → 330 Ω → LED | WS2812B wymaga poziomu logicznego 5 V |
| SPI (nRF24) | rezystory szeregowe 22–33 Ω przy ESP32 | ograniczenie zakłóceń |

Szczegóły EMC (ferryty, kondensatory, płaszczyzna masy) są w [Hardware_Design_Rules_2026.md](../Hardware_Design_Rules_2026.md).

## 4. Numeracja pinów: Dx a GPIO

Nano ESP32 ma dwa sposoby numerowania pinów:

- **numer Arduino** (D0–D13, A0–A7), zgodny z nadrukiem na płytce,
- **numer GPIO** układu ESP32-S3, zupełnie inny.

Definicja płytki w PlatformIO ustawia flagę `BOARD_HAS_PIN_REMAP`. Dzięki niej:

- liczby w [pins.h](../src/config/pins.h) (np. `5`) oznaczają **piny Dx** (D5),
- funkcje Arduino same przeliczają Dx na GPIO: `pinMode`, `digitalWrite`, `digitalRead`, `attachInterrupt`,
  `analogRead`, `ledcAttachPin`, `rmtInit` i kilka innych (lista w `cores/esp32/io_pin_remap.h`).

### Pełna tabela pinów

| Pin płytki | GPIO | Funkcja w projekcie | Stała w `pins.h` | Uwagi |
|---|---|---|---|---|
| D0 | 44 | — (UART0 RX) | — | wolny |
| D1 | 43 | — (UART0 TX) | — | wolny |
| D2 | 5 | nRF24 IRQ | `kPinNrf24Irq = 2` | |
| D3 | 6 | MPU6050 INT | `kPinMpu6050Int = 3` | |
| D4 | 7 | — | — | wolny |
| D5 | 8 | **PWM ESC** | `kPinEscPwm = 5` | kanał LEDC 0 |
| D6 | 9 | **PWM serwa** | `kPinServoPwm = 6` | kanał LEDC 1 |
| D7 | 10 | UART1 RX ← TF-Luna TX | `kPinTfLunaRx = 7` | |
| D8 | 17 | UART1 TX → TF-Luna RX | `kPinTfLunaTx = 8` | |
| D9 | 18 | nRF24 CE | `kPinNrf24Ce = 9` | |
| D10 | 21 | nRF24 CSN | `kPinNrf24Csn = 10` | domyślny SS |
| D11 | 38 | SPI MOSI | `kPinSpiMosi = 11` | domyślne SPI |
| D12 | 47 | SPI MISO | `kPinSpiMiso = 12` | domyślne SPI |
| D13 | 48 | SPI SCK | `kPinSpiSck = 13` | **to też wbudowana dioda LED** |
| A0 | 1 | pomiar akumulatora | `kPinBatteryAdc = A0` | ADC1, działa razem z Wi‑Fi |
| A1 | 2 | WS2812B kanał 1 | `kPinWs2812Channel1 = A1` | |
| A2 | 3 | WS2812B kanał 2 | `kPinWs2812Channel2 = A2` | GPIO3 to pin strapping |
| A3 | 4 | WS2812B kanał 3 | `kPinWs2812Channel3 = A3` | |
| A4 | 11 | I²C SDA (MPU6050, SSD1306) | brak (domyślne `Wire`) | |
| A5 | 12 | I²C SCL (MPU6050, SSD1306) | brak (domyślne `Wire`) | |
| A6 | 13 | — | — | wolny |
| A7 | 14 | — | — | wolny |
| LED R / G / B | 46 / 0 / 45 | — | — | wbudowana dioda RGB; GPIO0, 45, 46 to piny strapping |

Mapa pinów została sprawdzona 2026-12-04: brak konfliktów, ESC i serwo mają osobne kanały LEDC.

### Pułapki

1. **Biblioteki, które nie przeliczają pinów.** Przy włączonym przeliczaniu stałe `A0`–`A7` mają wartości 17–24,
   a nie numery GPIO. Biblioteka, która użyje takiej liczby wprost jako GPIO, steruje innym pinem:
   - `A1` = 18 trafi na GPIO18, czyli **D9 = nRF24 CE**,
   - `A2` = 19 i `A3` = 20 trafią na GPIO19 i GPIO20, czyli **linie USB**. Płytka zniknie wtedy z komputera.

   Tak zachowuje się m.in. **FastLED** (numer pinu w szablonie, bez przeliczania). Przy integracji WS2812B trzeba
   podać prawdziwe numery GPIO (2, 3, 4) albo użyć biblioteki opartej na `rmtInit`.
2. **UART dla TF-Luna.** `Serial1.begin(baud, config, rx, tx)` nie jest na liście przeliczanych funkcji.
   Przy integracji trzeba sprawdzić, czy podać D7/D8, czy GPIO10/GPIO17.
3. **D13 = dioda LED.** Dioda będzie migać przy każdej transmisji SPI. To normalne.
4. **ADC2 nie działa przy włączonym Wi‑Fi.** Dlatego akumulator jest na A0 (ADC1). Nie przenosić go na pin ADC2.
5. **Piny strapping** (GPIO0, 3, 45, 46) są odczytywane przy starcie. Nie należy wymuszać na nich stanów
   zewnętrznie w momencie resetu.

## 5. USB i port szeregowy

- Złącze USB-C jest podłączone bezpośrednio do USB układu ESP32-S3 (GPIO19/20). Nie ma osobnego konwertera USB-UART.
- Firmware działa w trybie **TinyUSB** (domyślnym dla tej płytki). Widać go w systemie jako urządzenie Arduino
  `VID:PID 2341:0070` z portem szeregowym (logi) i interfejsem DFU.
- W trybie programowania ROM płytka jest widoczna jako `303A:1001` („USB JTAG/serial debug unit”) z innym numerem COM.
- Logi idą przez USB (`Serial` = USB CDC), a nie przez UART0 na D0/D1.
  Dokument sprzętowy opisuje UART0 jako „Programming / Debug”, co dla tej płytki jest nieaktualne.

Szczegóły wgrywania i odzyskiwania: [7. Budowanie, wgrywanie, debug](07_budowanie_wgrywanie_debug.md).

## 6. Pamięć flash i partycje

Płytka używa fabrycznej tablicy partycji Arduino `app3M_fat9M_fact512k_16MB.csv`:

| Partycja | Typ | Adres | Rozmiar | Rola |
|---|---|---|---|---|
| nvs | data | 0x9000 | 20 KB | ustawienia (NVS) |
| otadata | data | 0xE000 | 8 KB | który slot aplikacji uruchomić |
| app0 | app (ota_0) | 0x10000 | 3 MB | **aplikacja** |
| app1 | app (ota_1) | 0x310000 | 3 MB | **aplikacja** (drugi slot) |
| ffat | data | 0x610000 | 9,4 MB | system plików FAT (nieużywany) |
| factory | app | 0xF70000 | 512 KB | awaryjny program Arduino do odzyskiwania przez DFU |
| coredump | data | 0xFF0000 | 64 KB | zrzut po awarii |

Nasz skrypt wgrywania zapisuje firmware **do obu slotów** (app0 i app1). Bootloadera, tablicy partycji i partycji
`factory` nie rusza. Uzasadnienie: [decyzja D1](10_dziennik_decyzji.md#d1-wgrywanie-przez-esptool-zamiast-dfu).
