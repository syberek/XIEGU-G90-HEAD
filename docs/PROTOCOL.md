# Protokół G90 HEAD ↔ BASE

Dokument opisuje wyłącznie pola używane przez projekt. Nieznane bajty są
pozostawiane na wartościach zgodnych z wektorami referencyjnymi i nie są
przedstawiane jako rozszyfrowane.

## Transport

| Kierunek | Rozmiar | Synchronizacja | CRC |
|---|---:|---|---|
| HEAD → BASE | 96 B | `55 AA` w 0–1 | dane 0–91, CRC LE 92–95 |
| BASE → HEAD | 372 B | brak stałego preambuły | dane 0–367, CRC LE 368–371 |

UART: 115200, 8N1, logika 3,3 V. Nie ma pola długości ani escaping; odbiornik
BASE opiera się na stałej długości i CRC. Ponieważ odpowiedź BASE nie ma
preambuły, `BodyFrameSynchronizer` po błędzie usuwa po jednym bajcie i szuka
kolejnego 372-bajtowego okna z prawidłowym CRC.

## CRC STM32

- wielomian: `0x04C11DB7` (CRC-32/MPEG-2);
- wartość początkowa: `0xFFFFFFFF`;
- dane podawane jako 32-bitowe słowa little-endian;
- przetwarzanie bitów MSB-first;
- brak odbicia i brak końcowego XOR;
- rozmiar danych musi być wielokrotnością 4.

## Ramka HEAD 96 B

VFO A zaczyna się w bajcie 4, VFO B w bajcie 20. Każdy blok ma 16 B.

| Offset względem VFO | Pole |
|---:|---|
| 0–3 | częstotliwość Hz, `uint32 LE` |
| 4 | ATT/PRE: 0 normal, 1 PRE, 2 ATT |
| 5 | emisja zależna od profilu |
| 6 | AGC: 0 off, 1 slow, 2 fast, 3 auto |
| 8 | filtr górny, kod zależny od profilu |
| 9 | filtr dolny, kod zależny od profilu |
| 15, niski nibble | `fft_scale`; projekt wysyła 1/AUTO |

Istotne bajty sterujące:

| Bajt | Bit / wartość | Znaczenie | Status |
|---:|---:|---|---|
| 36 | `0x80` | PTT / transmit | zaimplementowane z interlockiem |
| 36 | `0x20` | tuner w torze (`tuner_en`) | zaimplementowane i zapisywane w NVS |
| 36 | `0x10` | noise blanker (`nb_en`) | zaimplementowane i zapisywane w NVS |
| 36 | `0x08` | kompresor mikrofonowy (`mic_compression`) | zaimplementowane i zapisywane w NVS |
| 36 | `0x02` | SPLIT | zaimplementowane i zapisywane w NVS |
| 36 | `0x01` | blokada panelu | zaimplementowane i zapisywane w NVS |
| 37 | `0x20` | ATU tuning | wyłącznie chwilowe żądanie przycisku TUNE |
| 37 | `0x80` | shutdown request | nieużywane |
| 38 | `0x02` | operate/active | zawsze 1 dla zdrowej sesji |
| 38 | `0x08` | VOX enable | zawsze 0, zablokowane |
| 44 | 1–20 | żądana moc RF | potwierdzone pole, wynik wymaga testu |
| 45 | 0–255 | squelch | obecnie 0 |
| 48 | 0–28 | volume | zaimplementowane |
| 49 | 0–20 | mic gain | zaimplementowane |
| 54 | `0x01` | aktywne VFO B | zaimplementowane i zapisywane w NVS |

Historyczna nazwa `tx_disable` dla bitu `0x02` w bajcie 38 jest myląca.
Aktualna analiza MainUnit wskazuje `operate/active`: jego wyzerowanie zeruje
maszynę stanów TX. Poprawne PTT ustawia równocześnie `36 & 0x80` oraz
`38 & 0x02`.

Stan `tuner_en` nie żąda TX i nie uruchamia strojenia. Skaner SWR zachowuje
ten stan, używa bitu PTT i nigdy nie ustawia `37 & 0x20`.

### Profile i emisje

| Wire | 1.78 | 1.79 / 1.81 |
|---:|---|---|
| 0 | LSB | LSB |
| 1 | USB | L-D |
| 2 | CW | USB |
| 3 | CWR | U-D |
| 4 | AM | CW |
| 5 | NFM | CWR |
| 6 | — | AM |
| 7 | — | NFM |

Profil 1.81 jest osobnym wyborem UI, lecz używa tej samej mapy drutu co 1.79.

### Filtry

- 1.78: `high_raw = (high_Hz - 125) / 25`,
  `low_raw = (low_Hz - 100) / 25`;
- 1.79/1.81: oba brzegi `(Hz - 50) / 50`, z ograniczeniem do 0–255.

## Ramka BASE 372 B

| Offset | Pole |
|---:|---|
| 0, `int8` | S-meter RAW |
| 1 | Po / moc w jednostkach 0,1 W (`W = RAW / 10`) |
| 2 | SWR w jednostkach 0,1 (`SWR = RAW / 10`) |
| 3 | napięcie ×0,1 V |
| 4, bity 0–1 | status ATU |
| 4, bit 2 | version ready |
| 4, bit 3 | ikona statusu |
| 4, bit 4 | band bypass |
| 4, bit 5 | CW flag |
| 5 | ALC RAW |
| 6 | minor firmware; przykład 1.81: `0x81` |
| 7 | major firmware; przykład 1.81: `0x01` |
| 8–11, bit 30 | link flag |
| 8–11, bit 31 | RX handshake |
| 12 | version/status byte |
| 13–47 | RAW; 20–47 może zawierać przesuwany C-string, semantyka otwarta |
| 48–367 | 160 × `uint16 LE` FFT |
| 368–371 | CRC `uint32 LE` |

FFT ma około 48 kHz szerokości. Pomiar referencyjny v1.81 dał medianę około
298 Hz/bin i środek VFO w pobliżu binu 80. Nie jest to kalibracja absolutnego
dBm.

## Binarna ramka WebSocket FFT

Endpoint `/ws`, pakiet 340 B:

| Offset | Pole |
|---:|---|
| 0–3 | ASCII `G90F` |
| 4 | wersja pakietu = 1 |
| 5 | flags; bit 0 = DEMO |
| 6–7 | liczba binów LE = 160 |
| 8–11 | numer sekwencyjny LE |
| 12–15 | `millis()` LE |
| 16–19 | częstotliwość środkowa Hz LE |
| 20–339 | 160 × `uint16 LE` |

Polecenia i telemetria sterująca są wysyłane jako małe obiekty JSON.
