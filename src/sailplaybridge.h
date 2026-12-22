// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <functional>

class Engine;
class SailplayProvider;

// DeejayFish on the car screen with Sailplay (wireless CarPlay / Android Auto,
// see sailplay-sdk/README.md).
//
// Sailplay already shows any running MPRIS player. With its application SDK
// the car can also browse this account's music (Flow, playlists, albums,
// favourite songs, downloads, radio favourites, search), start a row, and read
// and use the play queue. Transport controls stay on MPRIS.
//
// The bridge exports the SDK objects on the session bus under the existing
// D-Bus name of the application (X-Sailplay-Service in the desktop file). It
// is a second presentation of the same Engine: every list comes from the
// requests the phone pages already use, and playback is started through the
// same Engine calls, so account, premium, offline and cast rules are unchanged.
//
// The car asks for one page at a time (at most 50 rows). A folder is loaded
// once, kept for a short time so that paging and choosing a row use the same
// list, and dropped when the library, the downloads or the account change.
class SailplayBridge : public QObject {
    Q_OBJECT
public:
    explicit SailplayBridge(QObject *parent=nullptr);
    ~SailplayBridge() override;

    // Export the SDK objects. Called before the application's D-Bus name is
    // acquired, so a car that starts DeejayFish over D-Bus finds them at once.
    // Until an Engine is attached the car sees an empty, valid catalogue.
    bool start();
    void setEngine(Engine *engine);

    // Folder titles in the interface language, from the QML catalogue
    // (Locale.js). Unknown keys keep the English source text.
    Q_INVOKABLE void setLabels(const QVariantMap &labels);

    // One folder with everything needed to page through it and to play a row.
    struct Folder {
        QString id, title, layout, message;
        QVariantList rows;               // Content1 rows, complete list
        QHash<QString,QString> images;   // row id -> cover
        QHash<QString,QString> trackOf;  // row id -> track id
        QVariantList tracks;             // playable tracks, as the Engine takes them
        int mode=0;                      // Online, Flow or Offline
        bool failed=false;
        bool pending=false; // still loading: answered so the car does not time out
        qint64 loaded=0;
    };
    enum Mode { Online, Flow, Offline };

    // The pages as the car gets them; public for the host tests (no D-Bus).
    QVariantMap root() const;
    QVariantMap rootPresentation() const;
    static bool validFolder(const QString &id);
    static QString searchFolder(const QString &query);
    Folder build(const QString &id,const QVariantMap &result) const;
    QVariantMap page(const Folder &folder,uint offset,uint limit,QVariantMap *presentation) const;
    QVariantMap queue() const;
    qulonglong catalogVersion() const { return version_; }
    // Lyrics of the playing song for the car screen, which reads them from
    // the MPRIS metadata (xesam:asText): timed lines as LRC, else plain text.
    static QString lyricsText(const QVariantMap &result);
    void updateLyrics(bool wanted);
    // True while the saved account is still being signed in after a start:
    // online lists then wait instead of failing with a sign-in message.
    bool signingIn() const;

signals:
    void lyricsChanged(const QString &trackId,const QString &text);

private:
    using Loaded=std::function<void(const Folder&)>;
    void load(const QString &id,const Loaded &done,bool now_=false);
    void received(int token,const QVariantMap &result);
    void browse(qulonglong invocation,const QVariantMap &parameters,bool search);
    void play(qulonglong invocation,const QVariantMap &parameters);
    void playRadio(qulonglong invocation,const QVariantMap &parameters);
    void playQueue(qulonglong invocation,const QVariantMap &parameters);
    void catalogChanged();
    void publish();
    QVariantMap state() const;
    QString label(const QString &source) const;
    QString playError(int mode) const;
    QString image(const QVariantMap &item, bool network = true) const;
    void addTracks(Folder &folder,const QVariantList &tracks) const;
    void addCollections(Folder &folder,const QVariantList &items,const QString &prefix) const;
    void remember(const Folder &folder);

    Engine *engine_=nullptr;
    SailplayProvider *provider_=nullptr;
    QVariantMap labels_;
    QHash<QString,Folder> folders_;
    QStringList folderOrder_;
    mutable QHash<QString,QVariantMap> collections_; // "album/<id>", "playlist/<id>" -> listed item
    QHash<int,QString> requests_;                   // Engine token -> folder
    QHash<QString,QList<Loaded>> waiting_;
    QTimer changeTimer_;
    qulonglong version_=1;
    int offlineCount_=-1;
    struct Parked { QString id; Loaded done; qint64 since; };
    QList<Parked> parked_;  // loads held back until the account is signed in
    QTimer parkTimer_;
    qint64 started_=0;
    void resumeParked();
    QString lyricsTrack_;   // the song the published lyrics belong to
    QString lyricsAsked_;   // the song already requested, found or not
    int lyricsToken_=-1;
    bool lyricsFallback_=false;
};
