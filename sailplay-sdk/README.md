# Sailplay application SDK (provider side)

These files let DeejayFish appear on a car screen driven by
[Sailplay](https://github.com/0312birdzhang/harbour-sailplay) (wireless
CarPlay / Android Auto for Sailfish OS). They are copied unchanged from
Sailplay 0.2.1-5:

| File | Origin in Sailplay |
| --- | --- |
| `sailplayprovider.h`, `sailplayprovider.cpp` | `sdk/qt/` |
| `sailplaycontent.h`, `sailplaycontent.cpp` | `sdk/qt/` |
| `interfaces/org.sailplay.*.xml` | `sailplay_sdk/interfaces/` |
| `LICENSE` | the SDK notice installed as `/usr/share/sailplay-sdk/LICENSE` |

`sailplay-sdk.pri` and `qmake_sailplay_contracts.qrc` are the only local
files: they build the provider and embed the four D-Bus contracts.

The SDK is licensed GPL-3.0-or-later (see `LICENSE`). DeejayFish uses it from
`src/sailplaybridge.cpp`; nothing here is modified, so an update is a plain
copy of the same files from a newer Sailplay. The contract itself is described
in Sailplay's `sdk/README.md`.
