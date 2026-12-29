# Gotowy opis posta na Facebooka

## Treść posta

**G90 Web Head na CYD ESP32 — kod i firmware do testów**

Udostępniam projekt zastępczego panelu do Xiegu G90 zbudowanego na tanim
ESP32-2432S028R (CYD). Panel komunikuje się bezpośrednio z jednostką BASE,
obsługuje ekran dotykowy, enkoder, PTT oryginalnego mikrofonu oraz panel WWW
na komputer i telefon.

Aktualna wersja ma m.in. duże VFO, S-meter, pomiar mocy/SWR/ALC, widmo i
wodospad z ręcznie ustawianym dołem i górą skali, sterowanie filtrami, mocą,
AGC/PRE/ATT/NB/CMP, TUNE/ATU oraz skaner SWR 5 W. Ustawienia są zapisywane w
NVS. Wodospad nie używa autoskalowania, więc słabe tło nie wygląda jak mocny
sygnał.

W repozytorium są:

- pełne źródła PlatformIO;
- gotowy pełny obraz firmware dla zwykłej płytki ESP32/CYD;
- opis pinów i połączeń;
- instrukcja budowania, wgrywania i pierwszego uruchomienia;
- informacje o bezpieczeństwie PTT/TUNE i skanera SWR.

To projekt społecznościowy i wersja rozwojowa — przed TX sprawdź połączenia,
użyj sztucznego obciążenia albo pewnej anteny.

## Jak opublikować

1. Do posta dodaj 2–4 wyraźne zdjęcia: ekran główny TFT, panel WWW,
   połączenia UART/enkodera i ewentualnie wykres SWR.
2. Wklej link do repozytorium GitHub i konkretnego Release.
3. Nie publikuj własnego hasła Wi-Fi, adresu publicznego ani dumpu NVS.
4. Dopisz model płytki CYD i wersję firmware BASE, na których wykonano test.
5. Przy kolejnych wersjach dodaj tag `vMAJOR.MINOR.PATCH` — GitHub Actions
   sam przygotuje pliki do pobrania.

