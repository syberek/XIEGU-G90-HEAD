# Enkoder Alps Alpine EC11E15204A3

## Parametry

- 30 pozycji zapadkowych na obrót;
- 15 impulsów elektrycznych na obrót;
- wyjścia inkrementalne A/B;
- bez przycisku;
- dekoder firmware: 2 poprawne przejścia Gray code na jeden klik.

Oznaczenie `10 mA 5 V DC` jest dopuszczalnym obciążeniem styków, a nie
napięciem zasilania enkodera. GPIO ESP32 pracują z 3,3 V i nie wolno podawać
na nie 5 V.

## Połączenia

```text
COM enkodera ─────────────────────────── 3,3 V

A enkodera ───────────── GPIO36 / TP_IRQ
                              │
                            3,3 kΩ
                              │
                             GND

B enkodera ───────────── GPIO34 / pad LDR
                              │
                            3,3 kΩ
                              │
                             GND
```

Rezystory są podłączone między każdą linię sygnałową a GND — nie szeregowo.
GPIO36 i GPIO34 są wejściami bez wewnętrznych rezystorów podciągających.
Wartość 3,3 kΩ zapewnia około 1 mA prądu zamkniętego styku przy 3,3 V, zgodnie
z minimalnym prądem roboczym podanym dla tego modelu. Zamontowany wcześniej
rezystor 10 kΩ w miejscu LDR należy zastąpić 3,3 kΩ.

## Współdzielenie zasobów CYD

GPIO36 był linią przerwania `TP_IRQ` kontrolera XPT2046. Firmware ustawia
`pin_int = -1`, a dotyk nadal działa przez odpytywanie kontrolera po SPI.
Kanał B używa GPIO34 zwolnionego po usunięciu LDR. Audio I2S, karta microSD,
UART radia, wejście PTT oraz sterowanie podświetleniem pozostają bez zmian.

GPIO0 nie jest używany przez enkoder. Pin reaguje na przycisk BOOT, ale na tej
płytce pozostaje podciągnięty do HIGH; aktywne LOW mogłoby natomiast losowo
wymuszać bootloader zależnie od położenia enkodera podczas resetu.

## Obsługa

- ekran radia: obrót stroi aktywne VFO o krok zapisany w NVS;
- menu: obrót wybiera pozycję;
- analizator SWR: obrót zmienia zakres skanowania.

Diagnostyka jest dostępna pod `http://g90.local/api/encoder` oraz pod aktualnym
adresem IP urządzenia. Liczniki `aEdges`, `bEdges`, `valid`, `invalid` i
`detents` pozwalają sprawdzić oba kanały bez zgadywania.
