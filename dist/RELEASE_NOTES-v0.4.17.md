# G90 Web Head SP7THC — v0.4.17

- Dodano dekoder CW (CW DEC) sterowany z WWW i przewijanego menu TFT.
- Tekst dekodera jest pokazywany w panelu WWW oraz na ekranie głównym TFT.
- Regulacja `WATERFALL LOW/HIGH` wpływa teraz liniowo na wysokość prążków i
  poziom trace; paleta kolorów nie zmienia skali sygnału.
- Ustawienie CW DEC jest zapisywane w NVS razem z pozostałymi ustawieniami radia.
- Zweryfikowano: 13/13 testów protokołu native oraz kompilację ESP32.

Obraz aplikacji dla Launchera nie zawiera bootloadera, tablicy partycji, NVS ani
SPIFFS. Dla opisanej płytki slot aplikacji zaczyna się pod `0x2E0000`.
