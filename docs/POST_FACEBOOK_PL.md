# Gotowy opis posta na Facebooka

## Treść posta

**G90 Web Head na CYD ESP32 — kod i firmware do testów**

Udostępniam projekt zastępczego panelu do Xiegu G90 zbudowanego na tanim
ESP32-2432S028R (CYD). Panel komunikuje się bezpośrednio z jednostką BASE,
obsługuje ekran dotykowy, enkoder, PTT oryginalnego mikrofonu oraz nowy panel
WWW na komputer i telefon.

Aktualna wersja ma m.in. duże VFO, S‑meter, pomiar mocy/SWR/ALC, widmo i
wodospad z ręcznie ustawianym dołem i górą skali, sterowanie filtrami, mocą,
AGC/PRE/ATT/NB/CMP, TUNE/ATU oraz skaner SWR 5 W. Ustawienia są zapisywane w
NVS. Wodospad nie używa autoskalowania, więc słabe tło nie wygląda jak mocny
sygnał.

W ZIP-ie są:

- pełne źródła PlatformIO;
- gotowy plik aplikacji dla opisanego układu CYD Launchera;
- dokładna tabela pinów i opis połączeń;
- instrukcja budowania, wgrywania i pierwszego uruchomienia;
- informacje o bezpieczeństwie PTT/TUNE i skanera SWR.

To projekt społecznościowy i wersja rozwojowa — przed TX sprawdź połączenia,
użyj sztucznego obciążenia albo pewnej anteny i zweryfikuj własny układ
partycji. Plik aplikacji nie zawiera bootloadera, NVS ani SPIFFS.

Chętnie przyjmę uwagi, filmy z działania na innych egzemplarzach G90 oraz
wyniki testów różnych wersji firmware BASE.

## Jak opublikować

1. Do posta dodaj 2–4 wyraźne zdjęcia: ekran główny TFT, nowy panel WWW,
   połączenia UART/enkodera i ewentualnie wykres SWR.
2. Załącz plik `G90-Web-Head-CYD-v0.4.17-PUBLIC.zip`. Jeżeli grupa nie pozwala
   dodawać ZIP-ów, umieść go w sekcji plików grupy lub na GitHubie/Drive i
   wklej link.
3. Nie publikuj własnego hasła Wi‑Fi, adresu publicznego ani dumpu NVS.
4. Dopisz model płytki CYD i wersję firmware BASE, na których wykonano test.
5. Przy kolejnych wersjach zmień numer ZIP-u i dodaj krótką listę zmian.
