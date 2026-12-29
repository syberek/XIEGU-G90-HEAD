# G90 Web Head CYD — v0.4.13

## Nowy panel Web UI

- przebudowany ekran główny w formie front panelu transceivera,
- duży, dwukolorowy odczyt VFO i czytelny VFO standby,
- segmentowany S-meter oraz osobne wskaźniki POWER, SWR, ALC i toru antenowego,
- większy panadapter z podświetlanym filtrem, siatką i efektem szkła,
- płynniejszy wodospad z dwuwierszowym przewijaniem,
- osobny Control Deck dla emisji, pasma, RX, DSP, widma i TX/ATU,
- spójne stany aktywne, podświetlenia RX/TX i poprawiony układ mobilny,
- zachowane wszystkie dotychczasowe funkcje sterowania radiem.

## Bezpieczeństwo i zgodność

- PTT i TUNE pozostają zablokowane bez aktywnego połączenia z radiem,
- ustawienia nadal są przechowywane w NVS,
- nie jest wymagana zmiana tablicy partycji,
- firmware mieści się w istniejącym slocie `g90web` launchera.

## Weryfikacja

- testy protokołu: 12/12,
- test Web UI: desktop 1265 px i mobile 375 px,
- brak zduplikowanych identyfikatorów HTML,
- brak poziomego przepełnienia,
- firmware: 1 090 368 B,
- SHA-256: `7CF3343E50D1F258137C5FE3CC2E3F0CDE5E5F62E2A52F3FCF1C41236634AFAB`.
