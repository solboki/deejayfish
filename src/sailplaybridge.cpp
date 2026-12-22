// SPDX-License-Identifier: AGPL-3.0-only
#include "sailplaybridge.h"

#ifdef SAILPLAY_BRIDGE_TEST
#include "../tests/sailplay/engine.h" // host test: a test double of the Engine
#else
#include "engine.h"
#endif
#include "sailplaycontent.h"
#include "sailplayprovider.h"

#include <QDBusConnection>
#include <QDateTime>
#include <QGuiApplication>
#include <QVector>

#include <memory>

namespace {

const QString RootId = QStringLiteral("root");
const QString FlowId = QStringLiteral("flow");
const QString PlaylistsId = QStringLiteral("playlists");
const QString AlbumsId = QStringLiteral("albums");
const QString SongsId = QStringLiteral("songs");
const QString DownloadsId = QStringLiteral("downloads");
const QString RadioId = QStringLiteral("radio");
const QString PlaylistPrefix = QStringLiteral("playlist/");
const QString AlbumPrefix = QStringLiteral("album/");
const QString SearchPrefix = QStringLiteral("search:");
const QString PlayAction = QStringLiteral("deejayfish.play");
const QString RadioAction = QStringLiteral("deejayfish.radio");

// A folder stays valid for paging and for choosing a row. Flow is a new
// selection on every request, so it is kept longest.
const qint64 LibrarySeconds = 60;
const qint64 CollectionSeconds = 300;
const qint64 FlowSeconds = 1800;
const int KeptFolders = 16;
const int KeptCollections = 4096;
const int RequestTimeoutMs = 45000;
const int SignInGraceSeconds = 20;
// The car waits five seconds for a page.
const int BrowseDeadlineMs = 3500;
// The play queue contract admits 10000 rows; the Engine has the same bound.
const int MaxRows = 10000;

qint64 now() { return QDateTime::currentMSecsSinceEpoch() / 1000; }

// Content1 text fields hold at most 1024 characters, identities 256.
QString bounded(const QString &text, int limit = 1024)
{
    QString t = text;
    t.replace(QChar::Null, QChar::Space);
    const QVector<uint> points = t.toUcs4();
    return points.size() <= limit ? t : QString::fromUcs4(points.constData(), limit);
}

// Deezer identifiers are positive decimal numbers (as Engine's validID).
bool validId(const QString &id)
{
    bool ok = false;
    const qulonglong n = id.toULongLong(&ok);
    return ok && n > 0 && QString::number(n) == id;
}

QString idOf(const QVariantMap &item) { return item.value(QStringLiteral("id")).toString(); }

QString titleOf(const QVariantMap &item)
{
    const QString name = item.value(QStringLiteral("name")).toString();
    return name.isEmpty() ? item.value(QStringLiteral("title")).toString() : name;
}

// The same precedence as the phone lists (BrowseModel.js subtitle()).
QString artistOf(const QVariantMap &item)
{
    for (const char *key : {"artistLine", "artistName"}) {
        const QString value = item.value(QLatin1String(key)).toString();
        if (!value.isEmpty())
            return value;
    }
    QStringList names;
    for (const QVariant &artist : item.value(QStringLiteral("artists")).toList()) {
        const QString name = artist.toMap().value(QStringLiteral("name")).toString();
        if (!name.isEmpty())
            names.append(name);
    }
    if (!names.isEmpty())
        return names.join(QStringLiteral(", "));
    return item.value(QStringLiteral("owner")).toString();
}

QVariantList listOf(const QVariantMap &result, const char *field)
{
    const QVariant named = result.value(QLatin1String(field));
    return named.isValid() ? named.toList() : result.value(QStringLiteral("items")).toList();
}

qint64 lifetime(const QString &id)
{
    if (id == FlowId)
        return FlowSeconds;
    if (id == PlaylistsId || id == AlbumsId || id == SongsId)
        return LibrarySeconds;
    return CollectionSeconds;
}

} // namespace

SailplayBridge::SailplayBridge(QObject *parent) : QObject(parent)
{
    // Downloads and library refreshes change the lists many times in a row:
    // at most one new catalogue version per second.
    changeTimer_.setSingleShot(true);
    changeTimer_.setInterval(1000);
    connect(&changeTimer_, &QTimer::timeout, this, [this] {
        folders_.clear();
        folderOrder_.clear();
        ++version_;
        publish();
    });
}

