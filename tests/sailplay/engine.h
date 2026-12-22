// SPDX-License-Identifier: AGPL-3.0-only
// Test double for src/engine.h: only what src/sailplaybridge.cpp uses, with
// the same signatures. It records playback requests and answers library
// requests from canned results.
#pragma once
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class Engine : public QObject {
    Q_OBJECT
public:
    explicit Engine(QObject *parent=nullptr):QObject(parent){}
    // canned state
    QHash<QString,QVariantMap> results; // "kind" or "kind:argument" -> reply
    QVariantList offlineTracks, radios, queueRows;
    QVariantMap currentTrack;
    QString status="Stopped";
    bool isConnected=true, isPremium=true, isCasting=false, isOffline=false, isLinked=false, isConnecting=false, hasSession=false;
    int index=-1;
    // recorded calls
    QStringList calls;
    QVariantList played;
    int playedIndex=-1;
    bool playedFlow=false;

    int offlineCount() const { return offlineTracks.size(); }
    QVariantList offline() const { return offlineTracks; }
    QVariantList favoriteRadios() const { return radios; }
    QVariantMap current() const { return currentTrack; }
    QString playbackStatus() const { return status; }
    QVariantList queue() const { return queueRows; }
    int queueIndex() const { return index; }
    bool connected() const { return isConnected; }
    bool offlineMode() const { return isOffline; }
    bool connecting() const { return isConnecting; }
    bool savedSession() const { return hasSession; }
    bool ready() const { return true; }
    bool premium() const { return isPremium; }
    bool casting() const { return isCasting; }
    bool linkedProfile() const { return isLinked; }
    QString artworkSource(const QString &url,bool networkAllowed) const { return networkAllowed?url:QString(); }
    int request(const QString &kind,const QString &arg=QString()) {
        const int token=++token_;
        const QString key=arg.isEmpty()?kind:kind+":"+arg;
        calls.append("request "+key);
        const QVariantMap reply=results.value(key,QVariantMap{{"error","Service request failed"}});
        QTimer::singleShot(0,this,[this,token,reply]{emit response(token,reply);});
        return token;
    }
    int requestLibrary(const QString &kind,bool=false) { return request(kind); }
    void playList(const QVariantList &tracks,int i=0,bool flow=false) { calls.append("playList");played=tracks;playedIndex=i;playedFlow=flow; }
    void playOffline(const QVariantList &tracks,int i) { calls.append("playOffline");played=tracks;playedIndex=i; }
    void playRadio(const QVariantMap &station) { calls.append("playRadio "+station.value("id").toString()); }
    void playIndex(int i) { calls.append("playIndex "+QString::number(i)); }
signals:
    void response(int token,const QVariantMap &result);
    void libraryChanged(); void libraryStateChanged(); void accountChanged(); void radiosChanged();
    void offlineChanged(); void currentChanged(); void playbackChanged();
private:
    int token_=0;
};
