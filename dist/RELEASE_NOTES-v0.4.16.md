# G90 Web Head CYD — v0.4.16

- bardziej kompaktowy układ Web UI z wysuwaną konsolą pełnego sterowania;
- RF gain 0–100%, RIT ±500 Hz oraz NB Level i NB Width 0–10;
- ustawienia CW: WPM, QSK, czas QSK, ratio, keyer MAN/AUTO-L/AUTO-R i iambic A/B;
- próg ochrony SWR, BEEP oraz poziomy LINE IN i LINE OUT;
- wszystkie nowe ustawienia dostępne również w przewijanym menu TFT i zapisane
  w NVS;
- rozszerzone testy bajtów ramki HEAD→BASE bez uruchamiania TX.

VOX nie jest włączony w tej wersji, ponieważ może samoczynnie załączyć TX i
wymaga osobnego właściciela PTT/watchdoga. Operacje pamięci kanałów nie są
przenoszone zwykłą ramką HEAD→BASE.