SailplayBridge::~SailplayBridge()
{
    if (provider_) {
        provider_->close();
        delete provider_;
    }
}

bool SailplayBridge::start()
{
    if (provider_)
        return true;
    provider_ = new SailplayProvider(QDBusConnection::sessionBus(), QStringLiteral("harbour-deejayfish"), state(),
        QStringList{QStringLiteral("media"), QStringLiteral("content"), QStringLiteral("queue")}, this);
    provider_->setActionHandler(QStringLiteral("content.browse"),
        [this](qulonglong invocation, const QVariantMap &parameters) { browse(invocation, parameters, false); });
    provider_->setActionHandler(QStringLiteral("content.search"),
        [this](qulonglong invocation, const QVariantMap &parameters) { browse(invocation, parameters, true); });
    provider_->setActionHandler(PlayAction,
        [this](qulonglong invocation, const QVariantMap &parameters) { play(invocation, parameters); });
    provider_->setActionHandler(RadioAction,
        [this](qulonglong invocation, const QVariantMap &parameters) { playRadio(invocation, parameters); });
    provider_->setActionHandler(QStringLiteral("queue.read"), [this](qulonglong invocation, const QVariantMap &) {
        provider_->complete(invocation, QVariantMap{{QStringLiteral("queue"), queue()}});
    });
    provider_->setActionHandler(QStringLiteral("queue.play"),
        [this](qulonglong invocation, const QVariantMap &parameters) { playQueue(invocation, parameters); });
    if (!provider_->start()) {
        qWarning("DeejayFish: Sailplay SDK objects not exported");
        delete provider_;
        provider_ = nullptr;
        return false;
    }
    return true;
}

void SailplayBridge::setEngine(Engine *engine)
{
    engine_ = engine;
    if (!engine_)
        return;
    connect(engine_, &Engine::response, this, &SailplayBridge::received);
    // The lists follow the library, the account and the saved radios. The
    // playing row and the SDK "media" state follow the player.
    connect(engine_, &Engine::libraryChanged, this, &SailplayBridge::catalogChanged);
    connect(engine_, &Engine::libraryStateChanged, this, &SailplayBridge::catalogChanged);
    connect(engine_, &Engine::accountChanged, this, &SailplayBridge::catalogChanged);
    connect(engine_, &Engine::radiosChanged, this, &SailplayBridge::catalogChanged);
    // offlineChanged also reports download progress; only a different number
    // of saved songs changes the Downloads list.
    connect(engine_, &Engine::offlineChanged, this, [this] {
        const int count = engine_->offlineCount();
        if (count != offlineCount_) {
            offlineCount_ = count;
            catalogChanged();
        }
    });
    connect(engine_, &Engine::currentChanged, this, &SailplayBridge::publish);
    started_ = now();
    parkTimer_.setInterval(1000);
    connect(&parkTimer_, &QTimer::timeout, this, &SailplayBridge::resumeParked);
    connect(engine_, &Engine::accountChanged, this, &SailplayBridge::resumeParked);
    // Lyrics are fetched only while a car screen is attached.
    const auto lyrics = [this] { updateLyrics(provider_ && provider_->sessionCount() > 0); };
    connect(engine_, &Engine::currentChanged, this, lyrics);
    connect(engine_, &Engine::accountChanged, this, lyrics);
    if (provider_)
        connect(provider_, &SailplayProvider::sessionsChanged, this, lyrics);
    connect(engine_, &Engine::playbackChanged, this, &SailplayBridge::publish);
    offlineCount_ = engine_->offlineCount();
    catalogChanged();
}

void SailplayBridge::setLabels(const QVariantMap &labels)
{
    if (labels == labels_)
        return;
    labels_ = labels;
    catalogChanged();
}

QString SailplayBridge::label(const QString &source) const
{
    const QString translated = labels_.value(source).toString();
    return translated.isEmpty() ? source : bounded(translated);
}

void SailplayBridge::catalogChanged()
{
    if (provider_)
        changeTimer_.start();
}

