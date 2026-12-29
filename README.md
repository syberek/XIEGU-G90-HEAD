# G90 Web Head — CYD ESP32

Dotykowy panel zastępczy do Xiegu G90 zbudowany na CYD ESP32-2432S028R.
Projekt obsługuje ekran TFT, dotyk, enkoder, PTT oryginalnego mikrofonu, panel
WWW oraz komunikację z radiem przez UART.

## Funkcje

- komunikacja HEAD ↔ BASE przez UART 115200 8N1;
- ekran transceivera z VFO, S-meterem, mocą, SWR, ALC, widmem i wodospadem;
- ręczna regulacja dołu i góry skali wodospadu z TFT i WWW;
- dotykowe ustawianie VFO, pasma, emisji, filtrów i kroku;
- sterowanie PTT, TUNE/ATU, PRE/ATT, AGC, NB, CMP, RF gain, RIT i głośnością;
- skaner SWR z regulacją szerokości badanego wycinka;
- CW DEC oraz ustawienia CW dostępne w WWW i menu TFT;
- ustawienia Wi-Fi, UART, radia i ekranu przechowywane w NVS;
- zasoby WWW osadzone w firmware — zewnętrzna karta danych nie jest potrzebna.

## Piny

Pełna tabela znajduje się w [`docs/PINOUT_PL.md`](docs/PINOUT_PL.md).

| Funkcja | CYD / ESP32 |
|---|---:|
| G90 RX | GPIO4 |
| G90 TX | GPIO17 |
| PTT mikrofonu | GPIO35 przez dzielnik |
| Enkoder A | GPIO36 |
| Enkoder B | GPIO34 |

GPIO ESP32 nie są odporne na 5 V. Nie podawaj 5 V bezpośrednio na pin.

## Pierwsze uruchomienie

1. Wykonaj połączenia według `docs/PINOUT_PL.md`.
2. Wgraj pełny obraz firmware na zwykłą płytkę ESP32/CYD pod adres `0x0`.
3. Otwórz `http://g90.local/` albo adres IP pokazany na TFT.
4. Ustaw własną sieć Wi-Fi i parametry radia w panelu WWW lub na TFT.

Wgrywanie pełnego obrazu zastępuje wcześniejsze oprogramowanie płytki. Przed
TX, TUNE i skanem SWR podłącz sprawdzoną antenę albo sztuczne obciążenie.

## Budowanie

```powershell
py tools\embed_web_assets.py
pio test -e native
pio run -e esp32dev
py tools\package_release.py
```

Skrypt tworzy `dist/G90-Web-Head-SP7THC-firmware-full.bin`, gotowy ZIP oraz
plik `SHA256SUMS.txt`.

## Wydania GitHub

GitHub Actions uruchamia testy native i kompilację po każdym pushu. Po
wypchnięciu taga `vMAJOR.MINOR.PATCH`, np. `v0.4.19`, automatycznie powstaje
Release z pełnym obrazem firmware, ZIP-em i sumą SHA-256.

```powershell
git add .
git commit -m "Release v0.4.19"
git push origin main
git tag -a v0.4.19 -m "G90 Web Head v0.4.19"
git push origin v0.4.19
```

Repozytorium nie zawiera prywatnych haseł Wi-Fi ani OTA. Ustawienia są
zapisywane lokalnie w NVS płytki.

## Dokumentacja

- [`docs/INSTRUKCJA_URUCHOMIENIA_PL.md`](docs/INSTRUKCJA_URUCHOMIENIA_PL.md)
- [`docs/PINOUT_PL.md`](docs/PINOUT_PL.md)
- [`docs/MICROPHONE_PTT.md`](docs/MICROPHONE_PTT.md)
- [`docs/ENCODER.md`](docs/ENCODER.md)
- [`docs/PROTOCOL.md`](docs/PROTOCOL.md)
- [`docs/SAFETY_TX.md`](docs/SAFETY_TX.md)

