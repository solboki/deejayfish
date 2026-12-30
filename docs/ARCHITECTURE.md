# Architecture

The frontend is Qt 5.6.3 QML/Sailfish Silica. `src/engine.cpp` exposes account, playback, library, queue and cache operations to QML. Native Go code builds from OpenDeezer v3.2.1 (`a32bef06b86b0eb7b62f69ca60b2574b3c402e73`) with pinned, checked local patches and `engine-extension/`. The C++ frontend links the engine statically; playback, MPRIS and relaunch use native code. No Android layer is required.

`qml/components/` contains shared presentation components, including the plain/ambience page surface, action rows, collection controls, artwork and mini-player. Settings uses a section-based navigation layer over the same underlying preferences. See [interface conventions](INTERFACE.md) for shared typography, spacing and shelf behaviour. `qml/pages/` contains task-specific pages.

The original Qt application and Sailjail storage identifiers are intentionally preserved. The root private directory is locked using `QLockFile`; primary data stays in its original location and linked profiles use account-specific subdirectories. Shared credentials are not duplicated. Profile switching tears down the engine and replaces its process before reopening the selected context. Account identity is verified before library access. Sign-out revokes offline authorisation and locks retained data. Appearance and language preferences are device-wide and change no access rules.

Offline audio remains service-encrypted. The build removes upstream decoded-file export APIs; sharing is link-only. Cast is a separate experimental online receiver path. See [Privacy](../PRIVACY.md) and [Security](../SECURITY.md).

## Car screen (Sailplay)

`src/sailplaybridge.cpp` is a second presentation of the same `Engine` for a car screen driven by [Sailplay](https://github.com/0312birdzhang/harbour-sailplay). Transport controls and metadata stay on MPRIS. The bridge exports Sailplay's application SDK objects (`sailplay-sdk/`, copied unchanged, GPL-3.0-or-later) at `/org/sailplay/v1/App` under the application's existing D-Bus name, which the desktop entry declares with `X-Sailplay-*` keys. It serves the browsing template (Flow, playlists, albums, favourite songs, downloads, saved radios, search) one page of at most 50 rows at a time, and the play queue. Lists come from the requests the phone pages use; playback starts through `playList`, `playOffline`, `playRadio` and `playIndex`, so account, premium, offline and cast rules are those of the phone. Folder identities received from the car are checked against fixed names and numeric Deezer identifiers before any request. While the saved account is still signing in after a start, online lists wait for it (twenty seconds at most) rather than answer with a sign-in message. The car waits five seconds for a page, so a list that takes longer is first answered as loading; the catalogue version changes when it is ready and the car asks again. A folder is kept briefly so that paging and choosing a row use the same list, and dropped when the library, the downloads or the account change. Session replies are D-Bus signals addressed to the car client; the Sailjail profile permits exactly those. While a car screen is attached, the bridge also asks for the lyrics of the playing song with the requests of the phone's lyrics page and hands them to the MPRIS adaptor, which publishes them as `xesam:asText` (timed lines as LRC, otherwise plain text) for that song's `mpris:trackid` only; Sailplay's lyrics view reads them there. Without Sailplay nothing calls the bridge.

## Link dispatch and visibility

`src/linkrouting.h` classifies canonical and short Deezer URLs using a host and path allowlist. The main desktop entry declares Deezer's host associations and uses Sailjail's session-bus activation. A Sailfish user-session service registers the same desktop entry in the user MIME cache when the RPM is installed and at login. At session stop it removes the user associations added for DeejayFish. `LinkBridge` accepts both the Sailfish URL handler and the standard D-Bus application methods. The UI waits for navigation and sign-in before opening the pending destination. The resolver accepts a canonical media URL in the `dest` parameter of Deezer's short-share landing redirect without loading the landing page. Redirect requests use an isolated network manager, a timeout and no account cookies.

Clear local history acts on the active profile only, without touching saved collections, account credentials or other profiles. The ordinary app cover and MPRIS presentation are unchanged from 1.1.3.

## Audio focus

Sailfish OS lets one media player be heard at a time. It decides through the
resource policy, not through the audio streams: an application asks for the
media playback resource, the previous holder loses it and pauses, and the
stream of an application that never asked is muted for as long as another
player holds the resource. `src/audiofocus.cpp` asks for the resource with
libresource (in the mode that reports a later loss) while the built-in player is playing or buffering, keeps it
across the short stop of a track change, and gives it back two seconds after
playback pauses or stops. When the resource is taken away after having been
granted (a call, another player), playback pauses. Casting produces no sound
on the phone and live radio uses Qt Multimedia, which takes the resource by
itself, so neither goes through this class.