QVariantMap SailplayBridge::state() const
{
    // D-Bus needs a concrete type for every value, also when nothing plays.
    QVariantMap media{{QStringLiteral("trackId"), QString()}, {QStringLiteral("title"), QString()},
        {QStringLiteral("artist"), QString()}, {QStringLiteral("playing"), false}};
    if (engine_) {
        const QVariantMap current = engine_->current();
        media.insert(QStringLiteral("trackId"), bounded(idOf(current), 256));
        media.insert(QStringLiteral("title"), bounded(titleOf(current)));
        media.insert(QStringLiteral("artist"), bounded(artistOf(current)));
        media.insert(QStringLiteral("playing"), engine_->playbackStatus() == QStringLiteral("Playing"));
    }
    return QVariantMap{{QStringLiteral("media"), media}, {QStringLiteral("content"), root()},
        {QStringLiteral("contentPresentation"), rootPresentation()}};
}

void SailplayBridge::publish()
{
    if (provider_ && !provider_->publish(state()))
        qWarning("DeejayFish: Sailplay state not published");
}

QVariantMap SailplayBridge::root() const
{
    QVariantMap page = SailplayContent::page(RootId, bounded(QGuiApplication::applicationDisplayName()));
    page.insert(QStringLiteral("version"), version_);
    page.insert(QStringLiteral("searchEnabled"), true);
    // Folders only, so that the car can show them as tabs.
    QVariantList items;
    items << SailplayContent::item(FlowId, QStringLiteral("Flow"))
          << SailplayContent::item(PlaylistsId, label(QStringLiteral("Playlists")))
          << SailplayContent::item(AlbumsId, label(QStringLiteral("Albums")))
          << SailplayContent::item(SongsId, label(QStringLiteral("Songs")))
          << SailplayContent::item(DownloadsId, label(QStringLiteral("Downloads")))
          << SailplayContent::item(RadioId, label(QStringLiteral("Radio")));
    page.insert(QStringLiteral("items"), items);
    return page;
}

QVariantMap SailplayBridge::rootPresentation() const
{
    return SailplayContent::presentation(QStringLiteral("list"), true);
}

bool SailplayBridge::validFolder(const QString &id)
{
    if (id == FlowId || id == PlaylistsId || id == AlbumsId || id == SongsId || id == DownloadsId || id == RadioId)
        return true;
    if (id.startsWith(PlaylistPrefix))
        return validId(id.mid(PlaylistPrefix.size()));
    if (id.startsWith(AlbumPrefix))
        return validId(id.mid(AlbumPrefix.size()));
    if (id.startsWith(SearchPrefix)) {
        const QString query = id.mid(SearchPrefix.size());
        return query.trimmed().size() >= 2 && query.toUcs4().size() <= 256 && !query.contains(QChar::Null);
    }
    return false;
}

QString SailplayBridge::searchFolder(const QString &query) { return SearchPrefix + query.trimmed(); }

QString SailplayBridge::image(const QVariantMap &item, bool network) const
{
    QString url;
    for (const char *key : {"artworkUrl", "cover", "picture"}) {
        url = item.value(QLatin1String(key)).toString();
        if (!url.isEmpty())
            break;
    }
    if (url.isEmpty() || !engine_)
        return QString();
    // A cover already saved by the application, else its address while online
    // (the same choice as the phone pages). The car screen reads it itself.
    const QString source = engine_->artworkSource(url, network && engine_->connected());
    return source.startsWith(QStringLiteral("file:///")) || source.startsWith(QStringLiteral("https://")) ? source : QString();
}

void SailplayBridge::addTracks(Folder &folder, const QVariantList &tracks) const
{
    for (const QVariant &value : tracks) {
        if (folder.tracks.size() >= MaxRows)
            break;
        const QVariantMap track = value.toMap();
        const QString id = idOf(track);
        if (id.isEmpty())
            continue;
        // A playlist may hold the same song twice: the row identity is its
        // position, and the song identity travels in the parameters.
        const int index = folder.tracks.size();
        const QString row = QStringLiteral("t") + QString::number(index);
        const QString title = titleOf(track);
        QVariantMap item = SailplayContent::item(row, bounded(title.isEmpty() ? id : title), QStringLiteral("action"), PlayAction,
            QVariantMap{{QStringLiteral("folder"), folder.id}, {QStringLiteral("index"), uint(index)}, {QStringLiteral("id"), id}});
        item.insert(QStringLiteral("subtitle"), bounded(artistOf(track)));
        folder.rows.append(item);
        folder.tracks.append(track);
        folder.trackOf.insert(row, id);
        const QString cover = image(track, folder.mode != Offline);
        if (!cover.isEmpty())
            folder.images.insert(row, cover);
    }
}

