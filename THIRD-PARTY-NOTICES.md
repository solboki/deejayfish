# Third-party notices

DeejayFish incorporates and extends [OpenDeezer](https://github.com/Cycl0o0/OpenDeezer), upstream v3.2.1, commit `a32bef06b86b0eb7b62f69ca60b2574b3c402e73`, under AGPL-3.0. The upstream project and contributors retain their copyright. The build copies the upstream licence into the RPM alongside this project's AGPL licence and MIT bootstrap licence. The source tree includes native frontend, extensions and build patches; the pinned upstream source is retrieved at build time. Preserve attribution and applicable notices.

Go and its standard library, Go modules, miniaudio/malgo, Qt, Sailfish Silica, Gecko/WebView, ALSA, PulseAudio and GStreamer/native multimedia have their own licences and copyright holders. See [dependencies](docs/DEPENDENCIES.md). The exact resolved Go graph, module checksums and SDK package inventory are recorded during the build. This is not yet a complete collected set of third-party licence texts; retain the corresponding module source/licence notices and verify the native dependencies before distributing binaries.

The car-screen integration embeds the provider side of the [Sailplay](https://github.com/0312birdzhang/harbour-sailplay) application SDK, copied unchanged into `sailplay-sdk/` under GPL-3.0-or-later (© sailplay contributors). Its notice is installed with the RPM licences. See `sailplay-sdk/README.md` for the origin of each file.

This project is not affiliated with Deezer, Jolla, the OpenDeezer maintainers or the Sailplay maintainers. DeejayFish is unofficial branding; no trademark clearance is implied. Deezer's marks, catalogue artwork and third-party content remain the property of their owners. No claim of licence to redistribute music, artwork or cached audio is made. This release is intended for private use.

If distributing binaries, review the applicable AGPL corresponding-source and notice requirements and all other relevant licences. A public GitHub repository is not itself required; retain the complete corresponding source and make it available as required. Obtain appropriate advice for distribution or trademark questions.

The Family preview uses protocol field and endpoint references from [music-assistant/deezer-python-gql](https://github.com/music-assistant/deezer-python-gql) (Apache-2.0); its Python library is not bundled or used as a runtime dependency. The Go implementation is local.

The source build patches `internal/deezer/client.go`, `internal/deezer/models.go` and `internal/bridge/dto.go` in the pinned OpenDeezer source to preserve album IDs across the bridge. The modifications are recorded in `tools/album-identity.patch`; the original upstream licence and copyright remain applicable.

The source build also modifies the pinned OpenDeezer `corelib/deezercore.go` to remove unused decoded-file download and destination APIs; see `tools/no-file-export.patch` and its verified post-profile-patch preimage. The upstream licence and copyright remain applicable.


DeejayFish uses account-bound private storage, service-encrypted saved audio and build-time export restrictions. These controls are subject to ongoing build and device verification.
