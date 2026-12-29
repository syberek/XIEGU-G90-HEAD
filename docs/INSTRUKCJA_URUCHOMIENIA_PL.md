# Instrukcja uruchomienia i wgrywania

## Wymagania

- CYD ESP32-2432S028R zgodny z konfiguracją projektu;
- PlatformIO Core;
- Xiegu G90 z odłączonym oryginalnym panelem HEAD;
- połączenia wykonane według `PINOUT_PL.md`;
- istniejący Launcher z partycją aplikacji `g90web` albo własny, zweryfikowany
  układ partycji.

## Konfiguracja Wi‑Fi przed pierwszym uruchomieniem

W pliku `include/AppConfig.h` ustaw:

```cpp
constexpr char kDefaultStaSsid[] = "TWOJA_SIEC";
constexpr char kDefaultStaPassword[] = "TWOJE_HASLO";
```

Wartości są potrzebne tylko przy pustym NVS. Późniejsze zmiany wykonane z
panelu WWW są zapisywane w NVS i pozostają po aktualizacji aplikacji.

## Budowanie

W katalogu projektu uruchom:

```powershell
py tools\embed_web_assets.py
pio test -e native
pio run -e esp32dev
py tools\package_launcher.py
```

Wszystkie testy muszą zakończyć się wynikiem `PASSED`, a kompilacja wynikiem
`SUCCESS`.

## Wgrywanie przez Launcher

Wybierz plik:

`dist/G90-Web-Head-SP7THC-CYD-LAUNCHER-app.bin`

Jest to obraz samej aplikacji. Aktualizacja nie kasuje NVS ani wspólnego
SPIFFS. Nie wgrywaj go pod offset drugiej aplikacji `0x160000`.

Na płytce autora partycja `g90web` zaczyna się od `0x2E0000` i ma rozmiar
`0x110000`, ale przed ręcznym flashowaniem innej płytki trzeba odczytać jej
rzeczywistą tablicę partycji.

## Po uruchomieniu

1. Na TFT powinien pojawić się ekran radia, nie menu.
2. Po połączeniu z G90 ikona łącza zmieni stan na aktywny.
3. Otwórz `http://g90.local/` albo adres IP pokazany na TFT.
4. Sprawdź RX, częstotliwość, tryb, S‑meter i wodospad.
5. Ustaw dół i górę wodospadu z sekcji `WODOSPAD`; te same wartości są
   dostępne w przewijanym menu TFT jako `WATERFALL LOW/HIGH`.
6. Włącz `CW DEC`, gdy radio pracuje w CW; tekst dekodera pojawi się w panelu
   WWW i na ekranie TFT. Wyłączenie funkcji nie uruchamia nadawania.
7. Testy PTT, TUNE i skanera SWR wykonuj dopiero po podłączeniu sztucznego
   obciążenia albo sprawdzonej anteny.

## Bezpieczeństwo TX

- PTT w WWW działa tylko podczas przytrzymania i ma keepalive;
- utrata klienta, ramek BASE albo keepalive wymusza RX;
- TUNE automatycznie zwalnia klawisz po około 1,15 s;
- skaner SWR używa 5 W i przywraca wcześniejsze VFO, tryb, filtr i moc;
- stan PTT/TUNE nie jest zapisywany w NVS — urządzenie zawsze startuje w RX.
