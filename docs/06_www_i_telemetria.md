# 6. WWW i telemetria

## 1. Sieć Wi‑Fi (punkt dostępowy)

Płytka tworzy własną sieć Wi‑Fi. Ustawienia w [hw_config.h](../src/config/hw_config.h):

| Parametr | Wartość | Stała |
|---|---|---|
| SSID | `RC_ESP32_NANO_V3` | `kWifiApSsid` |
| Hasło | `rcnano2026` (WPA2-Personal) | `kWifiApPassword` |
| Kanał | 6 | `kWifiApChannel` |
| Ukryta sieć | nie | `kWifiApHidden` |
| Maks. klientów | 4 | `kWifiApMaxClients` |
| Adres płytki | `192.168.4.1` | domyślny dla trybu AP w ESP32 |
| Adresy klientów | `192.168.4.2` i dalej (DHCP) | domyślne |
| Włącznik | `kUseWifiAp = true` | |

> Hasło jest zapisane w repozytorium. Jeśli repo jest publiczne, każdy może je przeczytać.
> Dla pojazdu do zabawy zwykle to nie problem, ale warto o tym pamiętać.

Stan sprawdzony 2026-12-04: sieć widoczna z laptopa (WPA2, 802.11n) i z telefonu. Telefon połączył się bez problemu.

**Telefon a brak internetu:** sieć płytki nie daje dostępu do internetu, więc telefon może wysyłać zapytania
przez dane komórkowe. Na Androidzie wybierz „Pozostań połączony”, na iPhonie wyłącz na chwilę dane komórkowe.

## 2. Serwer HTTP

Biblioteka **ESPAsyncWebServer**, port **80**. Serwer działa we własnym zadaniu FreeRTOS, niezależnie od pętli sterowania.

| Adres | Metoda | Odpowiedź | Stan |
|---|---|---|---|
| `http://192.168.4.1/health` | GET | `200 text/plain` → `ok` | ✅ sprawdzone telefonem |
| `ws://192.168.4.1/ws` | WebSocket | strumień JSON z telemetrią | ⚠️ działa w kodzie, nie testowane z klientem |
| `http://192.168.4.1/` | GET | **404** | ❌ panel nie jest serwowany |

## 3. Telemetria WebSocket

### Kiedy i do kogo

- W **każdym obiegu pętli (50 razy na sekundę)** `WebSocketPublisher::publishTelemetry()` składa JSON
  z `VehicleState` i wysyła go **wszystkim** klientom (`textAll`).
- Wysyłanie jest asynchroniczne. Biblioteka kolejkuje wiadomość i nie blokuje pętli.
- Połączenie, rozłączenie i błąd klienta są logowane z tagiem `WEB`.

> 50 wiadomości na sekundę po ok. 350 B to ok. 17 KB/s na klienta. Dla panelu wystarczy 5–10 Hz.
> Pozycja w [11. Znane problemy](11_znane_problemy.md).

### Format JSON

Przykład (wartości z pracy bez czujników i bez radia):

```json
{
  "mode": 3,
  "failsafe": 0,
  "errorCode": 0,
  "logCount": 2,
  "lastLog": "mode=3 failsafe=0 err=0",
  "wifiApActive": 1,
  "wifiClients": 1,
  "batteryV": 0.00,
  "imuHeading": 0.00,
  "lidarCm": 0.00,
  "throttleCmd": 0,
  "steeringCmd": 0,
  "escThrottle": 0,
  "servoSteering": 0,
  "escArmed": 1,
  "escBrake": 0
}
```

W rzeczywistości JSON jest wysyłany w jednej linii, bez spacji.

| Pole | Typ | Źródło w `VehicleState` | Znaczenie |
|---|---|---|---|
| `mode` | int | `mode` | tryb pracy jako liczba (0 Boot … 7 SafeStop, tabela w [rozdz. 3](03_architektura_firmware.md#operatingmode)) |
| `failsafe` | 0/1 | `failsafeActive` | failsafe aktywny |
| `errorCode` | uint | `systemErrorCode` | kod błędu (0 = brak) |
| `logCount` | ulong | `logCount` | licznik zdarzeń diagnostycznych |
| `lastLog` | string | `lastLog` | ostatnie zdarzenie, np. `mode=3 failsafe=0 err=0` |
| `wifiApActive` | 0/1 | `wifiApActive` | sieć Wi‑Fi działa |
| `wifiClients` | int | `wifiStationCount` | liczba klientów Wi‑Fi |
| `batteryV` | float | `battery.voltage` | napięcie akumulatora (zawsze 0) |
| `imuHeading` | float | `imu.heading` | kurs z IMU (zawsze 0) |
| `lidarCm` | float | `lidar.distanceCm` | odległość z LiDAR (zawsze 0) |
| `throttleCmd` | int | `driveThrottleCommand` | polecenie gazu przed limitami |
| `steeringCmd` | int | `driveSteeringCommand` | polecenie skrętu przed limitami |
| `escThrottle` | int | `escAppliedThrottle` | gaz faktycznie podany na ESC |
| `servoSteering` | int | `servoAppliedSteering` | skręt faktycznie podany na serwo |
| `escArmed` | 0/1 | `escArmed` | ESC uzbrojony |
| `escBrake` | 0/1 | `escBrakeActive` | ESC hamuje |

Uwagi techniczne:

- JSON jest składany przez `snprintf` do bufora 512 B. Obecna długość to ok. 300–350 B.
- `lastLog` jest wstawiane bez escapowania znaków. Teraz to bezpieczne, bo treść tworzy firmware, ale
  cudzysłów w tym tekście zepsułby JSON.

## 4. Jak sprawdzić telemetrię bez panelu

Z laptopa połączonego z siecią `RC_ESP32_NANO_V3`:

1. Narzędzie `websocat`: `websocat ws://192.168.4.1/ws`
2. Albo konsola przeglądarki na dowolnej stronie `http://` (np. `http://192.168.4.1/health`):
   ```js
   const ws = new WebSocket("ws://192.168.4.1/ws");
   ws.onmessage = e => console.log(e.data);
   ```

W logach płytki pojawi się `WEB : websocket client #1 connected from 192.168.4.x`.

## 5. Panel WWW

Pliki panelu leżą w repozytorium:

- [src/web/html/index.html](../src/web/html/index.html): układ (kafelki: stan pojazdu, polecenia napędu, bezpieczeństwo, zdarzenia),
- [src/web/css/style.css](../src/web/css/style.css): wygląd,
- [src/web/js/app.js](../src/web/js/app.js): połączenie z `ws://<host>/ws`, automatyczne ponowne łączenie co 1,2 s,
  tłumaczenie liczbowego trybu na nazwę, aktualizacja pól.

**Panel nie działa na płytce, bo:**

1. Pliki nie są wgrywane na płytkę: nie ma systemu plików ani osadzenia w firmware.
2. Serwer nie ma obsługi adresu `/` ani plików statycznych.
3. `index.html` wskazuje na `../css/style.css` i `../js/app.js`. Te ścieżki trzeba dostosować do adresów, pod którymi
   serwer udostępni pliki.

Możliwe rozwiązania: osadzić pliki w firmware jako stałe tekstowe (np. przez skrypt PlatformIO generujący nagłówek)
albo wgrać je na partycję FAT (`ffat`, 9,4 MB, obecnie pusta). Pierwszy sposób jest prostszy, bo jedno wgranie
aktualizuje firmware i panel naraz.
