# PTT, TUNE i skaner SWR

PTT i TUNE działają bez żadnego uzbrajania. Naciśnięcie na CYD, w panelu WWW
albo na oryginalnej gruszce od razu ustawia właściwy bit ramki HEAD, a
puszczenie od razu wraca do RX.

## Zachowanie techniczne

- PTT i TUNE są wzajemnie wykluczające się;
- sterowanie nadawaniem jest przydzielane jednemu panelowi naraz;
- sprzętowy PTT gruszki jest podłączony do GPIO35 przez układ ochronny opisany
  w `docs/MICROPHONE_PTT.md`;
- panel wysyła podtrzymanie co 200 ms;
- brak podtrzymania przez 650 ms lub utrata ramek BASE na 750 ms przełącza RX;
- wyjściowa ramka jest sprawdzana przed wysłaniem: CRC, bit PTT/TUNE i wyłączony VOX;
- w trybie DEMO oraz bez aktywnego połączenia BASE PTT/TUNE nie są wysyłane.

Nie jest to procedura „uzbrajania”, tylko obsługa puszczenia przycisku i zerwanego
połączenia, żeby radio nie zostało z aktywną nośną po utracie Wi-Fi lub dotyku.

## Skaner SWR

Skaner na ekranie CYD działa jak analizator w G90:

- wybór szerokości 50/300/450/600/700 kHz;
- krok odpowiednio 1/2/3/4/5 kHz;
- opcjonalny `SWR KF HAM`: po 16 punktów w dziewięciu polskich pasmach KF
  wymienionych przez UKE dla pozwolenia kategorii 3; bez nadawania w przerwach;
- FAST/SLOW, START/STOP i wskazanie minimum;
- nośna pomiarowa AM 5 W jest uruchamiana zwykłym TX/PTT; skaner nigdy nie
  ustawia bitu `ATU tuning`;
- skan zachowuje stan toru antenowego: `TUNER OFF` mierzy samą antenę,
  `TUNER ON` mierzy przez aktualne ustawienie ATU bez ponownego strojenia;
- po STOP lub wyjściu przywracane są wcześniejsza częstotliwość, emisja, moc
  oraz stan tunera;
- `SPLIT` jest wyłączany tylko na czas pomiaru, aby BASE nie nadawał z drugiego
  VFO, po czym wraca do poprzedniego stanu;
- punkt jest zapisywany dopiero po odebraniu nowej ramki BASE z wykrytą mocą;
  surowe `SWR=0` oznacza brak pomiaru i nigdy nie jest zamieniane na `1.0`;
- brak jakiejkolwiek mocy RF (`Po=0`) przez 1,2 s przerywa skan i powoduje
  powrót do RX; foldback G90 przy wysokim SWR (np. 0,4 W) pozostaje poprawnym
  pomiarem i nie zatrzymuje skanera.

Do pomiaru musi być podłączona antena albo obciążenie przewidziane dla nadawania.

## Połączenie G90

- TX GPIO17 → DB9 pin 2;
- RX GPIO4 ← DB9 pin 3;
- GND → DB9 pin 5;
- DB9 pinów 1 i 4 nie podłączaj.

Piny UART można zmienić na CYD albo przez WWW; wartości są zapisywane w NVS.