void SailplayBridge::addCollections(Folder &folder, const QVariantList &items, const QString &prefix) const
{
    for (const QVariant &value : items) {
        if (folder.rows.size() >= MaxRows)
            break;
        const QVariantMap collection = value.toMap();
        const QString id = idOf(collection);
        if (!validId(id))
            continue;
        const QString row = prefix + id;
        if (folder.trackOf.contains(row))
            continue; // one row per collection
        const QString title = titleOf(collection);
        QVariantMap item = SailplayContent::item(row, bounded(title.isEmpty() ? id : title));
        item.insert(QStringLiteral("subtitle"), bounded(artistOf(collection)));
        folder.rows.append(item);
        folder.trackOf.insert(row, QString()); // a folder row, never the playing song
        const QString cover = image(collection);
        if (!cover.isEmpty())
            folder.images.insert(row, cover);
        // Remembered for the title of the opened folder and for the album
        // defaults of its songs.
        if (collections_.size() >= KeptCollections)
            collections_.clear();
        collections_.insert(row, collection);
    }
}

SailplayBridge::Folder SailplayBridge::build(const QString &id, const QVariantMap &result) const
{
    Folder folder;
    folder.id = id;
    folder.layout = QStringLiteral("list");
    folder.loaded = now();
    const QVariantMap listed = collections_.value(id);
    if (id == FlowId) folder.title = QStringLiteral("Flow");
    else if (id == PlaylistsId) folder.title = label(QStringLiteral("Playlists"));
    else if (id == AlbumsId) folder.title = label(QStringLiteral("Albums"));
    else if (id == SongsId) folder.title = label(QStringLiteral("Songs"));
    else if (id == DownloadsId) folder.title = label(QStringLiteral("Downloads"));
    else if (id == RadioId) folder.title = label(QStringLiteral("Radio"));
    else if (id.startsWith(SearchPrefix)) folder.title = label(QStringLiteral("Search"));
    else folder.title = bounded(titleOf(listed));

    if (result.contains(QStringLiteral("error"))) {
        folder.failed = true;
        folder.message = label(result.value(QStringLiteral("error")).toString());
        return folder;
    }
    if (id == PlaylistsId) {
        folder.layout = QStringLiteral("grid");
        addCollections(folder, listOf(result, "playlists"), PlaylistPrefix);
    } else if (id == AlbumsId) {
        folder.layout = QStringLiteral("grid");
        addCollections(folder, listOf(result, "albums"), AlbumPrefix);
    } else if (id == RadioId) {
        for (const QVariant &value : result.value(QStringLiteral("items")).toList()) {
            const QVariantMap station = value.toMap();
            const QString station_id = station.value(QStringLiteral("stationId"), station.value(QStringLiteral("id"))).toString();
            const QString row = QStringLiteral("radio/") + station_id;
            if (station_id.isEmpty() || row.size() > 256 || folder.trackOf.contains(row))
                continue;
            const QString title = titleOf(station);
            folder.rows.append(SailplayContent::item(row, bounded(title.isEmpty() ? station_id : title), QStringLiteral("action"),
                RadioAction, QVariantMap{{QStringLiteral("id"), station_id}}));
            folder.trackOf.insert(row, QString());
            folder.tracks.append(station);
            const QString cover = image(station);
            if (!cover.isEmpty())
                folder.images.insert(row, cover);
        }
        folder.layout = QStringLiteral("grid");
    } else if (id.startsWith(SearchPrefix)) {
        addTracks(folder, result.value(QStringLiteral("tracks")).toList());
        addCollections(folder, result.value(QStringLiteral("albums")).toList(), AlbumPrefix);
        addCollections(folder, result.value(QStringLiteral("playlists")).toList(), PlaylistPrefix);
    } else if (id.startsWith(PlaylistPrefix)) {
        // As the phone page does: the Home shelf learns which playlist played.
        QVariantList tracks;
        for (const QVariant &value : listOf(result, "tracks")) {
            QVariantMap track = value.toMap();
            track.insert(QStringLiteral("homePlaylistId"), id.mid(PlaylistPrefix.size()));
            tracks.append(track);
        }
        addTracks(folder, tracks);
    } else if (id.startsWith(AlbumPrefix)) {
        // An album's track list may omit what the album itself carries.
        const QString album = id.mid(AlbumPrefix.size());
        QVariantList tracks;
        for (const QVariant &value : listOf(result, "tracks")) {
            QVariantMap track = value.toMap();
            if (track.value(QStringLiteral("artworkUrl")).toString().isEmpty())
                for (const char *key : {"artworkUrl", "cover", "picture"})
                    if (!listed.value(QLatin1String(key)).toString().isEmpty()) {
                        track.insert(QStringLiteral("artworkUrl"), listed.value(QLatin1String(key)));
                        break;
                    }
            if (track.value(QStringLiteral("albumId")).toString().isEmpty())
                track.insert(QStringLiteral("albumId"), album);
            if (track.value(QStringLiteral("albumName")).toString().isEmpty() && !titleOf(listed).isEmpty())
                track.insert(QStringLiteral("albumName"), titleOf(listed));
            if (artistOf(track).isEmpty() && !artistOf(listed).isEmpty())
                track.insert(QStringLiteral("artistLine"), artistOf(listed));
            tracks.append(track);
        }
        if (folder.title.isEmpty() && !tracks.isEmpty())
            folder.title = bounded(tracks.first().toMap().value(QStringLiteral("albumName")).toString());
        addTracks(folder, tracks);
    } else {
        if (id == FlowId) folder.mode = Flow;
        if (id == DownloadsId) folder.mode = Offline;
        addTracks(folder, listOf(result, "tracks"));
    }
    return folder;
}

