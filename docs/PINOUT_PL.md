# Opis pinów — G90 Web Head na CYD ESP32

Poniższy opis dotyczy płytki używanej w tym projekcie. Przed lutowaniem odłącz
zasilanie G90 i przewód USB CYD. Wszystkie masy logiki muszą być wspólne.

## CYD i wbudowane peryferia

| Element | Piny ESP32 | Uwagi |
|---|---|---|
| TFT ILI9342 | SCLK 14, MOSI 13, MISO 12, DC 2, CS 15 | zajęte przez ekran |
| Podświetlenie TFT | GPIO21 | zajęte |
| Dotyk XPT2046 | SCLK 25, MOSI 32, MISO 39, CS 33 | IRQ nie jest używane; dotyk jest odpytywany po SPI |
| microSD | piny fabryczne płytki | pozostają dostępne dla karty |
| Audio I2S | GPIO27/22/16 | pozostają zarezerwowane dla audio |

## Xiegu G90 BASE — złącze DE‑9

Widok na piny złącza na przedniej ściance jednostki BASE:

```text
  1  2  3  4  5
   6  7  8  9
```

| CYD | G90 DE‑9 | Funkcja |
|---:|---:|---|
| GPIO17 TX | pin 2 | dane HEAD → BASE, 3,3 V, 115200 8N1 |
| GPIO4 RX | pin 3 | dane BASE → HEAD, 3,3 V |
| GND | pin 5 | wspólna masa |

Nie podłączaj do ESP32 pinów 1 i 4. Pin 1 ma około +8 V, a pin 4 jest linią
`KEY_PWR`: około 3,3 V podczas pracy i napięcie zbliżone do zasilania radia w
standby. Piny 6–9 toru audio także pozostają niepodłączone w tej wersji projektu.

## Przycisk POWER G90

Schemat fabrycznego panelu G90 rev. 2.0.6 pokazuje zwykły przycisk chwilowy
S1 (NO), zwierający `KEY_PWR` do masy. Fizyczny przycisk można więc podłączyć
bezpośrednio pomiędzy DE-9 pin 4 i DE-9 pin 5:

```text
DE-9 pin 4 KEY_PWR ----[ chwilowy przycisk NO ]---- DE-9 pin 5 GND
```

Przytrzymanie przez około 2 sekundy odpowiada obsłudze przycisku w oryginalnym
panelu. Nie używaj przełącznika bistabilnego i nie pozostawiaj linii zwartej.

Do sterowania z ESP32 nie wolno używać bezpośredniego GPIO ani dzielnika
rezystorowego. Potrzebny jest klucz zwierający do masy (open-drain/open-collector)
o napięciu co najmniej 20 V albo optoizolator. Programowe wyłączenie powinno
dodatkowo korzystać z oryginalnego żądania shutdown w ramce HEAD; ta funkcja nie
jest jeszcze wystawiona jako przycisk w firmware.

GPIO4 i GPIO17 są dostępne na tej konkretnej płytce po fizycznym usunięciu
diody RGB. Domyślna konfiguracja UART to RX=4, TX=17; można ją później zmienić
z TFT lub panelu WWW tylko na piny obsługiwane przez firmware.

## Enkoder EC11E15204A3 bez przycisku

| Styk enkodera | CYD | Dodatkowy element |
|---|---:|---|
| COM | 3,3 V | bezpośrednio |
| A | GPIO36 / dawne TP_IRQ | rezystor 3,3 kΩ pomiędzy GPIO36 i GND |
| B | GPIO34 / pad po LDR | rezystor 3,3 kΩ pomiędzy GPIO34 i GND |

Rezystory są do masy, nie szeregowo. GPIO34 i GPIO36 nie mają wewnętrznych
rezystorów podciągających. Napis „5 V DC / 10 mA” na enkoderze określa
dopuszczalne obciążenie styków — enkodera w tym układzie nie zasilamy z 5 V.

## PTT oryginalnego mikrofonu G90

Linia PTT ma około 5 V w spoczynku i po wciśnięciu jest zwierana do GND.
GPIO35 wymaga dzielnika napięcia:

```text
RJ45 pin 4 PTT ---- 22 kΩ ----+---- GPIO35
                              |
                            33 kΩ
                              |
RJ45 pin 7 GND ---------------+---- GND CYD
```

Przy około 5 V na PTT węzeł GPIO35 powinien mieć około 3,0 V. Przed
podłączeniem do ESP32 zmierz go multimetrem; nie może przekraczać 3,3 V.
GPIO35 jest wejściem i nie ma wewnętrznego podciągania.

## Kolejność sprawdzenia

1. Przy odłączonym zasilaniu sprawdź omomierzem brak zwarć.
2. Potwierdź rezystory 3,3 kΩ enkodera do GND.
3. Potwierdź dzielnik PTT 22 kΩ / 33 kΩ i zmierz napięcie węzła GPIO35.
4. Podłącz wspólną masę DE‑9 pin 5 ↔ GND CYD.
5. Podłącz UART: GPIO17 ↔ DE‑9 pin 2 oraz GPIO4 ↔ DE‑9 pin 3.
6. Pierwsze uruchomienie wykonaj bez naciskania PTT i bez uruchamiania TUNE.
