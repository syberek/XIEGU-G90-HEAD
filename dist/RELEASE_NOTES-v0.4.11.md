# G90 Web Head CYD — v0.4.11

## Zmiany

- całkowicie przebudowany, responsywny panel WWW w stylu panelu transceivera;
- kompaktowe VFO, status RX/TX, S‑meter, mierniki PO/SWR/ALC i stan toru ANT;
- nowy panadapter i wodospad z poprawnym przesuwaniem historii podczas
  strojenia;
- ręczna regulacja dolnego i górnego progu wodospadu z WWW i TFT;
- progi wodospadu są wspólne dla obu interfejsów i zapisywane w NVS;
- stała skala bez automatycznego wzmacniania cichego tła;
- pięć palet webowego wodospadu;
- pasmo 11 m w panelu WWW;
- odświeżony układ mobilny i ekran ustawień/diagnostyki;
- dane Wi‑Fi usunięte z publicznego źródła i binarnego firmware;
- zaktualizowana dokumentacja pinów i publikacji.

## Testy

- `pio test -e native`: 12/12 testów zaliczonych;
- `pio run -e esp32dev`: SUCCESS;
- użycie RAM: 73 484 B / 327 680 B (22,4%);
- rozmiar aplikacji: 1 086 480 B / 1 114 112 B;
- SHA‑256 aplikacji:
  `73164F8CB0544E3AFACB60A8A6DA5A2A5337E50FFCF6E7D219B9766368E9BA01`.

Nie wykonano automatycznego testu TX ani strojenia na żywym radiu. Takie testy
powinny być wykonane świadomie przez operatora po podłączeniu właściwego
obciążenia lub anteny.