QVariantMap SailplayBridge::page(const Folder &folder, uint offset, uint limit, QVariantMap *presentation) const
{
    QVariantMap page = SailplayContent::page(folder.id, folder.title);
    page.insert(QStringLiteral("version"), version_);
    page.insert(QStringLiteral("searchEnabled"), true);
    page.insert(QStringLiteral("offset"), offset);
    const QString playing = engine_ ? idOf(engine_->current()) : QString();
    QVariantMap hints = SailplayContent::presentation(folder.layout);
    QVariantList items;
    const uint total = uint(folder.rows.size());
    for (uint i = offset; i < total && uint(items.size()) < qMin(limit, 50u); ++i) {
        const QVariantMap row = folder.rows.at(int(i)).toMap();
        const QString id = row.value(QStringLiteral("id")).toString();
        const QString track = folder.trackOf.value(id);
        SailplayContent::hint(hints, id, folder.images.value(id),
            !track.isEmpty() && track == playing ? QStringLiteral("playing") : QString());
        items.append(row);
    }
    page.insert(QStringLiteral("items"), items);
    page.insert(QStringLiteral("hasMore"), offset + uint(items.size()) < total);
    if (folder.pending) {
        page.insert(QStringLiteral("message"), QStringLiteral("\u2026"));
        page.insert(QStringLiteral("messageKind"), QStringLiteral("info"));
    } else if (folder.failed) {
        page.insert(QStringLiteral("message"), bounded(folder.message));
        page.insert(QStringLiteral("messageKind"), QStringLiteral("error"));
    } else if (folder.rows.isEmpty()) {
        page.insert(QStringLiteral("message"), label(QStringLiteral("No results")));
        page.insert(QStringLiteral("messageKind"), QStringLiteral("info"));
    }
    if (presentation)
        *presentation = hints;
    return page;
}

