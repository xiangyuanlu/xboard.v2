// Package fault exposes a runtime-mutable FaultProfile every protocol plugin
// consults before emitting a response. It is intentionally lock-free so hot
// paths (Modbus read at 10 kHz, SNMP bulk walk) pay only an atomic load.
package fault

import (
	"math/rand"
	"sync"
	"sync/atomic"
	"time"
)

// Profile is the shared knob set. Zero value means "clean, no fault".
//
//	delayMS + jitterMS apply a uniformly distributed sleep
//	errorRate/malformRate are basis points (0..10000)
//	hang short-circuits the response (connection stays alive, no reply)
//	crashAt schedules os.Exit(1) via the crash goroutine started by Arm
type Profile struct {
	delayMS     atomic.Int64
	jitterMS    atomic.Int64
	errorRate   atomic.Uint64
	malformRate atomic.Uint64
	hang        atomic.Bool
	// crashAt stores a UnixNano deadline; 0 means disabled.
	crashAt atomic.Int64

	// rng has its own mutex. Using math/rand here is fine: security is not
	// a concern, reproducibility with a Seed knob would be nice-to-have but
	// YAGNI for now.
	rngMu sync.Mutex
	rng   *rand.Rand

	// exit is pluggable so tests don't actually kill the process.
	exit atomic.Pointer[func(int)]
}

// NewProfile returns a zero-state profile seeded with time.Now.
func NewProfile() *Profile {
	p := &Profile{
		rng: rand.New(rand.NewSource(time.Now().UnixNano())),
	}
	return p
}

// Spec is the external JSON shape accepted by the HTTP control plane.
type Spec struct {
	DelayMS     int64 `json:"delay_ms"`
	JitterMS    int64 `json:"jitter_ms"`
	ErrorRate   int   `json:"error_rate"`   // basis points 0..10000 OR float 0..1 (best-effort)
	MalformRate int   `json:"malform_rate"` // basis points 0..10000
	Hang        bool  `json:"hang"`
	CrashInMS   int64 `json:"crash_in_ms"` // 0 = no crash; >0 = schedule crash
}

// Apply overwrites the profile with spec. Passing Spec{} is the canonical
// way to revert to "clean".
func (p *Profile) Apply(s Spec) {
	p.delayMS.Store(s.DelayMS)
	p.jitterMS.Store(s.JitterMS)
	p.errorRate.Store(toBasisPoints(s.ErrorRate))
	p.malformRate.Store(toBasisPoints(s.MalformRate))
	p.hang.Store(s.Hang)
	if s.CrashInMS > 0 {
		p.crashAt.Store(time.Now().Add(time.Duration(s.CrashInMS) * time.Millisecond).UnixNano())
	} else {
		p.crashAt.Store(0)
	}
}

// Snapshot returns the current spec for GET /v1/status.
func (p *Profile) Snapshot() Spec {
	s := Spec{
		DelayMS:     p.delayMS.Load(),
		JitterMS:    p.jitterMS.Load(),
		ErrorRate:   int(p.errorRate.Load()),
		MalformRate: int(p.malformRate.Load()),
		Hang:        p.hang.Load(),
	}
	if at := p.crashAt.Load(); at > 0 {
		s.CrashInMS = (at - time.Now().UnixNano()) / int64(time.Millisecond)
	}
	return s
}

// SetExitFunc injects a custom exit (tests use this to capture crash without
// killing go test).
func (p *Profile) SetExitFunc(fn func(int)) {
	p.exit.Store(&fn)
}

// toBasisPoints accepts either integer basis points (0..10000) OR a float
// percentage expressed as int*100 (30 -> 3000 bp); callers that want fine
// control should pass basis points directly. To keep the spec simple we
// treat any value <= 100 as "percent" and multiply by 100, anything higher
// as basis points. This matches the human-friendly form
// inject-fault --error-rate 30 (= 30 %).
func toBasisPoints(v int) uint64 {
	switch {
	case v < 0:
		return 0
	case v <= 100:
		return uint64(v) * 100
	case v > 10000:
		return 10000
	default:
		return uint64(v)
	}
}
