# Test plan: minimum do pierwszego testu na Nano ESP32

> Etapy planu: **etap 1** (poniżej) to minimum na samej płytce Nano ESP32.
> **Etap 2** to [PCB V3 rev A z podwoziem P2](#etap-2-pcb-v3-rev-a--podwozie-p2) (decyzja D12 w `docs/10_dziennik_decyzji.md`).

## Cel

Zweryfikować, że firmware jest gotowy do podstawowego testu na docelowym module Arduino Nano ESP32, bez pełnej integracji wszystkich sensorów i funkcji V3.

## Zakres minimalny

### 1. Konfiguracja builda
- [x] dodać poprawny projekt PlatformIO dla Nano ESP32
- [x] ustawić `board = arduino_nano_esp32`
- [x] ustawić `framework = arduino`
- [x] dodać zależności:
  - `RF24`
  - `ESPAsyncWebServer`
- [x] sprawdzić, że build przechodzi bez błędów środowiskowych

### 2. Weryfikacja kompilacji
- [x] uruchomić kompilację lokalnie
- [x] poprawić ewentualne błędy include / API / typów
- [x] potwierdzić, że firmware bootuje na ESP32 (AP `RC_ESP32_NANO_V3` widoczny po starcie)

### 3. Prawidłowa konfiguracja pinów
- [x] zweryfikować mapę pinów dla:
  - ESC
  - serwo
  - nRF24
  - Wi‑Fi / debug serial
- [x] sprawdzić, czy nie ma konfliktów GPIO
- [x] potwierdzić kompatybilność z Arduino Nano ESP32 (numeracja Dx dzięki `BOARD_HAS_PIN_REMAP`)

### 4. Podstawowa inicjalizacja systemu
- [x] uruchomić `SystemManager`
- [x] sprawdzić przejście przez `Init -> Ready -> Manual`
- [ ] sprawdzić działanie `failsafe`
- [x] zweryfikować logi systemowe (serial 115200, raport `STAT` co 5 s)

### 5. Radio nRF24
- [ ] podłączyć moduł nRF24L01 do docelowego ESP32
- [ ] sprawdzić odbiór pakietów
- [ ] sprawdzić poprawność `HEARTBEAT`
- [ ] zbadać timeout i `SAFE_STOP`
- [ ] zweryfikować brak zawieszania po utracie sygnału

### 6. Sterowanie napędem
- [ ] podłączyć ESC i serwo na stanowisku testowym
- [ ] sprawdzić neutral / brake / reverse
- [ ] sprawdzić limitowanie sterowania według trybu
- [ ] potwierdzić brak przypadkowych skoków PWM

### 7. Wi‑Fi i diagnostyka
- [x] uruchomić AP Wi‑Fi
- [ ] sprawdzić dostęp do panelu WWW
- [ ] sprawdzić WebSocket telemetry
- [ ] potwierdzić, że stan pojazdu jest widoczny w czasie rzeczywistym

### 8. Testy bezpieczeństwa
- [ ] test braku sygnału radio
- [ ] test `SAFE_STOP`
- [ ] test resetu systemu
- [ ] sprawdzić, czy ESC wyłącza się w bezpieczny sposób

### 9. Testy na stole / laboratorium
- [ ] uruchomienie bez pełnego pojazdu
- [ ] testy z zewnętrznym obciążeniem i bez obciążenia
- [ ] obserwacja temperatur / odczytów / logów

### 10. Wykluczenie z pierwszego etapu
- [ ] TF-Luna
- [ ] MPU6050
- [ ] SSD1306
- [ ] WS2812B
- [ ] pomiar baterii
- [ ] testy EMC
- [ ] testy terenowe pojazdu

## Kryterium wejścia do testu

Pierwszy test na ESP32 powinien przejść dopiero wtedy, gdy:
- build jest poprawny,
- system startuje bez resetów,
- radio działa,
- failsafe działa,
- ESC / servo są kontrolowane,
- telemetry jest widoczna.

## Uwaga

To jest minimalny test MVP dla docelowego hardware, a nie pełne testy V3. Wszelkie czujniki zewnętrzne i integracje dodatkowe powinny zostać dodane dopiero po potwierdzeniu stabilności podstawowego sterowania.

---

# Etap 2: PCB V3 rev A + podwozie P2

## Cel

Sprawdzić nową płytkę V3 (rev A) z Nano ESP32 i firmware V3 na podwoziu P2: najpierw elektrykę płytki,
potem sterowanie ESC i serwem na stanowisku, na końcu jazdę. Wyniki wpisujemy do `docs/08_testy.md` (tabela „Przeprowadzone testy”).

**Zasada:** każdy krok dopiero po zaliczeniu poprzedniego. Napęd testujemy **z kołami w powietrzu**,
dopóki nie zadziała failsafe na prawdziwym radiu.

## E2.1 Płytka bez Nano ESP32 i bez modułów
- [ ] oględziny: zwarcia, odwrotnie wlutowane elementy, polaryzacja kondensatorów i diod
- [ ] pomiar rezystancji między szynami zasilania a GND (brak zwarć)
- [ ] zasilanie z zasilacza laboratoryjnego z ograniczeniem prądu (ok. 11 V, limit 200–300 mA)
- [ ] pobór prądu bez obciążenia w oczekiwanym zakresie
- [ ] napięcia: Buck LOGIC 6 V, Buck AUX 5 V, LDO 3,3 V dla nRF24
- [ ] zachowanie przy 9,0 V i 12,6 V (pełny zakres 3S)
- [ ] dzielnik akumulatora: napięcie na A0 ≈ V_bat / 4,3

## E2.2 Płytka z Nano ESP32 (bez ESC, serwa i czujników)
- [ ] start firmware V3, logi na USB, sieć Wi-Fi widoczna
- [ ] wgrywanie przez `pio run -t upload`, gdy płytka jest zasilana z akumulatora i z USB jednocześnie
- [ ] brak restartów przy zasilaniu tylko z płytki (bez USB)
- [ ] PWM na złączach ESC i serwa **za buforem SN74LVC2G17 i rezystorem 47 Ω**: 50 Hz, 1500 µs, poziom 3,3 V
- [ ] brak impulsów na wyjściach PWM w trakcie resetu i wgrywania
- [ ] dioda LED na D13 nie przeszkadza (miga przy SPI)
- [ ] WS2812B: poziom 5 V za buforem SN74AHCT1G125 (gdy będzie obsługa w firmware)

## E2.3 nRF24L01 na płytce
- [ ] LDO 3,3 V pod obciążeniem modułu: tętnienia przy nadawaniu (oscyloskop)
- [ ] komunikacja SPI z modułem (wymaga prawdziwego sterownika zamiast atrapy, sekcja 5 etapu 1)
- [ ] odbiór CONTROL i HEARTBEAT od nadajnika
- [ ] failsafe po wyłączeniu nadajnika (procedura w `docs/08_testy.md`)

## E2.4 P2 na stanowisku (koła w powietrzu)
- [ ] uzbrajanie ESC: 1500 µs przez 1,5 s, ESC potwierdza sygnałem
- [ ] neutral, gaz w obie strony, hamowanie (1350 µs) – zanotować, czy ESC hamuje, czy jedzie do tyłu
- [ ] limity gazu i skrętu zależne od trybu
- [ ] serwo: zakres ±100 bez dociskania do mechanicznych ograniczników (w razie potrzeby zawęzić w `calibration.h`)
- [ ] **zakłócenia od silnika BLDC:** przy pełnym gazie brak restartów, brak błędów radia i Wi-Fi, stabilne `STAT`
- [ ] spadek napięcia przy szarpnięciu gazem: Buck LOGIC trzyma napięcie, ESP32 się nie resetuje
- [ ] failsafe przy kręcących się kołach: utrata radia → `SafeStop`, hamowanie w ≤ 500 ms + 1 obieg
- [ ] reset ESP32 przy kręcących się kołach: ESC zatrzymuje silnik

## E2.5 Jazda P2 (po zaliczeniu E2.4)
- [ ] jazda z ograniczonym gazem (tryb z najniższym limitem)
- [ ] failsafe w ruchu (wyłączenie nadajnika)
- [ ] telemetria WebSocket podczas jazdy
- [ ] temperatury po 10 min jazdy: Buck'i, LDO, ESP32, ESC
- [ ] zasięg radia: odległość, przy której pojawiają się zgubione pakiety

## Kryterium zakończenia etapu 2

- płytka zasila wszystkie moduły w pełnym zakresie napięcia 3S bez restartów,
- PWM ESC i serwa jest czyste, także podczas resetu i wgrywania,
- failsafe działa na prawdziwym radiu, także przy pracującym silniku,
- P2 jeździ z telemetrią bez restartów przez co najmniej 10 minut.

Błędy płytki zapisujemy jako uwagi do **PCB V3 rev B**.
