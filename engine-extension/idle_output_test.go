package audio

import (
	"errors"
	"testing"
	"time"
)

// sfIdleFakeOutput records suspend/restore requests like a real backend would
// apply them.
type sfIdleFakeOutput struct {
	mockOutput
	suspended  bool
	suspends   int
	resumes    int
	rebuilds   int
	resumeErr  error
	rebuildErr error
	suspendErr error
	released   bool
	releases   int
}

func (o *sfIdleFakeOutput) sfRelease() {
	if !o.released {
		o.released = true
		o.suspended = false
		o.releases++
	}
}

func (o *sfIdleFakeOutput) deviceDown() bool { return o.released }

func (o *sfIdleFakeOutput) suspend(on bool) error {
	if o.released {
		return nil // no device
	}
	if on && o.suspendErr != nil {
		return o.suspendErr
	}
	if on {
		if !o.suspended {
			o.suspended = true
			o.suspends++
		}
		return nil
	}
	if !o.suspended {
		return nil
	}
	o.suspended = false
	o.resumes++
	return o.resumeErr
}

func (o *sfIdleFakeOutput) setDevice(string) error {
	o.rebuilds++
	if o.rebuildErr == nil {
		o.released = false
	}
	return o.rebuildErr
}

func sfIdlePlayer(out output, state State) *Player {
	p := &Player{out: out, stopMgr: make(chan struct{})}
	p.state.Store(int32(state))
	p.lastErr.Store("")
	return p
}

func TestSFIdleOutputSuspendsAfterDelay(t *testing.T) {
	for _, state := range []State{Stopped, Paused, Errored} {
		out := &sfIdleFakeOutput{}
		p := sfIdlePlayer(out, state)
		t0 := time.Unix(1000, 0)
		p.sfIdleOutputTick(t0)
		p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay - time.Millisecond))
		if out.suspended {
			t.Fatalf("state %v: output released before the idle delay", state)
		}
		p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay))
		if !out.suspended || out.suspends != 1 {
			t.Fatalf("state %v: output not released after the idle delay", state)
		}
	}
}

func TestSFIdleOutputStaysOpenWhileNeeded(t *testing.T) {
	for _, state := range []State{Playing, Loading} {
		out := &sfIdleFakeOutput{}
		p := sfIdlePlayer(out, state)
		t0 := time.Unix(1000, 0)
		for i := 0; i < 20; i++ {
			p.sfIdleOutputTick(t0.Add(time.Duration(i) * sfIdleOutputDelay))
		}
		if out.suspended {
			t.Fatalf("state %v: output released while it is needed", state)
		}
	}
}

func TestSFIdleOutputActivityRestartsDelay(t *testing.T) {
	out := &sfIdleFakeOutput{}
	p := sfIdlePlayer(out, Paused)
	t0 := time.Unix(1000, 0)
	p.sfIdleOutputTick(t0)
	p.state.Store(int32(Playing))
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay - time.Second))
	p.state.Store(int32(Paused))
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay))
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay + time.Second))
	if out.suspended {
		t.Fatal("idle delay was not restarted by playback")
	}
	p.sfIdleOutputTick(t0.Add(2 * sfIdleOutputDelay))
	if !out.suspended {
		t.Fatal("output not released after a full idle delay")
	}
}

func TestSFIdleOutputResumeRestoresOutput(t *testing.T) {
	out := &sfIdleFakeOutput{}
	p := sfIdlePlayer(out, Paused)
	t0 := time.Unix(1000, 0)
	p.sfIdleOutputTick(t0)
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay))
	if !out.suspended {
		t.Fatal("output not released while paused")
	}
	p.Resume()
	if out.suspended || out.resumes != 1 || p.State() != Playing {
		t.Fatalf("resume did not restore the output: suspended=%v resumes=%d state=%v", out.suspended, out.resumes, p.State())
	}
	// A watcher step that lands right after the wake must not release it again.
	p.state.Store(int32(Paused))
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay + time.Second))
	if out.suspended {
		t.Fatal("wake did not restart the idle delay")
	}
}

func TestSFIdleOutputReleasesRestartedDevice(t *testing.T) {
	out := &sfIdleFakeOutput{}
	p := sfIdlePlayer(out, Stopped)
	t0 := time.Unix(1000, 0)
	p.sfIdleOutputTick(t0)
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay))
	// A device switch or loss recovery starts a fresh, running device.
	out.suspended = false
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay + time.Second))
	if !out.suspended || out.suspends != 2 {
		t.Fatal("restarted device was left running while idle")
	}
}

