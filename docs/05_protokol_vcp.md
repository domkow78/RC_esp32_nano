# 5. Protokół VCP

VCP (Vehicle Communication Protocol) to binarny protokół między nadajnikiem a pojazdem.
Specyfikacja: [VCP_Specification_v1.0.md](../VCP_Specification_v1.0.md). Implementacja: [src/protocol/vcp.h](../src/protocol/vcp.h),
[src/utils/crc.cpp](../src/utils/crc.cpp) i [src/services/radio_service.cpp](../src/services/radio_service.cpp).

> **Ważne:** implementacja **nie jest zgodna** ze specyfikacją v1.0 (bajt startu, kolejność pól, numery typów,
> zakresy i układ danych). Ten rozdział opisuje **to, co robi kod**. Różnice zebrane są w [sekcji 7](#7-różnice-między-kodem-a-specyfikacją-v10).
> Nadajnik V3 musi używać tego samego formatu co pojazd, więc przed jego napisaniem trzeba zdecydować,
> która wersja obowiązuje.

## 1. Ramka

| Bajt | Pole | Rozmiar | Wartość / opis |
|---|---|---|---|
| 0 | SYNC | 1 | `0xAA` |
| 1 | TYPE | 1 | typ pakietu (tabela niżej) |
| 2 | VERSION | 1 | `1` |
| 3 | SEQ | 1 | numer sekwencyjny 0–255 |
| 4 | FLAGS | 1 | flagi (tabela niżej) |
| 5 | LENGTH | 1 | długość danych, 0–24 |
| 6 … 5+N | PAYLOAD | N | dane |
| 6+N, 7+N | CRC16 | 2 | **big-endian** (najpierw starszy bajt) |

- Rozmiar ramki: `8 + N` bajtów, maksymalnie **32 B**, czyli dokładnie jeden pakiet nRF24L01.
- Wartości wielobajtowe w danych (int16, float) są zapisywane **little-endian**. Wyjątkiem jest CRC.

### Dekodowanie odrzuca ramkę, gdy

- bufor ma mniej niż 8 bajtów,
- `SYNC ≠ 0xAA`,
- `VERSION ≠ 1`,
- `LENGTH > 24`,
- bufor jest krótszy niż `8 + LENGTH`,
- CRC się nie zgadza.

Numer sekwencyjny jest zapisywany (`lastReceivedSequence_`), ale **nie jest sprawdzany**: nie są wykrywane
duplikaty ani zgubione ramki.

## 2. CRC

**CRC-16/CCITT-FALSE**: wielomian `0x1021`, wartość początkowa `0xFFFF`, bez odbicia bitów, bez XOR na końcu.
Liczone po bajtach 0 … 5+N (nagłówek i dane).

Wartość kontrolna dla tego wariantu: `crc16("123456789") = 0x29B1`. Przydaje się do sprawdzenia implementacji w nadajniku.

## 3. Typy pakietów (w kodzie)

| ID | Typ | Kierunek | Obsługa w pojeździe |
|---|---|---|---|
| 0 | CONTROL | nadajnik → pojazd | ✅ dekodowany |
| 1 | TELEMETRY | pojazd → nadajnik | ✅ wysyłany co 100 ms; dekodowany przy odbiorze |
| 2 | HEARTBEAT | nadajnik → pojazd | ✅ dekodowany |
| 3 | STATUS | pojazd → nadajnik | ✅ wysyłany; dekodowany przy odbiorze |
| 4 | CONFIG_GET | — | ❌ tylko zdefiniowany |
| 5 | CONFIG_SET | — | ❌ tylko zdefiniowany |
| 6 | DEBUG | — | ❌ tylko zdefiniowany |
| 7 | BOOTLOADER | — | ❌ tylko zdefiniowany |

## 4. Flagi (w kodzie)

| Maska | Nazwa | Użycie |
|---|---|---|
| `0x01` | AckRequested | nieużywana |
| `0x02` | EmergencyStop | nieużywana (e‑stop jest w danych CONTROL) |
| `0x04` | FailsafeActive | ustawiana przy timeoucie, ale **nigdy nie trafia do wysłanej ramki**, patrz [rozdz. 11](11_znane_problemy.md) |
| `0x80` | Reserved | — |

Pojazd wysyła wszystkie ramki z `FLAGS = 0`.

## 5. Dane poszczególnych typów

### CONTROL (nadajnik → pojazd), minimum 7 bajtów

| Bajt | Typ | Pole | Uwagi |
|---|---|---|---|
| 0–1 | int16 LE | throttle | używany zakres −255…255 (wartości spoza są przycinane) |
| 2–3 | int16 LE | steering | używany zakres −100…100 (przycinane) |
| 4 | uint8 | mode | **ignorowany** |
| 5 | uint8 | lights | ≠ 0 → światła (pole zapisywane, nieużywane) |
| 6 | uint8 | emergencyStop | ≠ 0 → przejście w `SafeStop` |

### HEARTBEAT (nadajnik → pojazd), minimum 4 bajty

| Bajt | Typ | Pole |
|---|---|---|
| 0–1 | uint16 LE | uptime nadajnika (ms, przepełnia się co 65,5 s) |
| 2 | uint8 | stan łącza wg nadajnika |
| 3 | uint8 | kod błędu nadajnika → trafia do `systemErrorCode` |

### STATUS (pojazd → nadajnik), 2 bajty

| Bajt | Pole | Wartości |
|---|---|---|
| 0 | statusCode | `0` Unknown, `1` Ok, `2` Failsafe (`protocol::StatusCode`) |
| 1 | statusFlags | bit 0: łącze aktywne, bit 1: timeout heartbeatu |

`statusCode` to **stan**, a nie kod błędu. Wartość `1` (Ok) przez pomyłkę była raportowana jako błąd 1.
Naprawione 2026-12-04, patrz [decyzja D7](10_dziennik_decyzji.md#d7-statuscode-to-stan-a-nie-kod-błędu).

### TELEMETRY (pojazd → nadajnik), 24 bajty

| Bajt | Typ | Pole | Źródło | Stan |
|---|---|---|---|---|
| 0–3 | float LE | napięcie akumulatora [V] | `battery.voltage` | zawsze 0 (brak pomiaru) |
| 4–7 | float LE | prąd akumulatora [A] | `battery.current` | zawsze 0 |
| 8–11 | float LE | kurs z IMU [°] | `imu.heading` | zawsze 0 |
| 12–15 | float LE | odległość LiDAR [cm] | `lidar.distanceCm` | zawsze 0 |
| 16–17 | int16 LE | RSSI | z ostatniego odebranego TELEMETRY | patrz uwaga |
| 18 | uint8 | utrata pakietów [%] | jak wyżej | patrz uwaga |
| 19 | uint8 | flagi błędów | jak wyżej | patrz uwaga |
| 20–21 | int16 LE | gaz podany na ESC | `escAppliedThrottle` | ✅ |
| 22 | int8 | skręt podany na serwo | `servoAppliedSteering` | ✅ |
| 23 | uint8 | flagi napędu | bit 0: hamulec, bit 1: ESC uzbrojony | ✅ |

Uwaga: RSSI, utrata pakietów i flagi błędów są przepisywane z **odebranej** ramki TELEMETRY. Pojazd nie mierzy ich sam.

## 6. Harmonogram nadawania (pojazd)

`RadioService::update()` w każdym obiegu 20 ms wysyła jedną ramkę:

| Obieg | Ramka | Częstotliwość | Rozmiar |
|---|---|---|---|
| co 5. (`licznik % 5 == 0`) | TELEMETRY | 10 Hz | 32 B |
| pozostałe | STATUS | 40 Hz | 10 B |

Numer sekwencyjny = młodszy bajt licznika obiegów radia.

## 7. Różnice między kodem a specyfikacją v1.0

| Element | Specyfikacja v1.0 | Kod |
|---|---|---|
| bajt SYNC | `0x55` | `0xAA` |
| kolejność pól nagłówka | …, FLAGS (3), SEQ (4) | …, SEQ (3), FLAGS (4) |
| numery typów | od `0x01` (CONTROL = 1 … STATUS = 4) | od `0` (CONTROL = 0 … STATUS = 3) |
| typy CONFIG_REPLY, BOOT_BEGIN/DATA/VERIFY/END | są | brak (jest jeden BOOTLOADER = 7) |
| flagi | bit 0 ACK req, 1 ACK, 2 E‑stop, 3 config changed, 4 failsafe | `0x01` ACK req, `0x02` E‑stop, `0x04` failsafe |
| kolejność bajtów CRC | nieokreślona | big-endian |
| CONTROL: zakres gazu i skrętu | −1000…1000 | −255…255 i −100…100 |
| CONTROL: bajty 4–7 | tryb, przyciski, światła, rezerwa | tryb (ignorowany), światła, e‑stop |
| TELEMETRY: układ | uint16 mV, int16 mA, uint8 %, int8 RSSI, uint8 strata, uint16 mm, uint8 tryb, uint16 flagi | 4 × float, int16 RSSI, uint8, uint8, int16, int8, uint8 (tabela wyżej) |
| HEARTBEAT | bajt 0: stan węzła, bajt 1: rezerwa | uint16 uptime, stan łącza, kod błędu |
| STATUS: zawartość | wersja firmware, rewizja sprzętu, wersja protokołu, uptime, przyczyna restartu | kod stanu + flagi łącza |
| STATUS: częstotliwość | 2 Hz | 40 Hz |
| timeouty | 100 / 200 / 300 / 500 ms (stopniowane) | tylko 500 ms |

Rekomendacja: przed napisaniem nadajnika V3 ustalić jedną wersję (poprawić kod albo specyfikację) i dopisać
test kodowania i dekodowania ramek na komputerze. Pozycja w [rozdz. 11](11_znane_problemy.md).
