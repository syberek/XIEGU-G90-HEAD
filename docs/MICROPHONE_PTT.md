# Oryginalny mikrofon Xiegu G90 — etap 1: PTT

Na tym etapie podłączony jest wyłącznie przycisk PTT. Tor audio `MIC`,
detekcja `M8VSW` i klawiatura `MDATA` pozostają niepodłączone.

## Połączenie przez dzielnik

Linia PTT oryginalnego mikrofonu ma około 5 V w spoczynku i jest zwierana do
masy po naciśnięciu. GPIO ESP32 nie jest odporne na 5 V, dlatego używany jest
zwykły dzielnik rezystorowy:

```text
MIC RJ45 pin 4 PTT ---- 22 kΩ ----+---- GPIO35 (CYD P3)
                                  |
                                33 kΩ
                                  |
MIC RJ45 pin 7 GND ---------------+---- CYD GND
```

- przy 5 V na PTT wejście GPIO35 dostaje około 3,0 V;
- po naciśnięciu PTT wejście dostaje 0 V;
- GPIO35 jest wejściem bez wewnętrznego podciągania;
- masy mikrofonu i CYD muszą być połączone;
- nie należy równocześnie montować poprzedniego układu z podciąganiem 3,3 V
  i diodą BAT54.

Przed podłączeniem GPIO należy zmierzyć napięcie na węźle dzielnika. W stanie
spoczynku powinno wynosić około 3,0 V i nigdy nie przekraczać 3,3 V.

## Zachowanie firmware

- wejście jest filtrowane przez 20 ms;
- po starcie firmware czeka 500 ms i uzbraja PTT dopiero po stabilnym stanie
  puszczonym przez co najmniej 100 ms;
- naciśnięcie przed pierwszą poprawną ramką BASE jest ponawiane co 100 ms,
  zamiast zostać utracone do następnego puszczenia;
- podtrzymanie działającego PTT pozostaje odnawiane co 200 ms;
- utrata ramek BASE lub kontroli PTT natychmiast kończy TX i wymaga puszczenia
  przycisku;
- zwarcie PTT podczas startu nie może automatycznie uruchomić nadawania;
- log `LIVE` pokazuje `MIC`, surowy stan `RAW` i gotowość `ARM`.