func TestSFIdleOutputClosesStreamAfterLongIdle(t *testing.T) {
	out := &sfIdleFakeOutput{}
	p := sfIdlePlayer(out, Paused)
	t0 := time.Unix(1000, 0)
	p.sfIdleOutputTick(t0)
	p.sfIdleOutputTick(t0.Add(sfIdleReleaseDelay - time.Second))
	if !out.suspended || out.released {
		t.Fatal("a short pause must only stop the device")
	}
	p.sfIdleOutputTick(t0.Add(sfIdleReleaseDelay))
	p.sfIdleOutputTick(t0.Add(sfIdleReleaseDelay + time.Second))
	if !out.released || out.releases != 1 {
		t.Fatalf("stream left open while idle: released=%v releases=%d", out.released, out.releases)
	}
	// A device switch while idle opens a running device: close it again.
	out.released = false
	p.sfIdleOutputTick(t0.Add(sfIdleReleaseDelay + 2*time.Second))
	if !out.released || out.releases != 2 {
		t.Fatal("reopened device was left running while idle")
	}
	if err := p.sfWakeOutput(); err != nil || out.released || out.rebuilds != 1 {
		t.Fatalf("wake did not rebuild the closed device: err=%v released=%v rebuilds=%d", err, out.released, out.rebuilds)
	}
}

func TestSFIdleOutputClosesStreamWhenStopFails(t *testing.T) {
	out := &sfIdleFakeOutput{suspendErr: errors.New("stop failed")}
	p := sfIdlePlayer(out, Paused)
	t0 := time.Unix(1000, 0)
	p.sfIdleOutputTick(t0)
	p.sfIdleOutputTick(t0.Add(sfIdleOutputDelay))
	if !out.released {
		t.Fatal("a device that cannot be stopped must be closed")
	}
}

func TestSFIdleOutputWakeFailureRebuildsDevice(t *testing.T) {
	out := &sfIdleFakeOutput{suspended: true, resumeErr: errors.New("start failed")}
	p := sfIdlePlayer(out, Paused)
	p.Resume()
	if out.rebuilds != 1 || p.State() != Playing {
		t.Fatalf("failed restart was not recovered: rebuilds=%d state=%v", out.rebuilds, p.State())
	}

	out = &sfIdleFakeOutput{suspended: true, resumeErr: errors.New("start failed"), rebuildErr: errors.New("no device")}
	p = sfIdlePlayer(out, Paused)
	p.Resume()
	if p.State() != Errored || p.LastError() != "no device" {
		t.Fatalf("unrecoverable output not surfaced: state=%v err=%q", p.State(), p.LastError())
	}
}

func TestSFIdleOutputRetriesFailedRebuild(t *testing.T) {
	out := &sfIdleFakeOutput{
		suspended:  true,
		resumeErr:  errors.New("start failed"),
		rebuildErr: errors.New("audio device unavailable"),
	}
	p := sfIdlePlayer(out, Paused)

	p.Resume()
	if p.State() != Errored || out.resumes != 1 || out.rebuilds != 1 {
		t.Fatalf("first resume: state=%v starts=%d rebuilds=%d", p.State(), out.resumes, out.rebuilds)
	}

	// The backend cleared its suspended flag before the failed start. A second
	// resume must retry the rebuild even though another start would be a no-op.
	p.Resume()
	if p.State() != Errored || out.rebuilds != 2 {
		t.Fatalf("resume with device unavailable: state=%v rebuilds=%d", p.State(), out.rebuilds)
	}

	out.rebuildErr = nil
	p.Resume()
	if p.State() != Playing || out.rebuilds != 3 {
		t.Fatalf("resume after device returned: state=%v rebuilds=%d", p.State(), out.rebuilds)
	}

	p.Pause()
	p.Resume()
	if p.State() != Playing || out.rebuilds != 3 {
		t.Fatalf("resume after recovery: state=%v rebuilds=%d", p.State(), out.rebuilds)
	}
}

func TestSFIdleOutputToleratesMissingOutput(t *testing.T) {
	p := &Player{}
	p.sfIdleOutputTick(time.Unix(1000, 0))
	if err := p.sfWakeOutput(); err != nil {
		t.Fatal(err)
	}
}
