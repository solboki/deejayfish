// SPDX-License-Identifier: AGPL-3.0-only
#include "audiofocus.h"
#include "engine.h"

#include <resource.h>
#include <unistd.h>

namespace {
// A track change goes through a short stop; keep the resource across it.
const int ReleaseDelayMs = 2000;
}

AudioFocus::AudioFocus(Engine *engine, QObject *parent)
    : QObject(parent), engine_(engine),
      // Without RESOURCE_ALWAYS_REPLY the resource manager grants the request
      // but never says when another player takes the resource over.
      resource_(resource_set_create("player", RESOURCE_AUDIO_PLAYBACK, 0, RESOURCE_ALWAYS_REPLY,
                                    &AudioFocus::granted, this))
{
    if (resource_)
        resource_set_configure_audio(resource_, "player", getpid(), "*");
    releaseTimer_.setSingleShot(true);
    releaseTimer_.setInterval(ReleaseDelayMs);
    connect(&releaseTimer_, &QTimer::timeout, this, &AudioFocus::release);
    connect(engine_, &Engine::playbackChanged, this, &AudioFocus::update);
    connect(engine_, &Engine::castChanged, this, &AudioFocus::update);
    update();
}

AudioFocus::~AudioFocus()
{
    if (!resource_)
        return;
    if (requested_)
        resource_set_release(resource_);
    resource_set_destroy(resource_);
}

// Sound from this process's own stream: not a cast to another device, and not
// live radio, whose Qt Multimedia player takes the resource by itself.
bool AudioFocus::wanted() const
{
    const QString status = engine_->playbackStatus();
    return (status == QLatin1String("Playing") || status == QLatin1String("Buffering"))
        && !engine_->casting() && !engine_->liveRadio();
}

void AudioFocus::update()
{
    if (!resource_)
        return;
    if (!wanted()) {
        if (requested_ && !releaseTimer_.isActive())
            releaseTimer_.start();
        return;
    }
    releaseTimer_.stop();
    if (!requested_) {
        requested_ = true;
        resource_set_acquire(resource_);
    }
}

void AudioFocus::release()
{
    if (!requested_)
        return;
    requested_ = false;
    held_ = false;
    resource_set_release(resource_);
}

void AudioFocus::granted(resource_set_s *, quint32 resources, void *self)
{
    const bool acquired = resources & RESOURCE_AUDIO_PLAYBACK;
    // Leave the library's callback before acting on it.
    QMetaObject::invokeMethod(static_cast<AudioFocus *>(self), "changed",
                              Qt::QueuedConnection, Q_ARG(bool, acquired));
}

void AudioFocus::changed(bool acquired)
{
    if (acquired) {
        held_ = requested_;
        return;
    }
    // Only a resource that was granted and then taken away is a reason to
    // pause; a request that is still waiting leaves playback as it is.
    const bool lost = held_ && requested_;
    held_ = false;
    if (!lost)
        return;
    // Drop the request too, or the system would hand the resource back when
    // the other application is done and cut that application's successor.
    releaseTimer_.stop();
    release();
    if (wanted())
        engine_->pause();
}
