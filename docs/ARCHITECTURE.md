# Architecture

The frontend is Qt 5.6.3 QML/Sailfish Silica. `src/engine.cpp` exposes account, playback, library, queue and cache operations to QML. Native Go code builds from OpenDeezer v3.2.1 (`a32bef06b86b0eb7b62f69ca60b2574b3c402e73`) with pinned, checked local patches and `engine-extension/`. The C++ frontend links the engine statically; playback, MPRIS and relaunch use native code. No Android layer is required.

`qml/components/` contains shared presentation components, including the plain/ambience page surface, action rows, collection controls, artwork and mini-player. Settings uses a section-based navigation layer over the same underlying preferences. See [interface conventions](INTERFACE.md) for shared typography, spacing and shelf behaviour. `qml/pages/` contains task-specific pages.

The original Qt application and Sailjail storage identifiers are intentionally preserved. The root private directory is locked using `QLockFile`; primary data stays in its original location and linked profiles use account-specific subdirectories. Shared credentials are not duplicated. Profile switching tears down the engine and replaces its process before reopening the selected context. Account identity is verified before library access. Sign-out revokes offline authorisation and locks retained data. Appearance and language preferences are device-wide and change no access rules.

Offline audio remains service-encrypted. The build removes upstream decoded-file export APIs; sharing is link-only. Cast is a separate experimental online receiver path. See [Privacy](../PRIVACY.md) and [Security](../SECURITY.md).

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
