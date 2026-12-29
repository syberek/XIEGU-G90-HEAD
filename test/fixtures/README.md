# Wektory testowe

Test `test_protocol/test_main.cpp` zawiera kopie wektorów wygenerowanych przez
`cjlawson02/xiegu-g90-research` (commit
`1df30480720446c3eae4e0d9cba0332bcf12a834`) i rzeczywistą ramkę BASE
`body_181_live_head_20260727.hex` z tego samego repozytorium.

Wektory RX, PTT i TUNE są weryfikowane przez bieżącą implementację C++:

```cpp
buildHeadFrame(head, FirmwareProfile::V179, TxRequest::Receive, frame);
buildHeadFrame(head, FirmwareProfile::V179, TxRequest::Ptt, frame);
buildHeadFrame(head, FirmwareProfile::V179, TxRequest::Tune, frame);
```

Licencja źródła: MIT, Copyright (c) 2026 Chris Lawson. Pełna informacja znajduje
się w `THIRD_PARTY_NOTICES.md`.
