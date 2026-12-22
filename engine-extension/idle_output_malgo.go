//go:build !darwin

package audio

// sfRelease closes the current device and its OS stream. The output then
// reports deviceDown, and the next setDevice opens a fresh device; nothing is
// left for the audio server to keep running or reopen meanwhile.
func (o *malgoOutput) sfRelease() {
	o.mu.Lock()
	defer o.mu.Unlock()
	if o.cur == nil || o.closed {
		return
	}
	o.cur.intentional.Store(true) // our teardown, not a device loss
	o.cur.dev.Uninit()
	o.cur = nil
	o.suspended = false
}
