# Device acceptance — DeejayFish 1.1.23

Use the inspected ARM64 RPM. Close DeejayFish, do not sign out, and record the saved track counts before updating. After updating, the app should open with the same account. If not, stop without deleting files.

| Test | Expected outcome |
| --- | --- |
| Launcher and cover | Verify one app-grid icon labelled DeejayFish, the name in media controls and normal start. |
| Account and update | Same main account, saved count, settings and pending queue |
| Linked profiles | Switch automatically both ways; separate libraries remain intact |
| Music and album | Search keyboard stays open; album numbers, titles and durations fit; song and artist sizes match playlist, artist and Search rows; playback follows displayed order |
| Track transitions | Set look-ahead to the next song and listen through several natural transitions without seeking. Try all four combinations of Shuffle and Gapless, then repeat one and a shuffled repeat-all wrap. Check that the Play/Pause button stays on Pause while playback advances, that the new song matches the title and queue cursor, and that there is no tick or repeated audio just before the change. With repeat off, the last track should stop normally. |
| Shuffle and playlist search | Shuffle at least 1,000 favourites. While a song is playing, open a different playlist containing the same song and use Shuffle Play. Verify that only the second playlist is queued and Shuffle is highlighted. Toggle Shuffle on and off in the player and compare the queue and Next action. Search by song, artist or album and start a result with duplicate occurrences. Verify that the full playlist remains in the queue. |
| Queue edits near the end of a song | In both play orders, select Play next and Add to queue during the last three seconds. Add to queue should leave a prepared successor in place. If Play next has to wait for the handoff, check that it applies exactly once after the next song starts. Repeat at the last song of a queue. |
| Move to play next viewport | Scroll well down the queue. Move the first visible song to play next, then move two more from the same area. Check that the nearest song that stays in the queue remains at the same screen height. Try a duplicate song and repeat with Shuffle on. |
| Playback queue | With Shuffle on and off, drag a waiting song, move another to play next, and add a song from My Songs. Include a playlist with duplicate songs and repeat the edit on shuffled downloads. Confirm the current song keeps playing and the displayed next song matches the audio. |
| Downloads | Open at header without any visible repositioning; tabs and filter remain accessible; browse locally; queue additional tracks; skip failed tracks |
| Appearance | Light/dark ambience, Plain, small/large text, visibly distinct Compact/Balanced/Comfortable, icon size and preview |
| Home shelves | Swipe all three shelves horizontally; up to 12 unique items each, long names wrap, artist and menu actions work; five history rows |
| Library loading | Albums, Artists, Songs and Playlists do not flash sorting hints or empty states during the first request |
| Language | Change to Euskara, Portuguese, Catalan, German, Japanese, Chinese variants and Arabic; verify labels, glyph rendering and navigation, persist after restart; switch to English |
| Settings | Accounts and profiles, Experience, Services and privacy; About and tools, language and history controls reachable; safe confirmation actions |
| Native links | Install the RPM on a user who has Android Deezer and has never run the repair. Leave DeejayFish closed. From Sailfish Messages, tap direct song, album, artist and playlist links and a current `link.deezer.com/s/` share. Select the single **DeejayFish** entry. Check exact titles and IDs from a cold start and with the app running. Verify the song page and its Play action, the existing playback queue, sign-in continuation, failed short-link retry and the browser option. Test an ordinary site and a TubeFish link. |
| Privacy | Confirm native incognito icon in light/dark ambience; clear local history with confirmation; verify the current song is not immediately re-added, other profiles are unchanged and saved music remains available |
| System media | Cover and lock-screen controls, Bluetooth, seek and pause |
| Offline | Existing saved songs play under verified main profile; account rules unchanged |
| Sign-out | Only test with reliable reauthentication; retained data is locked, not erased |
| Security | Run the scoped audit with Cast off; document findings |
| Catalogue replacements | On the affected Deezer account, try the reported tracks online. Confirm playback uses an entitled replacement when Deezer supplies one. Put a confirmed unavailable track between two playable tracks and check playback resumes on the second. Repeat with an interrupted connection and verify the app stops instead of skipping. Check linked profiles still reject explicit or unverified replacements. |
| Offline replacements | Save a track for which Deezer supplies a playable replacement. Verify Downloads shows the original song. Turn off Wi-Fi and mobile data, relaunch, and play it alongside an older download, then remove the replacement and verify the other download still plays. |
| Distribution | Close DeejayFish and upgrade 1.1.22 to 1.1.23. Confirm the same account, settings and storage location. Turn networking off and play a track saved under 1.1.22. Verify Harpoon offers the new ARM64 RPM and shows **Unofficial Deezer client for Sailfish OS** in the release notes after publication. If a phone still has 1.1.11, check the direct Harpoon migration separately. Verify one app-grid icon after the next Sailfish login, then open a Deezer link. |
| microSD | Grant removable-media access. Open Manage storage with a large saved library. Choose an existing nested folder or create a new folder on the ext4 card. Cancel a move mid-copy and play the originals. Move again, check progress, then play the same tracks with networking off. Move between two folders on the same card. Remove the card and check that the app opens and retains the download list. Reinsert, reconnect, and move back to phone storage. Test an interrupted move and a separate Family profile. |
| Idle audio | Pause for eight seconds, then resume. Repeat after disconnecting or reconnecting a Bluetooth output while paused. Check that playback becomes audible when the output is available again. |
| Other players | Start an audiobook or music in another Sailfish application, then play a song here. Check that the other application pauses and that the song is audible at once. Start the other application again while a song plays here, or receive a call: check that this player pauses rather than running on in silence. Repeat while casting and with live radio, which must behave as before. |

Record PASS, FAIL or UNVERIFIED with observed RPM version. Do not treat source tests as phone results.
