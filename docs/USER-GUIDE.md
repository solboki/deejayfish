# DeejayFish user guide

DeejayFish is an unofficial native Deezer client for Sailfish OS. Sign in with a valid paid Deezer subscription to listen. Songs saved for offline playback remain in the encrypted app cache and cannot be exported.

[Installation](INSTALLATION.md) · [Screenshot gallery](SCREENSHOTS.md)

## Sign in and switch profiles

1. Open **Settings → Accounts and profiles** and choose **Sign in**.
2. Complete the Deezer sign-in in the private browser. Tap **Finish sign-in** to return to DeejayFish.
3. To use an authorised linked Family profile, choose **Switch profile** from Home or Settings. The app restarts with that profile’s library and downloads.

Linked profiles require an online check at startup. They block tracks marked explicit or with unknown ratings and have limited podcast and radio access. Signing out removes the session and locks retained offline music. Sign in online with the same account to regain access.

## Find and play music

Use **Search music** on Home to find songs, albums, artists and playlists. In a playlist, **Search in playlist** matches song titles, artists and albums. Tap a result to start at that song with the full playlist queued. The **Songs**, **Albums**, **Artists** and **Playlists** shortcuts open your saved library. The shelves below them offer quick access to your collections.

Try **Flow** for a continuous mix. **Discover** contains mood mixes, genres, recommendations and editorial collections. Open **Podcasts** or **Radio** from Home when those services are available to your profile.

Tap a song to start playback in the displayed order. Tap the mini-player for **Now playing**, where you can seek, shuffle, repeat, open the queue or view available lyrics. Album tracks follow the original sequence where available. **Shuffle Play** starts with the collection you selected. The queue shows the order songs will play. Turning Shuffle off restores the collection order and keeps the current song playing.

## Build a queue or organise a collection

From a song’s three-dot menu, select **Play next**, **Add to queue**, or **Add to playlist**. In the queue, drag the handle on a waiting song or use **Move to play next**. Long-press a queue row for more actions. Moving tracks works with Shuffle on or off and keeps the current song playing.

Sort saved collections by date or name. In **Albums**, use the list and grid buttons to change the layout. Pull down to refresh when you want the latest library from Deezer. Playlist reordering requires a complete, current list.

## Listen offline

Choose **Download for offline listening** from a song, album or playlist’s action menu. In **Downloads**, you can browse saved songs, albums, artists and playlists. Use **Download queue** to pause, resume, reorder, cancel or retry transfers.

The main profile can use previously saved music offline for up to 30 days after successful verification of the paid account. **Share Deezer link** shares the URL for the item. Playback of downloaded music takes place inside DeejayFish.

With playback stopped and downloads paused, open **Settings → Downloads → Manage storage**. Choose **Phone storage**, or tap the mounted ext4 card and browse to the folder you want. You can enter a new folder name inside the folder shown. DeejayFish stores the current profile’s encrypted audio in a private subfolder there. After you confirm the move, the app restarts once and shows how much audio has been verified. You can cancel the copy from Home before the app switches to the new folder. Its sign-in and library files stay on your phone. Close DeejayFish before ejecting the card in Sailfish. If it was removed while the app was open, insert the same card and choose **Reconnect microSD card** in Manage storage.

## Open a Deezer link

In Sailfish’s **Open link** chooser, select **DeejayFish**. The app opens the linked song, album, artist, playlist or supported podcast. A song opens on its own page. Tap **Play** to listen. If sign-in is needed, the app keeps the link and opens it after restoring the session.

Supported Deezer short links resolve automatically. If a link cannot be resolved, select **Retry** or **Open in browser**. To open a link from the clipboard, use **Settings → Link handling → Open copied link**. Some apps open links in their own browser and skip the Sailfish chooser.

## Use the car screen with Sailplay

With [Sailplay](https://github.com/0312birdzhang/harbour-sailplay) projecting the phone to a CarPlay or Android Auto head unit, open DeejayFish on the phone first. The car's music view shows the current song and its controls. Browse lists Flow, your playlists, albums, favourite songs, downloads and saved radios, and searches Deezer; choosing a row starts it on the phone. Queue shows the play queue and jumps to the chosen song. Downloads play without a connection, as on the phone. With **Show lyrics** enabled in Sailplay, the car shows the lyrics Deezer provides for the playing song.

## Personalise the app

| Go to | To change |
| --- | --- |
| **Accounts and profiles** | Sign-in, the active profile and sign-out |
| **Appearance** | Ambience, layout, text and icon sizes, spacing and language |
| **Playback** | Streaming quality, gapless playback, sleep timer and buffering |
| **Downloads** | Download quality, Wi-Fi use, queue and storage |
| **Privacy and local data** | Listening history for the active profile |
| **Link handling** | Open a pasted or copied Deezer link |
| **Casting** | Experimental Chromecast or DLNA for online playback |
| **About and tools** | App version, local audio test and pending changes |

Interface language coverage varies by locale. See [languages](LANGUAGES.md), [compatibility](COMPATIBILITY.md) and [privacy](../PRIVACY.md).
