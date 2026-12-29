# G90 Web Head CYD — v0.4.14

## Desktopowy panel transceivera

- pełnoszeroki układ wykorzystujący ekran komputera zamiast wąskiej kolumny,
- duże VFO, analogowy S-meter i szeroki panadapter z wodospadem,
- zwijany Control Deck — po ukryciu widmo przesuwa się bezpośrednio pod VFO,
- dwa interaktywne pokrętła AF GAIN i SQL z pozycją odpowiadającą nastawie,
- animowane, wysuwane moduły FILTER, WIDMO i TX/ATU,
- kompaktowe sterowanie emisją, pasmem, PRE/ATT, AGC, NB i CMP,
- dopracowany układ mobilny z tymi samymi funkcjami.

## Bezpieczeństwo i zgodność

- PTT i TUNE są zablokowane bez aktywnego połączenia z radiem,
- ustawienia oraz stan zwinięcia panelu są zapamiętywane,
- zasoby WWW są osadzone w firmware — karta SD nie jest wymagana,
- nie zmieniono tablicy partycji, Launchera, drugiej aplikacji, NVS ani SPIFFS,
- firmware nadal mieści się w istniejącym slocie `g90web`.

## Weryfikacja

- testy protokołu: 12/12,
- Web UI: 1920×1080, 1440×900 i 390×844,
- działanie zwijania panelu, modułów i pokręteł sprawdzone w przeglądarce,
- brak zduplikowanych identyfikatorów HTML i poziomego przepełnienia,
- firmware: 1 093 296 B (20 816 B zapasu w slocie),
- SHA-256: `33ACAD0A0ACECB9C183C890E25A9A1D6D3483DB92DF54F3ED00D3FB1C69D8A9A`.