QString SailplayBridge::lyricsText(const QVariantMap &result)
{
    // The limits are those of the car screen: 2048 timed lines of 512
    // characters, or 16384 characters of plain text.
    QStringList lines;
    for (const QVariant &value : result.value(QStringLiteral("synced")).toList()) {
        const QVariantMap line = value.toMap();
        bool ok = false;
        const qlonglong ms = line.value(QStringLiteral("timeMs")).toLongLong(&ok);
        const QString text = line.value(QStringLiteral("text")).toString().simplified().left(512);
        if (!ok || ms < 0 || ms > 86400000 || text.isEmpty() || lines.size() >= 2048)
            continue;
        // A bracket would read as another LRC tag.
        QString words = text;
        words.replace(QLatin1Char('['), QLatin1Char('(')).replace(QLatin1Char(']'), QLatin1Char(')'));
        lines.append(QStringLiteral("[%1:%2.%3]%4").arg(ms / 60000, 2, 10, QLatin1Char('0'))
            .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0')).arg(ms % 1000 / 10, 2, 10, QLatin1Char('0')).arg(words));
    }
    if (!lines.isEmpty())
        return lines.join(QLatin1Char('\n'));
    QString plain = result.value(QStringLiteral("plain")).toString().trimmed().left(16384);
    for (QChar &character : plain)
        if (character.unicode() < 32 && character != QLatin1Char('\n'))
            character = QLatin1Char(' ');
    return plain;
}

void SailplayBridge::updateLyrics(bool wanted)
{
    if (!engine_)
        return;
    const QString id = idOf(engine_->current());
    if (id != lyricsTrack_) {
        // Never leave the previous song's lyrics under the new one.
        lyricsTrack_ = id;
        lyricsAsked_.clear();
        lyricsToken_ = -1;
        emit lyricsChanged(id, QString());
    }
    // Deezer songs only: radios, episodes and local identities have none.
    if (!wanted || !validId(id) || lyricsAsked_ == id || !engine_->connected())
        return;
    lyricsAsked_ = id;
    lyricsFallback_ = false;
    lyricsToken_ = engine_->request(QStringLiteral("syncedLyrics"), id);
}

void SailplayBridge::remember(const Folder &folder)
{
    folderOrder_.removeAll(folder.id);
    folderOrder_.append(folder.id);
    folders_.insert(folder.id, folder);
    while (folderOrder_.size() > KeptFolders)
        folders_.remove(folderOrder_.takeFirst());
}

void SailplayBridge::load(const QString &id, const Loaded &done, bool now_)
{
    if (!engine_) {
        Folder folder = build(id, QVariantMap{{QStringLiteral("error"), QStringLiteral("DeejayFish is starting")}});
        done(folder);
        return;
    }
    // Lists the Engine holds itself are read fresh every time.
    if (id == DownloadsId || id == RadioId) {
        const Folder folder = build(id, QVariantMap{{QStringLiteral("items"),
            id == DownloadsId ? engine_->offline() : engine_->favoriteRadios()}});
        remember(folder);
        done(folder);
        return;
    }
    if (!now_ && signingIn()) {
        parked_.append(Parked{id, done, now()});
        parkTimer_.start();
        return;
    }
    const auto kept = folders_.constFind(id);
    if (kept != folders_.constEnd() && now() - kept->loaded >= 0 && now() - kept->loaded < lifetime(id)) {
        done(*kept);
        return;
    }
    if (waiting_.contains(id)) {
        waiting_[id].append(done);
        return;
    }
    int token = -1;
    if (id == PlaylistsId) token = engine_->requestLibrary(QStringLiteral("playlists"));
    else if (id == AlbumsId) token = engine_->requestLibrary(QStringLiteral("profileAlbums"));
    else if (id == SongsId) token = engine_->requestLibrary(QStringLiteral("favorites"));
    else if (id == FlowId) token = engine_->request(QStringLiteral("flow"));
    else if (id.startsWith(PlaylistPrefix)) token = engine_->request(QStringLiteral("playlist"), id.mid(PlaylistPrefix.size()));
    else if (id.startsWith(AlbumPrefix)) token = engine_->request(QStringLiteral("album"), id.mid(AlbumPrefix.size()));
    else if (id.startsWith(SearchPrefix)) token = engine_->request(QStringLiteral("search"), id.mid(SearchPrefix.size()));
    if (token < 0) {
        done(build(id, QVariantMap{{QStringLiteral("error"), QStringLiteral("No results")}}));
        return;
    }
    waiting_[id].append(done);
    requests_.insert(token, id);
    // Every accepted SDK request must end; do not depend on a reply that a
    // sign-out or a profile switch may drop.
    QTimer::singleShot(RequestTimeoutMs, this, [this, token] {
        if (requests_.contains(token))
            received(token, QVariantMap{{QStringLiteral("error"), QStringLiteral("Service request failed")}});
    });
}

bool SailplayBridge::signingIn() const
{
    if (!engine_ || engine_->connected())
        return false;
    // The saved session is restored a moment after the start; a request sent
    // before that would only return the Engine's sign-in message.
    return engine_->connecting()
        || (engine_->savedSession() && now() - started_ >= 0 && now() - started_ < SignInGraceSeconds);
}

void SailplayBridge::resumeParked()
{
    const bool wait = signingIn();
    QList<Parked> held;
    held.swap(parked_);
    for (const Parked &entry : held) {
        // Every accepted SDK request must end, signed in or not.
        if (wait && now() - entry.since >= 0 && now() - entry.since < SignInGraceSeconds)
            parked_.append(entry);
        else
            load(entry.id, entry.done, true);
    }
    if (parked_.isEmpty())
        parkTimer_.stop();
}

void SailplayBridge::received(int token, const QVariantMap &result)
{
    if (token == lyricsToken_) {
        lyricsToken_ = -1;
        const QString text = result.contains(QStringLiteral("error")) ? QString() : lyricsText(result);
        if (lyricsAsked_ != lyricsTrack_)
            return; // the song changed meanwhile
        if (text.isEmpty() && !lyricsFallback_) {
            // The same second source as the phone's lyrics page.
            lyricsFallback_ = true;
            lyricsToken_ = engine_->request(QStringLiteral("lyrics"), lyricsTrack_);
        } else if (!text.isEmpty()) {
            emit lyricsChanged(lyricsTrack_, text);
        }
        return;
    }
    const auto request = requests_.find(token);
    if (request == requests_.end())
        return; // a reply for a phone page
    const QString id = request.value();
    requests_.erase(request);
    const Folder folder = build(id, result);
    if (!folder.failed)
        remember(folder);
    const QList<Loaded> callbacks = waiting_.take(id);
    for (const Loaded &done : callbacks)
        done(folder);
}

void SailplayBridge::browse(qulonglong invocation, const QVariantMap &parameters, bool search)
{
    if (!SailplayContent::validQuery(parameters, search)) {
        provider_->fail(invocation, QStringLiteral("NotFound"), QStringLiteral("Invalid query"));
        return;
    }
    const QString id = parameters.value(QStringLiteral("id")).toString();
    const uint offset = parameters.value(QStringLiteral("offset")).toUInt();
    const uint limit = parameters.value(QStringLiteral("limit")).toUInt();
    const QString query = parameters.value(QStringLiteral("query")).toString();
    if (!search && id == RootId) {
        QVariantMap page = root();
        if (offset > 0) {
            page.insert(QStringLiteral("items"), QVariantList());
            page.insert(QStringLiteral("offset"), offset);
        }
        provider_->complete(invocation, QVariantMap{{QStringLiteral("content"), page},
            {QStringLiteral("presentation"), rootPresentation()}});
        return;
    }
    if (id != RootId && !validFolder(id)) {
        provider_->fail(invocation, QStringLiteral("NotFound"), QStringLiteral("Unknown folder"));
        return;
    }
    const QString folder = search ? searchFolder(query) : id;
    if (search && !validFolder(folder)) {
        // A search needs two characters, as on the phone.
        Folder empty = build(SearchPrefix, QVariantMap());
        empty.id = id;
        provider_->complete(invocation, QVariantMap{{QStringLiteral("content"), page(empty, offset, limit, nullptr)}});
        return;
    }
    // A list that is slow to come (the account still signing in, a busy
    // Engine) is answered as loading before the car gives up; the catalogue
    // version then changes when the list is there, and the car asks again.
    const std::shared_ptr<bool> answered = std::make_shared<bool>(false);
    const auto reply = [this, invocation, id, offset, limit, answered](const Folder &loaded) {
        if (*answered) {
            if (!loaded.pending && !loaded.failed) {
                ++version_;
                publish();
            }
            return;
        }
        *answered = true;
        // The reply carries the identity the car asked for (a search is asked
        // from the folder being shown).
        Folder shown = loaded;
        shown.id = id;
        QVariantMap hints;
        const QVariantMap content = page(shown, offset, limit, &hints);
        QVariantMap result{{QStringLiteral("content"), content}};
        if (!hints.isEmpty())
            result.insert(QStringLiteral("presentation"), hints);
        provider_->complete(invocation, result);
    };
    QTimer::singleShot(BrowseDeadlineMs, this, [this, reply, folder, answered] {
        if (*answered)
            return;
        Folder loading = build(folder, QVariantMap{{QStringLiteral("error"), QString()}});
        loading.pending = true;
        reply(loading);
    });
    load(folder, reply);
}

QString SailplayBridge::playError(int mode) const
{
    // The Engine refuses these cases with a message on the phone only; the
    // car gets the same reason.
    if (!engine_)
        return QStringLiteral("DeejayFish is starting");
    if (engine_->casting())
        return QStringLiteral("Disconnect Cast before changing the local queue");
    if (mode == Offline)
        return engine_->ready() && engine_->premium() ? QString() : QStringLiteral("Connect to Deezer once to verify offline access");
    return engine_->connected() && engine_->premium() ? QString() : QStringLiteral("Sign in with an eligible paid Deezer account first");
}

void SailplayBridge::play(qulonglong invocation, const QVariantMap &parameters)
{
    const QString folder = parameters.value(QStringLiteral("folder")).toString();
    const QString id = parameters.value(QStringLiteral("id")).toString();
    bool ok = false;
    const uint index = parameters.value(QStringLiteral("index")).toUInt(&ok);
    if (!ok || id.isEmpty() || !validFolder(folder)) {
        provider_->fail(invocation, QStringLiteral("NotFound"), QStringLiteral("Unknown song"));
        return;
    }
    load(folder, [this, invocation, index, id](const Folder &loaded) {
        if (loaded.failed) {
            provider_->fail(invocation, QStringLiteral("Failed"), loaded.message);
            return;
        }
        // The list may have been reloaded since the car displayed it.
        if (int(index) >= loaded.tracks.size() || idOf(loaded.tracks.at(int(index)).toMap()) != id) {
            provider_->fail(invocation, QStringLiteral("StaleRevision"), QStringLiteral("The list has changed"));
            return;
        }
        const QString refused = playError(loaded.mode);
        if (!refused.isEmpty()) {
            provider_->fail(invocation, QStringLiteral("Failed"), label(refused));
            return;
        }
        if (loaded.mode == Offline)
            engine_->playOffline(loaded.tracks, int(index));
        else
            engine_->playList(loaded.tracks, int(index), loaded.mode == Flow);
        provider_->complete(invocation, QVariantMap{{QStringLiteral("started"), true}});
    });
}

void SailplayBridge::playRadio(qulonglong invocation, const QVariantMap &parameters)
{
    const QString id = parameters.value(QStringLiteral("id")).toString();
    QVariantMap station;
    if (engine_)
        for (const QVariant &value : engine_->favoriteRadios()) {
            const QVariantMap candidate = value.toMap();
            if (!id.isEmpty() && candidate.value(QStringLiteral("stationId"), candidate.value(QStringLiteral("id"))).toString() == id) {
                station = candidate;
                break;
            }
        }
    if (station.isEmpty()) {
        provider_->fail(invocation, QStringLiteral("NotFound"), QStringLiteral("Unknown station"));
        return;
    }
    QString refused = playError(Online);
    if (refused.isEmpty() && engine_->linkedProfile())
        refused = QStringLiteral("Radio playback is not yet supported for linked profiles");
    if (!refused.isEmpty()) {
        provider_->fail(invocation, QStringLiteral("Failed"), label(refused));
        return;
    }
    engine_->playRadio(station);
    provider_->complete(invocation, QVariantMap{{QStringLiteral("started"), true}});
}

QVariantMap SailplayBridge::queue() const
{
    QVariantList items;
    int current = -1;
    if (engine_) {
        const QVariantList tracks = engine_->queue();
        for (int i = 0; i < tracks.size() && i < MaxRows; ++i) {
            const QVariantMap track = tracks.at(i).toMap();
            const QString id = idOf(track);
            const QString title = titleOf(track);
            items.append(QVariantMap{{QStringLiteral("id"), bounded(id.isEmpty() ? QStringLiteral("row") + QString::number(i) : id, 256)},
                {QStringLiteral("title"), bounded(title.isEmpty() ? id : title)},
                {QStringLiteral("subtitle"), bounded(artistOf(track))}});
        }
        current = engine_->queueIndex() >= 0 && engine_->queueIndex() < items.size() ? engine_->queueIndex() : -1;
    }
    return QVariantMap{{QStringLiteral("items"), items}, {QStringLiteral("index"), current}};
}

void SailplayBridge::playQueue(qulonglong invocation, const QVariantMap &parameters)
{
    bool ok = false;
    const uint index = parameters.value(QStringLiteral("index")).toUInt(&ok);
    const QString id = parameters.value(QStringLiteral("id")).toString();
    const QVariantList rows = queue().value(QStringLiteral("items")).toList();
    if (!ok || int(index) >= rows.size() || rows.at(int(index)).toMap().value(QStringLiteral("id")).toString() != id) {
        provider_->fail(invocation, QStringLiteral("StaleRevision"), QStringLiteral("The queue has changed"));
        return;
    }
    if (!engine_->ready()) {
        provider_->fail(invocation, QStringLiteral("Failed"), label(QStringLiteral("Sign in with an eligible paid Deezer account first")));
        return;
    }
    engine_->playIndex(int(index));
    provider_->complete(invocation, QVariantMap{{QStringLiteral("started"), true}});
}
