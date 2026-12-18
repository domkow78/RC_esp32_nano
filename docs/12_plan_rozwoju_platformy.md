# 12. Plan rozwoju platformy jezdnej

Dokument rozwojowy na kolejne lata. Opisuje, **dokąd zmierza projekt**: od domowej platformy
z napędem różnicowym do autonomicznego łazika patrolującego podwórko.

> To dokument **planu**, a nie opisu stanu kodu. Stan faktyczny opisują rozdziały 1–11.
> Wracamy tu przy każdej większej decyzji sprzętowej i aktualizujemy [historię zmian](#10-historia-zmian-dokumentu).

**Utworzono:** 2026-12-18 · **Etap bieżący:** [P3 – platforma domowa](#41-p3--platforma-domowa-z-napędem-różnicowym-etap-bieżący)

---

## 1. Wizja

Docelowo: **łazik, który sam patroluje podwórko.** Jeździ po zadanej trasie albo w obrębie wyznaczonego obszaru,
omija przeszkody, wraca do bazy, a do tego przesyła obraz i telemetrię. Można nim też sterować ręcznie.

Dochodzimy do tego **stopniowo**. Każdy etap ma być w pełni działającym pojazdem, a nie półproduktem.
Kod i decyzje z jednego etapu mają przechodzić do następnego bez przepisywania.

## 2. Historia podwozi

Żeby nie mylić podwozi z wersjami firmware (V1–V3), podwozia oznaczamy **P1, P2, P3…**

| Podwozie | Opis | Napęd i skręt | Wnioski |
|---|---|---|---|
| **P1** | 4 silniki DC z przekładnią (era V1) | skid-steer, komendy dyskretne `F/B/L/R/S` | prosty, ale bez płynnej regulacji i bez pomiaru ruchu |
| **P2** | podwozie wyścigowe z silnikiem BLDC (V2, obecny firmware V3) | ESC + serwo (Ackermann) | **za szybkie** do precyzyjnej jazdy, ale dało dużo informacji o sterowaniu, failsafe i zakłóceniach |
| **P3** | platforma domowa, wolna i precyzyjna | **napęd różnicowy**, motoreduktory z enkoderami, PID | etap bieżący, patrz [4.1](#41-p3--platforma-domowa-z-napędem-różnicowym-etap-bieżący) |
| P4 | platforma przejściowa, dom i utwardzony teren | napęd różnicowy, mocniejsze silniki | plan |
| P5 | łazik podwórkowy | silniki piastowe BLDC z Hallami (hoverboard) | plan |

## 3. Zasady stałe dla wszystkich etapów

Te decyzje podejmujemy raz. Każdy kolejny etap ma je spełniać.

### Z1. Dwa piętra sterowania

```mermaid
flowchart TB
    subgraph HL["Piętro wysokie (od P4): RPi 5 / Jetson, ROS 2"]
        NAV["Lokalizacja, mapa, planowanie trasy"]
        CAM["Kamera, nagrywanie, wykrywanie"]
    end
    subgraph LL["Piętro niskie (zawsze): Nano ESP32"]
        DRV["Napęd: PID kół, enkodery, odometria"]
        SAFE["Bezpieczeństwo: failsafe, e-stop, limity, akumulator"]
        RF["Radio nRF24 (sterowanie ręczne, kill)"]
    end
    HL -- "UART: polecenie (v, ω)" --> LL
    LL -- "UART: odometria, IMU, stan" --> HL
```

- **ESP32 zawsze odpowiada za bezpieczeństwo i silniki.** Komputer wysokiego poziomu tylko *prosi* o ruch.
  Kiedy przestaje odpowiadać, ESP32 zatrzymuje pojazd. To ten sam mechanizm co failsafe radia.
- W P3 piętra wysokiego jeszcze nie ma. Proste tryby półautonomiczne liczy ESP32.

### Z2. Napęd sterowany w jednostkach fizycznych

Polecenie ruchu to zawsze **v [m/s]** (prędkość liniowa) i **ω [rad/s]** (prędkość obrotowa), a nie PWM.
Napęd zwraca **odometrię** (x, y, θ, v, ω). Parametry fizyczne (średnica kół, rozstaw, impulsy na obrót, limity)
są w konfiguracji platformy. Zmiana podwozia oznacza nowy sterownik i nowe parametry, a nie zmiany w logice.
To też format zgodny z ROS 2 (`geometry_msgs/Twist`, `nav_msgs/Odometry`). Szczegóły w [rozdziale 5](#5-interfejs-napędu-drivetrain).

### Z3. Napęd różnicowy (skid-steer)

Od P3 skręcamy różnicą prędkości kół lewej i prawej strony. Brak serwa i luzów układu kierowniczego, możliwy obrót w miejscu.
Na zewnątrz (P5) koła ślizgają się przy skręcie, więc **odometrię kół zawsze korygujemy żyroskopem** (IMU).

### Z4. Bezpieczeństwo warstwowe

Im cięższy pojazd, tym więcej niezależnych warstw. Szczegóły w [rozdziale 6](#6-bezpieczeństwo-na-kolejnych-etapach).
Żadna warstwa programowa nie zastępuje sprzętowego wyłącznika awaryjnego od P4 wzwyż.

### Z5. Jeden protokół, wiele podwozi

VCP przenosi polecenie (v, ω) i tryb pracy, a nie surowe kanały. Ten sam nadajnik i ten sam panel WWW
obsługują każde podwozie. Podwozie przedstawia się w telemetrii (identyfikator platformy, wersja firmware).

---

## 4. Etapy

### 4.1 P3 – platforma domowa z napędem różnicowym (etap bieżący)

**Cel.** Wolny, precyzyjny pojazd do jazdy po domu. Ma być poligonem dla regulacji prędkości, odometrii,
fuzji z IMU i pierwszych trybów półautonomicznych z TF-Luna.

**Podwozie i napęd (propozycja do zatwierdzenia)**

| Element | Propozycja | Uwagi |
|---|---|---|
| Silniki | 4 × JGB37‑520 12 V z enkoderem Halla | przełożenie dobrać pod ok. 150–200 obr./min na wale |
| Konfiguracja | 4WD skid-steer, silniki jednej strony sterowane razem | albo 2WD + kółko podporowe; w domu oba działają |
| Sterownik silników | 2 × DRV8874 (wejścia PH/EN) albo podwójny mostek | jeden kanał na stronę, z pomiarem prądu |
| Koła | 85–100 mm | |
| Rama | płyta aluminiowa albo druk 3D (PETG) | miejsce na elektronikę V3 i późniejszy LiDAR 2D |
| Zasilanie | LiPo 3S jak teraz | bez zmian w torze zasilania V3 |

Przykładowe wartości: silnik ok. 185 obr./min przy 11,1 V i koło 85 mm (obwód 0,267 m) dają maks. ok. **0,8 m/s**.
To w zupełności wystarcza w domu. Enkoder 11 impulsów/obr. silnika × 4 (zbocza A/B) × przełożenie ok. 1:56
daje ok. 2400 impulsów na obrót koła, czyli **ok. 0,1 mm drogi na impuls**.

**Czujniki.** Enkodery (2 albo 4), MPU6050 (żyroskop do korekty kursu), TF-Luna (przeszkoda z przodu), pomiar akumulatora.

**Oprogramowanie (zmiany w firmware V3)**

1. Interfejs `DriveTrain` (v, ω + odometria). Obecny napęd ESC + serwo staje się jedną z implementacji
   (`EscServoDrive`, zgodność z P2).
2. Implementacja `DiffDriveDc`: PWM na mostki, enkodery przez sprzętowy licznik **PCNT** ESP32-S3,
   PID prędkości każdej strony w osobnym, szybszym takcie (100–200 Hz). Pętla główna 20 ms zostaje.
3. Odometria z kół + korekta kursu z żyroskopu MPU6050.
4. VCP: polecenie (v, ω) zamiast throttle/steering. Telemetria: odometria, prędkości kół, prądy.
5. Panel WWW: prędkości zadane i zmierzone, ślad przejechanej drogi.
6. Tryby półautonomiczne: jazda prosto na zadany dystans, obrót o zadany kąt, zatrzymanie przed przeszkodą (TF-Luna).

**Budżet pinów (do weryfikacji).** P3 potrzebuje ok. 8 linii: 2 × (PH + EN) dla mostków i 2 × (A + B) dla enkoderów.
Wolne są D0, D1 (UART0 nieużywany, logi idą przez USB), D4, A6, A7. D5 i D6 zwalniają się po ESC i serwie.
Brakującą linię można wziąć z jednego kanału WS2812B. Uwaga: **sterownik PCNT z ESP-IDF przyjmuje numery GPIO, a nie Dx**,
patrz pułapki w [rozdz. 2](02_sprzet.md#pułapki).

**Kryteria ukończenia P3**

- [ ] Prędkość kół trzyma wartość zadaną (±5%) od 0,05 m/s do maks., niezależnie od napięcia akumulatora.
- [ ] Przejazd 5 m prosto: zbaczanie < 5 cm, błąd dystansu < 2%.
- [ ] Obrót 360° w miejscu: błąd kąta < 3° (z korektą żyroskopu).
- [ ] Zatrzymanie przed przeszkodą w trybie półautonomicznym.
- [ ] Failsafe zatrzymuje pojazd przy utracie radia i przy przeciążeniu silnika.
- [ ] Odometria i prędkości widoczne w panelu WWW.

### 4.2 P4 – platforma przejściowa (komputer pokładowy i mapa)

**Cel.** Dodać piętro wysokie i pierwszą prawdziwą nawigację: mapa pomieszczenia, jazda do punktu, omijanie przeszkód.

- **Podwozie:** większe i cięższe, mocniejsze motoreduktory z enkoderami, zawieszenie albo większe koła na nierówności.
- **Obliczenia:** Raspberry Pi 5 z ROS 2. ESP32 połączony po UART (VCP albo micro-ROS, decyzja przy starcie P4).
- **Czujniki:** LiDAR 2D (np. LD19 / RPLIDAR) do mapowania (SLAM), zderzaki krańcowe, kamera.
- **Oprogramowanie:** SLAM, Nav2 (planowanie trasy), ESP32 jako sterownik bazy.
- **Bezpieczeństwo:** sprzętowy e-stop odcinający zasilanie silników, watchdog łącza RPi ↔ ESP32.

**Kryterium ukończenia:** pojazd sam buduje mapę mieszkania albo garażu i dojeżdża do wskazanego punktu, omijając przeszkody.

### 4.3 P5 – łazik podwórkowy (patrol)

**Cel.** Autonomiczny patrol podwórka po trawie, kostce i żwirze.

- **Napęd:** 2–4 silniki piastowe BLDC z hoverboardu (czujniki Halla, kilkaset W), sterownik z otwartym firmware FOC
  sterowany po UART. Dla firmware to kolejna implementacja `DriveTrain` (`HoverboardUartDrive`).
- **Zasilanie:** akumulator 36 V Li-ion albo LiFePO4, osobny tor dla elektroniki, bezpieczniki, wyłącznik główny.
- **Lokalizacja:** GPS RTK (np. u-blox ZED-F9P) z bazą albo korekcjami NTRIP, fuzja z odometrią i IMU (EKF).
- **Czujniki:** LiDAR 2D/3D, kamera (dzień i noc), ewentualnie czujnik deszczu.
- **Funkcje:** trasy patrolowe z punktami kontrolnymi, geofence, harmonogram, powrót do bazy przy niskim akumulatorze,
  powiadomienia, podgląd obrazu na żywo.
- **Obudowa:** odporność na pył i wodę (cel IP54 lub wyżej), wentylacja elektroniki.
- **Rozszerzenie (opcjonalnie):** stacja dokująca z automatycznym ładowaniem.

**Kryterium ukończenia:** łazik przejeżdża zaplanowaną trasę patrolu po podwórku bez ingerencji człowieka
i wraca do bazy, a utrata dowolnego łącza kończy się bezpiecznym zatrzymaniem.

---

## 5. Interfejs napędu (`DriveTrain`)

Szkic, do dopracowania przy implementacji w P3.

```cpp
struct TwistCommand {
    float linearMps;      // v, forward positive
    float angularRadps;   // omega, counter-clockwise positive
};

struct Odometry {
    float xM, yM, headingRad;   // pose in start frame
    float linearMps, angularRadps;
};

class DriveTrain {
public:
    virtual ~DriveTrain() = default;
    virtual bool begin() = 0;
    virtual void setCommand(const TwistCommand& cmd) = 0;  // clamped to platform limits
    virtual void stop(bool brake) = 0;                     // safe stop, always allowed
    virtual void update(uint32_t nowUs) = 0;               // PID / ramp tick
    virtual Odometry odometry() const = 0;
    virtual bool faulted() const = 0;                      // overcurrent, stall, driver fault
};
```

**Kinematyka napędu różnicowego.** Rozstaw kół `b`, promień koła `r`:

- prędkości stron: `v_L = v − ω·b/2`, `v_R = v + ω·b/2`
- odometria: `v = (v_L + v_R)/2`, `ω = (v_R − v_L)/b`, kurs `θ` z enkoderów korygowany żyroskopem

**Planowane implementacje**

| Klasa | Platforma | Wyjście |
|---|---|---|
| `EscServoDrive` | P2 | PWM ESC + serwo (zamiana v, ω na gaz i skręt, bez odometrii) |
| `DiffDriveDc` | P3, P4 | mostki H + enkodery PCNT + PID |
| `HoverboardUartDrive` | P5 | polecenia prędkości po UART, odczyt prędkości z Hallów |

Parametry platformy (rozstaw, średnica, impulsy na obrót, limity v i ω, przyspieszenia) trafiają do `config/`,
z wyborem platformy w czasie kompilacji (`-DPLATFORM_P3`).

## 6. Bezpieczeństwo na kolejnych etapach

| Mechanizm | P3 | P4 | P5 |
|---|---|---|---|
| Failsafe radia (`SAFE_STOP`) | ✅ | ✅ | ✅ |
| Limity v, ω i przyspieszeń zależne od trybu | ✅ | ✅ | ✅ |
| Wykrywanie przeciążenia i zablokowania koła | ✅ | ✅ | ✅ |
| Zatrzymanie przed przeszkodą | TF-Luna | LiDAR 2D + zderzaki | LiDAR + zderzaki + kamera |
| Watchdog łącza z komputerem pokładowym | — | ✅ | ✅ |
| Sprzętowy e-stop (przycisk, odcięcie zasilania silników) | zalecany | ✅ wymagany | ✅ wymagany |
| Niezależny radiowy kill switch | — | zalecany | ✅ wymagany |
| Geofence | — | — | ✅ |
| Ograniczenie prędkości w trybie Auto | ✅ | ✅ | ✅ (np. ≤ 1 m/s) |

## 7. Ryzyka i otwarte pytania

| # | Temat | Kiedy rozstrzygnąć |
|---|---|---|
| R1 | 4WD skid-steer czy 2WD + kółko podporowe w P3 | przed zakupem części P3 |
| R2 | Budżet pinów Nano ESP32 w P3 (czy wystarczy bez ekspandera) | przed projektem połączeń P3 |
| R3 | PID w osobnym zadaniu FreeRTOS czy w przerwaniu timera (por. decyzja D4) | przy implementacji `DiffDriveDc` |
| R4 | VCP czy micro-ROS między ESP32 a RPi | start P4 |
| R5 | Czy Nano ESP32 wystarczy w P5, czy potrzebny mocniejszy sterownik bazy | start P5 |
| R6 | Źródło korekcji RTK (własna baza czy NTRIP) | start P5 |
| R7 | Kwestie prawne i prywatności kamery patrolującej (zasięg nagrywania poza posesję) | start P5 |

## 8. Powiązane dokumenty

- [1. Przegląd projektu](01_przeglad.md): wersje firmware V1–V3 i stan funkcji
- [2. Sprzęt](02_sprzet.md): obecna elektronika, mapa pinów, pułapki
- [10. Dziennik decyzji](10_dziennik_decyzji.md): decyzja D9 o napędzie różnicowym
- [TODO.md](../TODO.md): bieżące zadania

## 9. Jak korzystać z tego dokumentu

- Przy starcie nowego etapu: przenieść jego założenia do TODO, a rozstrzygnięte ryzyka do dziennika decyzji.
- Po ukończeniu etapu: odhaczyć kryteria, dopisać wnioski w tabeli [historii podwozi](#2-historia-podwozi).
- Zmiana kierunku (np. inny napęd w P5) trafia tutaj **i** do dziennika decyzji.

## 10. Historia zmian dokumentu

| Data | Zmiana |
|---|---|
| 2026-12-18 | Pierwsza wersja: wizja, zasady Z1–Z5, etapy P3–P5, szkic `DriveTrain`, bezpieczeństwo, ryzyka |
