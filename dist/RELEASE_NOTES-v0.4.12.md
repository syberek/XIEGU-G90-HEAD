# G90 Web Head CYD — v0.4.12

## Zmiany

- przebudowany, zwarty panel WWW wyglądający jak gotowa konsola radiowa;
- niższa belka systemowa, VFO i mierniki oraz lepsze wykorzystanie ekranu;
- prawa kolumna bez długiej listy kart: przełączane moduły FILTR, EKRAN i TX/ATU;
- ukrywanie nieaktualnego komunikatu o utracie BASE po odzyskaniu połączenia;
- uproszczone informacje panadaptera bez liczników diagnostycznych na głównym ekranie;
- poprawione menu mobilne i układ dla szerokości 390 px;
- diagnostyka pozostaje w osobnym widoku SERWIS;
- uzupełniony opis oryginalnego przycisku POWER G90 na podstawie schematu panelu;
- publiczne źródła nadal nie zawierają prywatnych danych Wi‑Fi.

## POWER G90

Oryginalny przycisk S1 jest chwilowym stykiem NO zwierającym `KEY_PWR` na
DE‑9 pin 4 do masy na pinie 5. Pinu 4 nie wolno podłączać bezpośrednio do GPIO;
sterowanie elektroniczne wymaga klucza open-drain/open-collector lub
optoizolatora.

## Testy

- składnia JavaScript: OK;
- podgląd desktop 1265 × 720: bez nakładania i poziomego przewijania;
- podgląd mobilny 390 × 844: bez nakładania i poziomego przewijania;
- PTT i TUNE w podglądzie: zablokowane;
- `pio test -e native`: 12/12 testów zaliczonych;
- `pio run -e esp32dev`: SUCCESS;
- użycie RAM: 73 484 B / 327 680 B (22,4%);
- rozmiar aplikacji: 1 087 120 B / 1 114 112 B;
- SHA‑256 aplikacji:
  `AC8796D8EEF5CE0303052349B3E865942110FE16C9481719EDE1172CCC03A992`.

Nie wykonano testów TX, TUNE ani ATU na żywym radiu.
