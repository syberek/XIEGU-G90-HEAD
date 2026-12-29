# G90 Web Head

Dotykowy panel sterujący do Xiegu G90, zbudowany na ESP32 CYD. Projekt łączy
ekran TFT, dotyk, enkoder, PTT mikrofonu oraz panel WWW z jednostką BASE radia.

[![Najnowsze wydanie](https://img.shields.io/github/v/release/syberek/XIEGU-G90-HEAD?display_name=tag&sort=semver)](https://github.com/syberek/XIEGU-G90-HEAD/releases/latest)
[![CI](https://github.com/syberek/XIEGU-G90-HEAD/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/syberek/XIEGU-G90-HEAD/actions/workflows/ci.yml)
[![Licencja](https://img.shields.io/badge/license-Unlicense-blue.svg)](LICENSE)

## Najnowsze wydanie

Gotowe pliki do pobrania są dostępne na stronie [Releases](https://github.com/syberek/XIEGU-G90-HEAD/releases/latest):

- `G90-Web-Head-SP7THC-firmware-full.bin` — pełny obraz do wgrania od adresu `0x0`;
- `G90-Web-Head-SP7THC-firmware.zip` — obraz, instrukcja i suma kontrolna;
- `SHA256SUMS.txt` — weryfikacja pobranego pliku.

Firmware jest przygotowany dla standardowej płytki ESP32/CYD. Po wgraniu
konfiguracja Wi-Fi, UART i radia jest zapisywana lokalnie w NVS.

## Funkcje

- interfejs transceivera na TFT 320×240 z płynnym odświeżaniem;
- VFO, pasma, emisje, filtry, krok i sterowanie mocą;
- S-meter, moc, SWR, ALC, widmo i wodospad z ręcznym zakresem poziomów;
- PTT, TUNE/ATU, PRE/ATT, AGC, NB, CMP, RF Gain, RIT i głośność;
- skaner SWR z wyborem szerokości badanego wycinka;
- CW decoder dostępny z TFT i panelu WWW;
- panel WWW dopasowany do komputera i telefonu;
- ustawienia przechowywane w NVS, więc nie trzeba konfigurować urządzenia po każdym restarcie;
- zasoby WWW osadzone w firmware.

## Szybki start

1. Wykonaj połączenia zgodnie z [opisem pinów](docs/PINOUT_PL.md).
2. Pobierz najnowszy plik `G90-Web-Head-SP7THC-firmware-full.bin` z Releases.
3. Wgraj go na ESP32/CYD pod adres `0x0`.
4. Uruchom płytkę i ustaw Wi-Fi oraz parametry radia na TFT lub pod adresem `http://g90.local/`.

Do pierwszych testów TX, TUNE i skanera SWR użyj sprawdzonej anteny albo
sztucznego obciążenia.

## Pinout

| Funkcja | GPIO |
|---|---:|
| G90 RX | 4 |
| G90 TX | 17 |
| PTT mikrofonu | 35 przez dzielnik napięcia |
| Enkoder A | 36 |
| Enkoder B | 34 |

ESP32 nie jest odporny na 5 V. Sygnały z radia i mikrofonu muszą mieć poziom
bezpieczny dla wejść 3,3 V.

## Budowanie ze źródeł

Wymagane: PlatformIO Core oraz Python 3.11–3.13.

```powershell
py tools\embed_web_assets.py
pio test -e native
pio run -e esp32dev
py tools\package_release.py
```

Pakowanie tworzy pełny obraz, archiwum ZIP i plik `SHA256SUMS.txt` w katalogu
`dist/`.

## Dokumentacja

- [Instrukcja uruchomienia](docs/INSTRUKCJA_URUCHOMIENIA_PL.md)
- [Opis pinów](docs/PINOUT_PL.md)
- [PTT mikrofonu](docs/MICROPHONE_PTT.md)
- [Enkoder](docs/ENCODER.md)
- [Protokół komunikacji](docs/PROTOCOL.md)
- [Bezpieczeństwo TX](docs/SAFETY_TX.md)

## Dla autorów kolejnych wydań

Każde wydanie ma tag w formacie `vMAJOR.MINOR.PATCH`. Po wypchnięciu taga
GitHub Actions uruchamia testy, kompiluje firmware i publikuje pliki na stronie
Releases.

## Licencja

Projekt jest udostępniony na warunkach [Unlicense](LICENSE).
