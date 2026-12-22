package audio

import (
	"sync"
	"time"
)

// Sailfish: release the OS audio output while nothing is playing.
//
// The engine starts the output device when the player is created and keeps it
// running for the life of the process; while paused or stopped the realtime
// callback only writes silence. On Sailfish OS that open, uncorked PulseAudio
// stream keeps the sink RUNNING, so module-suspend-on-idle never fires,
// PulseAudio keeps renewing its CPU keepalive with mce and the phone cannot
// reach deep sleep for as long as the application is open.
//
// The backend already knows how to stop and restart the device without losing
// playback state (output.suspend). This file drives it from the player state:
// the output is suspended once the player has been idle for sfIdleOutputDelay,
// and restored before any transition that needs sound (Play, Resume).
//
// A stopped device still owns a corked PulseAudio stream, and the backend
// cannot see that stream being reopened behind its back: after a car session
// ended, a paused player was found with its stream uncorked and the sink
// RUNNING for half an hour. So once the player has been idle for
// sfIdleReleaseDelay, or as soon as stopping the device fails, the stream is
// closed altogether. Play and Resume rebuild the device, as they already do
// after a device loss.

const (
	// sfIdleOutputDelay is how long the player must stay idle before the output
	// is released. It lets the silence that follows a pause flush through the
	// device buffer, and avoids stop/start churn on quick pause/resume and
	// between tracks.
	sfIdleOutputDelay = 5 * time.Second
	// sfIdleOutputPoll is the watcher period. It bounds how late the output is
	// released, never how fast it is restored (restoring is synchronous).
	sfIdleOutputPoll = time.Second
	// sfIdleReleaseDelay is how long the player must stay idle before the
	// stopped device is closed. Until then a resume only restarts it.
	sfIdleReleaseDelay = 20 * time.Second
)

// sfOutputReleaser is implemented by a backend that can close its OS stream
// and report deviceDown until setDevice opens a new one.
type sfOutputReleaser interface {
	sfRelease()
}

// sfIdleOutput is the idle-tracking state embedded in Player.
type sfIdleOutput struct {
	// mu serialises the watcher's "idle long enough -> suspend" decision with
	// sfWakeOutput, so a wake can never be overtaken by a suspend decided
	// before it.
	mu sync.Mutex
	// since is when the current idle period was first observed; zero while the
	// output is needed.
	since time.Time
	// A failed start can clear the backend's suspended flag while the device
	// remains stopped. Keep trying to rebuild until the backend succeeds.
	rebuildPending bool
}

// sfOutputNeeded reports whether the player is in a state that pulls, or is
// about to pull, PCM from the device.
func (p *Player) sfOutputNeeded() bool {
	s := p.State()
	return s == Playing || s == Loading
}

// sfIdleOutputTick is one watcher step. It suspends the output once the player
// has been idle for sfIdleOutputDelay. The suspend is repeated on every later
// idle tick: it is a no-op in the backend when already suspended, and it
// releases again a device that a switch or a loss recovery restarted meanwhile.
// After sfIdleReleaseDelay, or when the device cannot be stopped, the stream
// is closed, which is likewise repeated and a no-op once done.
func (p *Player) sfIdleOutputTick(now time.Time) {
	if p.out == nil {
		return
	}
	p.sfIdle.mu.Lock()
	defer p.sfIdle.mu.Unlock()
	if p.sfOutputNeeded() {
		p.sfIdle.since = time.Time{}
		return
	}
	if p.sfIdle.since.IsZero() {
		p.sfIdle.since = now
		return
	}
	idle := now.Sub(p.sfIdle.since)
	if idle < sfIdleOutputDelay {
		return
	}
	if err := p.out.suspend(true); err == nil && idle < sfIdleReleaseDelay {
		return
	}
	if releaser, ok := p.out.(sfOutputReleaser); ok {
		releaser.sfRelease()
	}
}

// sfWakeOutput restores the output before playback (re)starts. Callers invoke
// it before leaving an idle state; it also restarts the idle period, so the
// watcher cannot suspend during the short window before the state changes. If
// the suspended device cannot be restarted it is rebuilt, like the engine does
// after a device loss.
func (p *Player) sfWakeOutput() error {
	if p.out == nil {
		return nil
	}
	p.sfIdle.mu.Lock()
	defer p.sfIdle.mu.Unlock()
	p.sfIdle.since = time.Time{}
	if !p.sfIdle.rebuildPending && !p.out.deviceDown() {
		if err := p.out.suspend(false); err == nil {
			return nil
		}
	}
	err := p.out.setDevice(p.out.currentDevice())
	p.sfIdle.rebuildPending = err != nil
	return err
}

// sfWatchIdleOutput runs the watcher until the player is closed. It has its
// own goroutine, apart from manage(), because stopping a device can block
// while its buffer drains.
func (p *Player) sfWatchIdleOutput() {
	ticker := time.NewTicker(sfIdleOutputPoll)
	defer ticker.Stop()
	for {
		select {
		case <-p.stopMgr:
			return
		case now := <-ticker.C:
			p.sfIdleOutputTick(now)
		}
	}
}
