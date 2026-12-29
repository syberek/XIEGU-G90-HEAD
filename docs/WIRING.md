# Połączenia ESP32 ↔ Xiegu G90 BASE

## Widok złącza

Widok na piny złącza **DE-9 na przedniej ściance jednostki BASE**:

```text
  1  2  3  4  5
   6  7  8  9
```

## Zweryfikowany pinout

GPIO4 i GPIO17 są używane po fizycznym wylutowaniu diody RGB z docelowego CYD.

| Pin | Sygnał | Użycie w projekcie | Uwagi |
|---:|---|---|---|
| 1 | +8 V | niepodłączony | nie wolno zasilać z niego ESP32 ani łączyć z 3,3/5 V USB |
| 2 | HEAD → BASE UART | GPIO17 TX | 3,3 V, 115200 8N1, 96 B około co 29,5–30 ms |
| 3 | BASE → HEAD UART | GPIO4 RX | 3,3 V, odpowiedź 372 B; źródło podaje odstęp około 81,3 ms |
| 4 | KEY_PWR / POWER | przycisk chwilowy do pinu 5 | około 3,3 V w pracy i napięcie zbliżone do zasilania radia w standby; nigdy bezpośrednio do GPIO |
| 5 | GND | GND ESP32 | wspólna masa logiki |
| 6 | phones1 | niepodłączony | wyjście audio przełączane przekaźnikiem speaker/headphones |
| 7 | phones2 | niepodłączony | według źródła blisko 0 V |
| 8 | IN_R | niepodłączony | analogowe wejście audio, przyszły etap |
| 9 | IN_L | niepodłączony | analogowe wejście audio, przyszły etap |

Źródła są zgodne dla pinów 1, 2, 3 i 5. Szczegóły 4 oraz 6–9 pochodzą z
repozytorium społecznościowego i wymagają pomiaru na własnym radiu przed
zaprojektowaniem obwodu.

## Przycisk POWER

Na schemacie fabrycznego panelu rev. 2.0.6 przycisk S1 jest chwilowym stykiem NO
zwierającym sieć `KEY_PWR` do GND. Odpowiednik można wykonać bez GPIO:

```text
DE-9 pin 4 KEY_PWR ----[ chwilowy przycisk NO ]---- DE-9 pin 5 GND
```

Przycisk należy przytrzymać około 2 sekundy i puścić. Przełącznik bistabilny nie
nadaje się do tego zastosowania.

Jeżeli POWER ma być sterowany przez ESP32, pomiędzy GPIO i pin 4 musi znaleźć
się klucz open-drain/open-collector lub optoizolator o napięciu co najmniej
20 V. Dzielnik rezystorowy nie jest elementem wykonawczym i nie zastąpi takiego
klucza. Programowe wyłączenie należy zrealizować przez fabryczny bit shutdown
w ramce HEAD, a klucz sprzętowy wykorzystać przede wszystkim do załączenia
radia ze standby.

## Kolejność montażu

1. Odłącz zasilanie G90 i przewód USB ESP32.
2. Odłącz oryginalny panel HEAD od BASE.
3. Połącz GND ESP32 z pinem 5.
4. Połącz GPIO17 z pinem 2.
5. Połącz GPIO4 z pinem 3.
6. Sprawdź omomierzem brak zwarcia do pinów 1 i 4.
7. Zasil ESP32 wyłącznie z USB.
8. Pierwszy test uruchom w DEMO, następnie RX przy sztucznym obciążeniu.
