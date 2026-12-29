# G90 Web Head — CYD ESP32

Zastępczy, dotykowy panel do Xiegu G90 zbudowany na płytce
ESP32-2432S028R (CYD). Projekt obsługuje ekran TFT, dotyk, enkoder, wejście PTT
oryginalnego mikrofonu, panel WWW przez WebSocket oraz instalację jako aplikacja
istniejącego CYD Launchera.

## Najważniejsze funkcje

- komunikacja HEAD ↔ BASE przez UART 115200 8N1 i oryginalne ramki 96/372 B;
- ekran główny z dużym VFO, klasycznym segmentowym S-metrem, miernikami TX,
  widmem i wodospadem;
- dotykowe bezpośrednie strojenie VFO z klawiaturą, szybkim wyborem pasma oraz
  zmianą o aktualny krok;
- wodospad bez autoskalowania, z ręcznym dołem i górą skali ustawianymi z TFT
  oraz WWW; wartości są zapisywane w NVS;
- pełny panel webowy działający na komputerze i telefonie: szeroki panadapter,
  fabryczny segmentowy S-meter, zwijany Control Deck, pokrętła AF/SQL,
  animowane moduły filtrów, widma i TX/ATU oraz wysuwana konsola wszystkich
  potwierdzonych parametrów radia;
- PTT z ekranu, WWW i oryginalnego mikrofonu oraz TUNE/ATU z automatycznym
  powrotem do RX;
- skaner SWR z mocą 5 W, wykresem, zmianą szerokości badanego wycinka oraz
  pomiarem przez ATU albo samej anteny — zgodnie z aktualnym stanem toru ATU;
- regulacja VFO A/B, emisji, filtrów, kroku, głośności, SQL, mocy, MIC gain,
  PRE/ATT, AGC, RF gain, RIT, NB on/level/width, CMP, SPL i blokady panelu;
- ustawienia CW (WPM, QSK, czas QSK, proporcja kropka/kreska, tryb klucza i
  iambic A/B), dekoder CW (CW DEC), próg ochrony SWR, BEEP oraz poziomy LINE IN/OUT — dostępne w
  WWW i przewijanym menu TFT;
- enkoder bez przycisku na GPIO36/34, bez zajmowania audio I2S i karty microSD;
- ustawienia radia, TFT, UART, Wi‑Fi i wodospadu przechowywane w NVS `g90cyd`;
- zasoby WWW osadzone w firmware — aplikacja nie używa wspólnego SPIFFS.

## Opis pinów

Pełna tabela wraz z opisem montażu znajduje się w
[`docs/PINOUT_PL.md`](docs/PINOUT_PL.md).

Najważniejsze połączenia:

| Funkcja | CYD / ESP32 | Druga strona |
|---|---:|---|
| G90 HEAD → BASE | GPIO17 TX | DE‑9 pin 2 |
| G90 BASE → HEAD | GPIO4 RX | DE‑9 pin 3 |
| Masa G90 | GND | DE‑9 pin 5 |
| POWER G90 | bez GPIO | chwilowy przycisk NO: DE‑9 pin 4 → pin 5 GND |
| PTT mikrofonu | GPIO35 | RJ45 pin 4 przez dzielnik 22 kΩ / 33 kΩ |
| Enkoder A | GPIO36 | A + 3,3 kΩ do GND |
| Enkoder B | GPIO34 | B + 3,3 kΩ do GND |
| Enkoder COM | 3,3 V | COM enkodera |

GPIO ESP32 nie są odporne na 5 V. Nie podawaj 5 V bezpośrednio na żaden pin.

## Pierwsze uruchomienie

1. Ustaw własne `kDefaultStaSsid` i `kDefaultStaPassword` w
   `include/AppConfig.h` przed pierwszym flashowaniem płytki z pustym NVS.
2. Sprawdź połączenia zgodnie z `docs/PINOUT_PL.md`.
3. Zbuduj projekt w PlatformIO.
4. Do Launchera wgraj wyłącznie plik aplikacji z katalogu `dist`.
5. Otwórz `http://g90.local/` albo adres IP pokazany na TFT.

Aktualizacja samej aplikacji nie kasuje NVS, więc zapisane Wi‑Fi i ustawienia
radia pozostają po wgraniu nowej wersji.

## Budowanie i testy

```powershell
py tools\embed_web_assets.py
pio test -e native
pio run -e esp32dev
py tools\package_launcher.py
```

Testy protokołu obejmują profile 1.78/1.79/1.81, CRC, PTT, TUNE, dekodowanie
BASE, sterowanie funkcjami i resynchronizację strumienia.

## Launcher i partycje tej płytki

| Partycja | Offset | Rozmiar | Znaczenie |
|---|---:|---:|---|
| `test` | `0x010000` | `0x150000` | rezydentny Launcher — nie nadpisywać |
| `cydda1` | `0x160000` | `0x160000` | druga aplikacja CYD — nie nadpisywać G90 |
| `spiffs` | `0x2C0000` | `0x020000` | wspólne dane — aplikacja ich nie dotyka |
| `g90web` | `0x2E0000` | `0x110000` | G90 Web Head na tej konkretnej płytce |

Do Launchera instaluj:

`dist/G90-Web-Head-SP7THC-CYD-LAUNCHER-app.bin`

To obraz samej aplikacji. Nie zawiera bootloadera, tablicy partycji, NVS ani
SPIFFS. Przed ręcznym flashowaniem innego CYD zawsze odczytaj jego tablicę
partycji — adres `0x2E0000` nie jest uniwersalny.

## Moduły projektu

| Moduł | Odpowiedzialność |
|---|---|
| `G90Protocol` | ramki, profile, CRC i dekodowanie |
| `G90Transport` | UART na core 0 i zmiana pinów w locie |
| `G90State` | wspólny stan, PTT/TUNE i watchdog RX |
| `G90Controller` | polecenia CYD/WWW i zapis ustawień |
| `CydDisplay` | ekran, dotyk, enkoder, FFT i skaner SWR |
| `WebServer` / `WebSocket` | panel WWW, telemetria i FFT |
| `Settings` | trwałe ustawienia NVS `g90cyd` |

Projekt nie zawiera firmware producenta ani dumpów pamięci G90.

## Wydania GitHub

Repozytorium jest przygotowane do publikowania kolejnych wersji przez tagi.
Workflow GitHub Actions uruchamia testy native, kompiluje ESP32, pakuje obraz
aplikacji dla Launchera i tworzy Release z plikiem `.bin` oraz sumą SHA-256.

Po pierwszym podłączeniu repozytorium do GitHuba kolejne wydanie publikujesz:

```powershell
git add .
git commit -m "Release v0.4.18"
git push origin master
git tag -a v0.4.18 -m "G90 Web Head v0.4.18"
git push origin v0.4.18
```

Tag musi mieć format `vMAJOR.MINOR.PATCH`, np. `v0.4.18`. Nie zapisujemy haseł
Wi-Fi ani OTA w repozytorium — konfiguracja pozostaje w NVS i jest ustawiana
z panelu WWW/TFT.
