// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <QDBusAbstractAdaptor>
#include <QGuiApplication>
#include <QDBusObjectPath>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QCoreApplication>
#include "engine.h"

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes)
public:
    explicit MprisRoot(Engine *engine):QDBusAbstractAdaptor(engine),e(engine){}
    bool canQuit()const{return true;} bool canRaise()const{return true;} bool hasTrackList()const{return false;}
    QString identity()const{return QGuiApplication::applicationDisplayName();} QString desktopEntry()const{return "harbour-deejayfish";}
    QStringList supportedUriSchemes()const{return {};}
    QStringList supportedMimeTypes()const{return {};}
public slots:
    void Raise(){e->raiseWindow();} void Quit(){QCoreApplication::quit();}
private: Engine *e;
};
class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ rate)
    Q_PROPERTY(double MaximumRate READ rate)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPlay)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)
public:
    explicit MprisPlayer(Engine *engine):QDBusAbstractAdaptor(engine),e(engine){
        connect(e,&Engine::playbackChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::currentChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::queueChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::settingsChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::accountChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::castChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::libraryStateChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::artworkChanged,this,&MprisPlayer::publish);
        connect(e,&Engine::seeked,this,&MprisPlayer::Seeked);
    }
    QString playbackStatus()const{auto s=e->playbackStatus();return s=="Buffering"||s=="Error"?"Stopped":s;}
    QString loopStatus()const{return e->repeat()==2?"Track":e->repeat()==1?"Playlist":"None";}
    void setLoopStatus(const QString &s){e->setRepeat(s=="Track"?2:s=="Playlist"?1:0);}
    double rate()const{return 1.0;} void setRate(double){}
    bool shuffle()const{return e->shuffle();} void setShuffle(bool v){e->setShuffle(v);}
    double volume()const{return e->volume();} void setVolume(double v){e->setVolume(v);}
    qlonglong position()const{return qlonglong(e->position()*1000);}
    bool canGoNext()const{return e->canSkipNext();}
    bool canGoPrevious()const{return e->canSkipPrevious();}
    bool canPlay()const{return e->ready()&&!e->queue().isEmpty();}
    bool canSeek()const{return e->duration()>0&&e->playbackStatus()!="Stopped";}
    bool canControl()const{return true;}
    QDBusObjectPath trackPath()const{
        QString id=e->current().value("id").toString();
        if(id.isEmpty())return QDBusObjectPath("/org/mpris/MediaPlayer2/TrackList/NoTrack");
        return QDBusObjectPath("/org/opendeezer/track/t"+QString::fromLatin1(id.toUtf8().toHex()));
    }
    QVariantMap metadata()const{
        auto t=e->current();QVariantMap m;
        m.insert("mpris:trackid",QVariant::fromValue(trackPath()));
        if(t.isEmpty())return m;
        m.insert("xesam:title",t.value("name").toString());m.insert("xesam:artist",QStringList{t.value("artistLine").toString()});
        m.insert("xesam:album",t.value("albumName").toString());
        const qlonglong durationMs=t.value("durationMs").toLongLong();
        m.insert("mpris:length",qlonglong((!e->preview() && durationMs>0 ? durationMs : e->duration())*1000));
        const auto art=!e->offlineMode()&&e->connected()?t.value("artworkUrl").toString():e->artworkSource(t.value("artworkUrl").toString(),false);if(!art.isEmpty())m.insert("mpris:artUrl",art);
        int rating=e->favoriteState("track",t.value("id").toString());if(rating>=0)m.insert("xesam:userRating",double(rating));
        if(!lyrics.isEmpty()&&lyricsTrack==t.value("id").toString())m.insert("xesam:asText",lyrics);
        return m;
    }
    // Lyrics of one song (LRC or plain text) for players' remote displays.
    void setLyrics(const QString &trackId,const QString &text){lyricsTrack=trackId;lyrics=text;publish();}
public slots:
    void Next(){e->next();} void Previous(){e->previous();} void Pause(){e->pause();}
    void PlayPause(){e->togglePause();} void Stop(){e->stop();} void Play(){e->resume();}
    void Seek(qlonglong Offset){e->seek(e->position()+double(Offset)/1000);}
    void SetPosition(const QDBusObjectPath &TrackId,qlonglong Position){if(TrackId.path()==trackPath().path())e->seek(double(Position)/1000);}
    void OpenUri(const QString&){}
signals:
    void Seeked(qlonglong Position);
private slots:
    void publish(){
        QVariantMap props{{"PlaybackStatus",playbackStatus()},{"Volume",volume()},
            {"LoopStatus",loopStatus()},{"Shuffle",shuffle()},{"CanGoNext",canGoNext()},
            {"CanGoPrevious",canGoPrevious()},{"CanPlay",canPlay()},{"CanPause",canPlay()},{"CanSeek",canSeek()}};
        QVariantMap delta;for(auto i=props.cbegin();i!=props.cend();++i)if(last.value(i.key())!=i.value())delta.insert(i.key(),i.value());
        // QDBusObjectPath is a custom QVariant type on Qt 5.6. Comparing the
        // nested D-Bus metadata map directly can make every poll look changed.
        const QVariantMap wire=metadata();
        QVariantMap comparable=wire;
        comparable["mpris:trackid"]=trackPath().path();
        if(comparable!=lastMetadata){delta.insert("Metadata",wire);lastMetadata=comparable;}
        if(delta.isEmpty())return;
        last=props;
        auto msg=QDBusMessage::createSignal("/org/mpris/MediaPlayer2","org.freedesktop.DBus.Properties","PropertiesChanged");
        msg<<QString("org.mpris.MediaPlayer2.Player")<<delta<<QStringList();QDBusConnection::sessionBus().send(msg);
    }
private: Engine *e; QVariantMap last, lastMetadata; QString lyricsTrack, lyrics;
};
