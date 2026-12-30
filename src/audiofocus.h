// SPDX-License-Identifier: AGPL-3.0-only
#ifndef AUDIOFOCUS_H
#define AUDIOFOCUS_H

#include <QObject>
#include <QTimer>

class Engine;
struct resource_set_s;

// Takes the system's media playback resource while the built-in player has
// sound to play. Sailfish OS mutes a stream whose application does not hold
// it whenever another player does, and leaves that other player running:
// without this, starting a song while an audiobook or another music
// application is playing counts time in silence. Holding the resource pauses
// the other player, and losing it (a call, another player) pauses this one.
class AudioFocus : public QObject
{
    Q_OBJECT
public:
    explicit AudioFocus(Engine *engine, QObject *parent = nullptr);
    ~AudioFocus();

private slots:
    void update();
    void release();
    void changed(bool acquired);

private:
    static void granted(resource_set_s *set, quint32 resources, void *self);
    bool wanted() const;

    Engine *engine_;
    resource_set_s *resource_;
    QTimer releaseTimer_;
    bool requested_ = false;
    bool held_ = false;
};

#endif
