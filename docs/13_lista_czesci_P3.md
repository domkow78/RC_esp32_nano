# 13. Lista części – platforma P3 (wersja V4)

Proponowana lista części dla **P3, domowej platformy z napędem różnicowym**.
Założenia i cele etapu: [12. Plan rozwoju platformy](12_plan_rozwoju_platformy.md#41-p3--platforma-domowa-z-napędem-różnicowym-etap-bieżący).

> **Status:** propozycja do zatwierdzenia (2026-12-18). Ceny są orientacyjne (grudzień 2026, brutto)
> i służą do oszacowania budżetu. Przed zakupem sprawdzić aktualną ofertę.
> Moduły z V3, które już są w projekcie (nRF24, Buck'i, TF-Luna, MPU6050, OLED), nie wchodzą do tej listy.
> Nowy jest sterownik: od P3 **ESP32-S3-DevKitC-1** zamiast Nano ESP32 ([D11](10_dziennik_decyzji.md#d11-esp32-s3-devkitc-1-jako-sterownik-od-p3)).

---

## 1. Konfiguracja: 4WD skid-steer

**Decyzja (2026-12-18, [D10](10_dziennik_decyzji.md#d10-p3-jako-4wd-skid-steer)):** P3 to 4WD skid-steer, cztery motoreduktory z enkoderami.
To ta sama kinematyka co docelowy łazik (P5), więc problemy z poślizgiem przy skręcie poznajemy i rozwiązujemy już w domu.
Odometrię kół korygujemy żyroskopem.

---

## 2. Lista części

### 2.1 Napęd

| # | Część | Ilość | Kluczowe parametry | Orient. cena | Uwagi |
|---|---|---|---|---|---|
| N1 | **Motoreduktor JGB37‑520 12 V z enkoderem Halla**, przełożenie ok. 1:56 (ok. 178 obr./min) | 4 | wał 6 mm (D), enkoder AB 11 imp./obr. silnika, zasilanie enkodera 3,3–5 V | 50–80 zł/szt. | AliExpress / Allegro. Brać **jedną partię** z tym samym przełożeniem |
| N2 | **Cytron MDD10A**, dwukanałowy sterownik silników DC | 1 | 5–30 V, 10 A ciągłe / 30 A szczyt na kanał, wejścia PWM + DIR, logika 3,3 V | ok. 95–100 zł | Botland, Kamami. Jeden kanał na stronę (2 silniki równolegle) |
| N3 | Koła gumowe 80–90 mm z piastą na wał 6 mm | 4 | przyczepne, gumowe | 15–30 zł/szt. | zestawy „koło 85 mm + łącznik heks 6 mm” do JGB37 albo Pololu 84 mm + adapter 6 mm |
| N4 | Kątownik mocujący do silnika 37 mm | 4 | stal/aluminium, śruby M3 | 5–10 zł/szt. | często w zestawie z silnikiem; można wydrukować w PETG |

**Dlaczego MDD10A, a nie DRV8874.** Silnik JGB37‑520 12 V pobiera ok. 1,2 A znamionowo i do ok. 3,5 A przy zablokowaniu.
Dwa silniki na stronę to do ok. 7 A chwilowo. DRV8874 (2,1 A ciągłe) wymagałby osobnego mostka na każdy silnik
i 8 linii sterujących. MDD10A ma duży zapas prądu, potrzebuje tylko 4 linii i nadaje się też do mocniejszych silników w P4.
Minus: **brak pomiaru prądu**, dlatego dochodzi czujnik E4.

**Dobór przełożenia.** Przy 3S (11,1 V nominalnie) i kole 85 mm (obwód 0,267 m):

| Przełożenie | Obr./min przy 12 V | Maks. prędkość | Impulsy na obrót koła (×4) | Droga na impuls |
|---|---|---|---|---|
| ok. 1:30 | ok. 330 | ok. 1,4 m/s | ok. 1320 | 0,20 mm |
| **ok. 1:56** | **ok. 178** | **ok. 0,75 m/s** | **ok. 2460** | **0,11 mm** |
| ok. 1:90 | ok. 110 | ok. 0,45 m/s | ok. 3960 | 0,07 mm |

1:56 daje sensowną prędkość w domu z zapasem dla regulatora i dużym momentem.
Limit prędkości w firmware ustawić na ok. 0,6 m/s, żeby PID miał zapas napięcia przy słabszym akumulatorze.

### 2.2 Rama i mechanika

| # | Część | Ilość | Uwagi |
|---|---|---|---|
| M1 | Płyta podstawy | 1 | druk 3D w PETG (dysza 1 mm daje mocne ścianki) albo płyta aluminiowa 3 mm. Rozstaw kół ok. 200 mm |
| M2 | Druga płyta (piętro elektroniki) + tuleje dystansowe M3 | 1 kpl. | miejsce na ESP32-S3-DevKitC-1, nRF24, Buck'i, MDD10A |
| M3 | Uchwyt TF-Luna z przodu + uchwyt OLED | 1 kpl. | druk 3D |
| M4 | Uchwyt akumulatora 3S z rzepem | 1 | akumulator nisko, między osiami |
| M5 | Śruby, nakrętki M3, podkładki, zestaw tulei | 1 kpl. | |

Rama powinna przewidywać **miejsce na LiDAR 2D na górze** (ok. 70 × 70 mm) na przyszły etap P4.

### 2.3 Zasilanie i bezpieczeństwo

| # | Część | Ilość | Uwagi | Orient. cena |
|---|---|---|---|---|
| Z1 | Wyłącznik awaryjny grzybkowy, ≥ 10 A DC | 1 | w gałęzi zasilania MDD10A; zalecany w P3, wymagany od P4 | 20–40 zł |
| Z2 | Bezpiecznik samochodowy 10 A + gniazdo | 1 | gałąź silników | 10 zł |
| Z3 | Złącza XT60 (para) + przewód silikonowy 14–16 AWG | 1 kpl. | gałąź silników; 20–22 AWG do silników | 20–30 zł |
| Z4 | Kondensator elektrolityczny 470–1000 µF / 25 V przy wejściu MDD10A | 1 | tłumi skoki napięcia przy hamowaniu silników | 5 zł |

Tor zasilania z [rozdz. 2](02_sprzet.md#2-zasilanie) zostaje. Gałąź „ESC” staje się gałęzią **MDD10A**:
`LiPo → ferryt → bezpiecznik → wyłącznik awaryjny → MDD10A`. Buck LOGIC i Buck AUX bez zmian.
Serwo nie jest już potrzebne, więc Buck AUX zasila tylko TF-Luna i WS2812B.

### 2.4 Elektronika i czujniki (dodatkowe)

| # | Część | Ilość | Uwagi | Orient. cena |
|---|---|---|---|---|
| E0 | **ESP32-S3-DevKitC-1, wersja N16R8** (moduł ESP32-S3-WROOM-1, 16 MB flash, 8 MB PSRAM) | 1 | ten sam układ co Nano ESP32, wszystkie piny wyprowadzone, 2 porty USB-C; sprawdzić wersję N16R8 | 50–90 zł |
| E1 | Złącza do enkoderów (XH2.54 / PH2.0, zależnie od silnika) + przewody | 4 kpl. | sprawdzić typ złącza w wybranym silniku | 15 zł |
| E2 | Rezystory 10 kΩ (pull-down) | 3 | na liniach PWM (silniki nie drgną przy resecie) i na GPIO46 (pin strapping) | — |
| E3 | Kondensatory 100 nF na liniach enkoderów (opcjonalnie) | 8 | filtr zakłóceń od szczotek silnika | — |
| E4 | **INA226** – moduł pomiaru prądu i napięcia (I²C) | 1 | prąd gałęzi silników → wykrywanie zablokowania, zużycie energii; wspólna magistrala z MPU6050 i OLED | 15–25 zł |
| E6 | *(opcjonalnie)* **MCP23017** – ekspander 16 linii I/O (I²C) | 1 | wolne wejścia i wyjścia: stan wyłącznika awaryjnego, zderzaki (P4), dodatkowe LED | 10–20 zł |
| E5 | *(opcjonalnie)* **BNO085** – IMU z fuzją na pokładzie | 1 | lepsza stabilność kursu niż MPU6050; patrz niżej | 100–150 zł |

**MPU6050 czy BNO085.** Na start wystarczy MPU6050, który już jest w projekcie: żyroskop z kalibracją offsetu
przy postoju, w fuzji z enkoderami. Jeśli kryterium „obrót 360° z błędem < 3°” okaże się trudne do spełnienia,
wymienić na BNO085 (tryb *game rotation vector*, bez magnetometru, bo w domu pole magnetyczne jest zakłócone).
To ta sama magistrala I²C i to samo miejsce na płycie.

---

## 3. Połączenia z ESP32-S3-DevKitC-1 (propozycja)

Na tej płytce **numer pinu to numer GPIO**, bez przeliczania Dx ↔ GPIO jak w Nano ESP32.
Czytamy **wszystkie 4 enkodery**: ESP32-S3 ma 4 sprzętowe liczniki PCNT, po jednym na enkoder (zliczanie ×4).
Porównanie kół jednej strony pozwala wykryć poślizg i zablokowanie pojedynczego koła.

| Funkcja | GPIO | Peryferium | Uwagi |
|---|---|---|---|
| MDD10A PWM lewa strona | 4 | LEDC | ok. 20 kHz, pull-down 10 kΩ |
| MDD10A DIR lewa strona | 5 | GPIO | |
| MDD10A PWM prawa strona | 6 | LEDC | ok. 20 kHz, pull-down 10 kΩ |
| MDD10A DIR prawa strona | 7 | GPIO | |
| Enkoder przedni lewy A / B | 39 / 40 | PCNT 0 | |
| Enkoder przedni prawy A / B | 41 / 42 | PCNT 1 | |
| Enkoder tylny lewy A / B | 47 / 2 | PCNT 2 | |
| Enkoder tylny prawy A / B | 3 / 48 albo 38 | PCNT 3 | GPIO3 to pin strapping JTAG, bez znaczenia przy domyślnych eFuse; patrz uwaga o diodzie RGB |
| I²C SDA / SCL | 8 / 9 | I²C | MPU6050, SSD1306, INA226, (MCP23017) |
| nRF24 CSN / MOSI / SCK / MISO | 10 / 11 / 12 / 13 | SPI2 (FSPI) | domyślne piny IO_MUX, najszybsza ścieżka |
| nRF24 CE / IRQ | 14 / 21 | GPIO | |
| TF-Luna: TX ESP → RX czujnika / RX ESP ← TX czujnika | 17 / 18 | UART1 | |
| GPS RTK: TX / RX | 15 / 16 | UART2 | **rezerwa** na testy RTK |
| Pomiar akumulatora | 1 | ADC1 | ADC1 działa razem z Wi-Fi |
| WS2812B (jeden łańcuch) | 46 | RMT | przez bufor 5 V; pull-down 10 kΩ, bo to pin strapping |
| Logi i wgrywanie | 43 / 44 | UART0 | podłączone do konwertera USB-UART na płytce |

**Nie używać:** GPIO 19/20 (USB), 35–37 (PSRAM octal w wersji N16R8), 0 (przycisk BOOT), 45 (strapping napięcia flash).

**Zmiany w V4 względem V3 (Nano ESP32)**

- **WS2812B: jeden łańcuch zamiast trzech kanałów.** Diody przód, tył i status to segmenty jednego łańcucha
  sterowane programowo. Zwalnia to dwa piny na enkodery.
- **MPU6050 bez linii INT.** Żyroskop odczytujemy cyklicznie po I²C (200 Hz przy 400 kHz to mały narzut).
- **Wolne wejścia i wyjścia przez MCP23017** (E6), np. stan wyłącznika awaryjnego i zderzaki. Bezpośrednich GPIO
  nie zostaje w zapasie, więc wszystko, co nie wymaga szybkiej reakcji, idzie na ekspander.
  Sam wyłącznik awaryjny odcina zasilanie silników sprzętowo, nie zależy od ESP32.

**Uwagi**

- **Dioda RGB na płytce:** DevKitC-1 v1.0 ma ją na GPIO48, v1.1 na GPIO38. Enkoder podłączyć do tego z dwóch pinów,
  na którym diody nie ma. Sprawdzić wersję płytki po zakupie.
- **Enkodery zasilać z 3,3 V**, wtedy ich wyjścia mają poziom bezpieczny dla ESP32. Jeśli płytka enkodera nie ma
  rezystorów podciągających, włączyć wewnętrzne pull-upy.
- Tabela jest propozycją. Po zbudowaniu P3 przenieść ją do [rozdz. 2](02_sprzet.md).

---

## 4. Szacunek kosztów

| Grupa | Szacunek |
|---|---|
| Napęd (N1–N4) | ok. 400–550 zł |
| Rama i mechanika (M1–M5) | ok. 50–100 zł (filament, śruby, tuleje) |
| Zasilanie i bezpieczeństwo (Z1–Z4) | ok. 60–90 zł |
| Elektronika dodatkowa (E0–E4) | ok. 80–140 zł |
| **Razem** | **ok. 600–900 zł** |
| Opcja: BNO085 (E5) | + 100–150 zł |
| Opcja: MCP23017 (E6) | + 10–20 zł |
| Opcja premium: silniki Pololu 37D z enkoderem 64 CPR zamiast JGB37‑520 | ok. 2–3 × drożej, lepsza jakość przekładni i enkodera |

---

## 5. Przed zakupem – lista kontrolna

- [ ] Potwierdzić przełożenie silników (wszystkie z jednej partii).
- [ ] Sprawdzić typ złącza enkodera i napięcie zasilania enkodera w wybranym silniku.
- [ ] Kupić ESP32-S3-DevKitC-1 w wersji **N16R8** i sprawdzić, na którym GPIO (38 czy 48) ma diodę RGB.
- [ ] Potwierdzić mapę pinów z [rozdziału 3](#3-połączenia-z-esp32-s3-devkitc-1-propozycja).
- [ ] Wybrać koła pasujące do wału 6 mm (łącznik w zestawie albo osobny adapter).
- [ ] Zaprojektować ramę z miejscem na LiDAR 2D (P4).

## 6. Źródła i dokumentacja części

- JGB37‑520 z enkoderem (parametry i tabela przełożeń): https://rcdrone.top/products/chihai-chr-gm37-520-abhl-11ppr-hall-encoder-dc-gear-motor
- ESP32-S3-DevKitC-1, dokumentacja płytki: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/
- Cytron MDD10A, instrukcja i biblioteka: https://github.com/CytronTechnologies/CytronMotorDriver
- Cytron MDD10A w Botland: https://botland.com.pl/en/drivers-dc-motors/15818-cytron-mdd10a-dual-channel-30v-10a-motor-controller.html
- Pololu 37D z enkoderem 64 CPR (opcja premium): https://www.pololu.com/product/4753
- Adafruit BNO085: https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/overview

## 7. Historia zmian

| Data | Zmiana |
|---|---|
| 2026-12-18 | Pierwsza wersja: 4WD (MDD10A) i 2WD, propozycja mapy pinów, szacunek kosztów |
| 2026-12-18 | Wybrano 4WD skid-steer (D10), usunięto wariant 2WD |
| 2026-12-18 | Oznaczenie wersji: P3 = V4 (D12) |
| 2026-12-18 | Sterownik ESP32-S3-DevKitC-1 (D11): nowa mapa pinów, 4 enkodery, UART2 na GPS, jeden łańcuch WS2812B |
