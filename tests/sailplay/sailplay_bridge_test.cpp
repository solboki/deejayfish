// SPDX-License-Identifier: AGPL-3.0-only
#include "engine.h"
#include "sailplaybridge.h"
#include "sailplaycontent.h"

#include <QCoreApplication>
#include <cstdio>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { ++failures; std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); } } while (0)

static QVariantMap track(const QString &id, const QString &name, const QString &artist)
{
    return {{"id", id}, {"name", name}, {"artistLine", artist}, {"artworkUrl", "https://cdn.example/" + id + ".jpg"}};
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    Engine engine;
    SailplayBridge bridge;
    bridge.setEngine(&engine);
    bridge.setLabels({{"Playlists", "Listes"}, {"No results", "Aucun résultat"}});

    // Root: folders only, valid for the tab bar, titles from the catalogue.
    const QVariantMap root = bridge.root();
    CHECK(SailplayContent::validRoot(root));
    CHECK(root.value("items").toList().size() == 6);
    CHECK(root.value("items").toList().at(1).toMap().value("title").toString() == "Listes");
    CHECK(root.value("items").toList().at(2).toMap().value("title").toString() == "Albums");
    for (const QVariant &row : root.value("items").toList())
        CHECK(row.toMap().value("kind").toString() == "folder" && SailplayBridge::validFolder(row.toMap().value("id").toString()));
    CHECK(bridge.rootPresentation().value("tabs").toBool());

    // Folder identities come from the car: only known shapes are accepted.
    CHECK(SailplayBridge::validFolder("playlist/908622995"));
    CHECK(SailplayBridge::validFolder("album/12"));
    CHECK(!SailplayBridge::validFolder("playlist/"));
    CHECK(!SailplayBridge::validFolder("playlist/0"));
    CHECK(!SailplayBridge::validFolder("playlist/12/../3"));
    CHECK(!SailplayBridge::validFolder("album/-4"));
    CHECK(!SailplayBridge::validFolder("session"));
    CHECK(SailplayBridge::validFolder(SailplayBridge::searchFolder("  daft punk ")));
    CHECK(!SailplayBridge::validFolder(SailplayBridge::searchFolder(" a ")));

    // Collections: one folder row each, covers as hints, grid layout.
    const QVariantMap playlists{{"playlists", QVariantList{
        QVariantMap{{"id", "11"}, {"name", "Road"}, {"owner", "Me"}, {"artworkUrl", "https://cdn.example/p11.jpg"}},
        QVariantMap{{"id", "11"}, {"name", "Road again"}},
        QVariantMap{{"id", "x"}, {"name", "Bad identity"}},
        QVariantMap{{"id", 12}, {"title", "Numbers"}}}}};
    SailplayBridge::Folder lists = bridge.build("playlists", playlists);
    QVariantMap hints;
    QVariantMap page = bridge.page(lists, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page));
    CHECK(page.value("title").toString() == "Listes");
    CHECK(page.value("items").toList().size() == 2);
    CHECK(page.value("items").toList().at(0).toMap().value("id").toString() == "playlist/11");
    CHECK(page.value("items").toList().at(0).toMap().value("subtitle").toString() == "Me");
    CHECK(page.value("items").toList().at(1).toMap().value("id").toString() == "playlist/12");
    CHECK(hints.value("layout").toString() == "grid");
    CHECK(hints.value("items").toMap().value("playlist/11").toMap().value("image").toString() == "https://cdn.example/p11.jpg");
    CHECK(SailplayContent::cleanPresentation(hints, page) == hints);

    // Songs: paging, duplicates kept, the playing song marked, play parameters.
    QVariantList many;
    for (int i = 0; i < 120; ++i)
        many.append(track(QString::number(1000 + i % 100), "Song " + QString::number(i), "Artist"));
    engine.currentTrack = track("1007", "Song 7", "Artist");
    SailplayBridge::Folder songs = bridge.build("playlist/11", QVariantMap{{"tracks", many}});
    CHECK(songs.title == "Road");
    CHECK(songs.tracks.size() == 120);
    CHECK(songs.tracks.at(3).toMap().value("homePlaylistId").toString() == "11");
    page = bridge.page(songs, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page));
    CHECK(page.value("items").toList().size() == 50 && page.value("hasMore").toBool());
    CHECK(hints.value("items").toMap().value("t7").toMap().value("playback").toString() == "playing");
    CHECK(!hints.value("items").toMap().value("t8").toMap().contains("playback"));
    const QVariantMap seventh = page.value("items").toList().at(7).toMap();
    CHECK(seventh.value("action").toString() == "deejayfish.play");
    CHECK(seventh.value("parameters").toMap().value("folder").toString() == "playlist/11");
    CHECK(seventh.value("parameters").toMap().value("index").toUInt() == 7);
    CHECK(seventh.value("parameters").toMap().value("id").toString() == "1007");
    page = bridge.page(songs, 100, 50, &hints);
    CHECK(SailplayContent::validPage(page));
    CHECK(page.value("items").toList().size() == 20 && !page.value("hasMore").toBool());
    CHECK(page.value("offset").toUInt() == 100);
    CHECK(page.value("items").toList().at(7).toMap().value("id").toString() == "t107");
    CHECK(hints.value("items").toMap().value("t107").toMap().value("playback").toString() == "playing");
    page = bridge.page(songs, 500, 50, &hints);
    CHECK(SailplayContent::validPage(page) && page.value("items").toList().isEmpty());

    // Albums fill what their track list omits.
    bridge.build("albums", QVariantMap{{"albums", QVariantList{
        QVariantMap{{"id", "77"}, {"name", "Discovery"}, {"artistName", "Daft Punk"}, {"cover", "https://cdn.example/a77.jpg"}}}}});
    SailplayBridge::Folder album = bridge.build("album/77", QVariantMap{{"tracks", QVariantList{QVariantMap{{"id", "5"}, {"name", "One More Time"}}}}});
    CHECK(album.title == "Discovery");
    const QVariantMap first = album.tracks.first().toMap();
    CHECK(first.value("albumId").toString() == "77" && first.value("albumName").toString() == "Discovery");
    CHECK(first.value("artistLine").toString() == "Daft Punk" && first.value("artworkUrl").toString() == "https://cdn.example/a77.jpg");

    // Flow and downloads keep the Engine's own playback paths.
    CHECK(bridge.build("flow", QVariantMap{{"tracks", many}}).mode == SailplayBridge::Flow);
    CHECK(bridge.build("downloads", QVariantMap{{"items", many}}).mode == SailplayBridge::Offline);
    CHECK(bridge.build("songs", QVariantMap{{"tracks", many}}).mode == SailplayBridge::Online);

    // Covers come from the network whenever the account is connected, even
    // while the phone queue plays downloads; downloads use saved covers only.
    engine.isOffline = true;
    const QVariantList covered{QVariantMap{{"id", "5"}, {"name", "Song"}, {"artworkUrl", "https://cdn.example/t5.jpg"}}};
    QVariantMap coverHints;
    bridge.page(bridge.build("songs", QVariantMap{{"tracks", covered}}), 0, 50, &coverHints);
    CHECK(coverHints.value("items").toMap().value("t0").toMap().value("image").toString() == "https://cdn.example/t5.jpg");
    coverHints.clear();
    bridge.page(bridge.build("downloads", QVariantMap{{"items", covered}}), 0, 50, &coverHints);
    CHECK(!coverHints.contains("items"));
    engine.isOffline = false;

    // Search mixes songs and folders; rows stay unique.
    SailplayBridge::Folder found = bridge.build(SailplayBridge::searchFolder("daft"), QVariantMap{
        {"tracks", QVariantList{track("5", "One More Time", "Daft Punk")}},
        {"albums", QVariantList{QVariantMap{{"id", "77"}, {"name", "Discovery"}}}},
        {"playlists", QVariantList{QVariantMap{{"id", "11"}, {"name", "Road"}}}},
        {"artists", QVariantList{QVariantMap{{"id", "27"}, {"name", "Daft Punk"}}}}});
    page = bridge.page(found, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page) && page.value("items").toList().size() == 3);

    // Radio favourites and failures.
    SailplayBridge::Folder radio = bridge.build("radio", QVariantMap{{"items", QVariantList{
        QVariantMap{{"id", "fip"}, {"name", "FIP"}}, QVariantMap{{"id", "fip"}, {"name", "FIP"}}, QVariantMap{{"name", "No identity"}}}}});
    page = bridge.page(radio, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page) && page.value("items").toList().size() == 1);
    CHECK(page.value("items").toList().first().toMap().value("action").toString() == "deejayfish.radio");
    SailplayBridge::Folder failed = bridge.build("songs", QVariantMap{{"error", "Sign in to browse"}});
    page = bridge.page(failed, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page) && page.value("messageKind").toString() == "error");
    CHECK(page.value("message").toString() == "Sign in to browse");
    page = bridge.page(bridge.build("songs", QVariantMap()), 0, 50, &hints);
    CHECK(page.value("messageKind").toString() == "info" && page.value("message").toString() == "Aucun résultat");

    // Over-long and hostile text is bounded, never rejected.
    SailplayBridge::Folder odd = bridge.build("songs", QVariantMap{{"tracks", QVariantList{
        track("9", QString(3000, QChar('x')), QString("a") + QChar(0) + "b")}}});
    page = bridge.page(odd, 0, 50, &hints);
    CHECK(SailplayContent::validPage(page));
    CHECK(page.value("items").toList().first().toMap().value("title").toString().size() == 1024);

    // The play queue in the shape of the queue contract.
    engine.queueRows = QVariantList{track("1", "A", "X"), track("2", "B", "Y"), QVariantMap{{"name", "No identity"}}};
    engine.index = 1;
    const QVariantMap queue = bridge.queue();
    CHECK(queue.value("index").toInt() == 1 && queue.value("items").toList().size() == 3);
    CHECK(queue.value("items").toList().at(1).toMap().value("id").toString() == "2");
    CHECK(!queue.value("items").toList().at(2).toMap().value("id").toString().isEmpty());
    engine.index = 9;
    CHECK(bridge.queue().value("index").toInt() == -1);

    // Lyrics for the car screen: LRC when timed, plain text otherwise, only
    // while a car is attached, and never those of the previous song.
    CHECK(SailplayBridge::lyricsText(QVariantMap{{"synced", QVariantList{
        QVariantMap{{"timeMs", 1230}, {"text", "First [la]\nline"}},
        QVariantMap{{"timeMs", 75040}, {"text", "Second"}},
        QVariantMap{{"timeMs", -5}, {"text", "Bad"}}}}, {"plain", "ignored"}})
        == "[00:01.23]First (la) line\n[01:15.04]Second");
    CHECK(SailplayBridge::lyricsText(QVariantMap{{"plain", " One\nTwo "}}) == "One\nTwo");
    CHECK(SailplayBridge::lyricsText(QVariantMap{}).isEmpty());
    QStringList published;
    QObject::connect(&bridge, &SailplayBridge::lyricsChanged, [&published](const QString &id, const QString &text) {
        published.append(id + "=" + text); });
    engine.calls.clear();
    engine.currentTrack = QVariantMap{{"id", "5"}, {"name", "Song"}};
    bridge.updateLyrics(false);
    CHECK(published == QStringList{"5="} && engine.calls.isEmpty());
    engine.results.insert("syncedLyrics:5", QVariantMap{{"synced", QVariantList{}}, {"plain", ""}});
    engine.results.insert("lyrics:5", QVariantMap{{"plain", "Words"}});
    bridge.updateLyrics(true);
    bridge.updateLyrics(true);
    QCoreApplication::processEvents(); QCoreApplication::processEvents();
    CHECK(engine.calls == (QStringList{"request syncedLyrics:5", "request lyrics:5"}));
    CHECK(published.size() == 2 && published.last() == "5=Words");
    engine.results.insert("syncedLyrics:6", QVariantMap{{"synced", QVariantList{QVariantMap{{"timeMs", 0}, {"text", "Late"}}}}});
    engine.currentTrack = QVariantMap{{"id", "6"}};
    bridge.updateLyrics(true);
    engine.currentTrack = QVariantMap{{"id", "radio:9"}};
    bridge.updateLyrics(true);
    QCoreApplication::processEvents(); QCoreApplication::processEvents();
    CHECK(published.mid(2) == (QStringList{"6=", "radio:9="}));

    // Right after a start the saved account is still signing in: online
    // lists wait for it instead of answering with a sign-in message.
    CHECK(!bridge.signingIn());
    engine.isConnected = false;
    CHECK(!bridge.signingIn());
    engine.hasSession = true;
    CHECK(bridge.signingIn());
    engine.hasSession = false; engine.isConnecting = true;
    CHECK(bridge.signingIn());
    engine.isConnected = true;
    CHECK(!bridge.signingIn());
    engine.isConnecting = false;

    // A list that is slow to come is answered as loading, a valid page.
    SailplayBridge::Folder slow = bridge.build("playlists", QVariantMap{{"error", QString()}});
    slow.pending = true;
    const QVariantMap loadingPage = bridge.page(slow, 0, 50, nullptr);
    CHECK(SailplayContent::validPage(loadingPage));
    CHECK(loadingPage.value("items").toList().isEmpty() && loadingPage.value("messageKind").toString() == "info");
    CHECK(loadingPage.value("message").toString() == QString(QChar(0x2026)));

    if (failures)
        std::fprintf(stderr, "%d check(s) failed\n", failures);
    else
        std::puts("sailplay bridge: all checks passed");
    return failures ? 1 : 0;
}
