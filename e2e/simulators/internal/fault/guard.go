package fault

import (
	"context"
	"time"
)

// Decision tells the caller how to answer the current request.
type Decision int

const (
	// Proceed means "emit a normal reply". delay was already applied by Guard
	// if configured.
	Proceed Decision = iota
	// Drop means "do not reply at all" (models hang: connection stays open,
	// peer times out).
	Drop
	// Malform means "reply, but with a corrupted frame". Each protocol
	// plugin decides what "malformed" means for its wire format.
	Malform
	// Exception means "reply, but report a protocol-level error" (Modbus
	// exception code, SNMP NoSuchObject, LECS RTN != 0, ...). Plugins pick
	// a concrete error.
	Exception
)

// Guard applies the current profile. The common flow is:
//
//	d := profile.Guard(ctx)
//	switch d {
//	case fault.Drop: return
//	case fault.Malform: return emitMalformed()
//	case fault.Exception: return emitException()
//	}
//	... emit normal reply ...
//
// Ordering matters: hang wins over everything, then malform, then exception,
// then delay applies to all survivors.
func (p *Profile) Guard(ctx context.Context) Decision {
	if p.hang.Load() {
		select {
		case <-ctx.Done():
		case <-time.After(365 * 24 * time.Hour):
		}
		return Drop
	}

	var decision = Proceed
	if bp := p.malformRate.Load(); bp > 0 && p.roll(bp) {
		decision = Malform
	} else if bp := p.errorRate.Load(); bp > 0 && p.roll(bp) {
		decision = Exception
	}

	if d := p.delay(); d > 0 {
		select {
		case <-ctx.Done():
			return Drop
		case <-time.After(d):
		}
	}

	if at := p.crashAt.Load(); at > 0 && time.Now().UnixNano() >= at {
		fn := p.exit.Load()
		if fn != nil {
			(*fn)(1)
		} else {
			defaultExit(1)
		}
	}

	return decision
}

func (p *Profile) roll(bp uint64) bool {
	p.rngMu.Lock()
	defer p.rngMu.Unlock()
	return uint64(p.rng.Intn(10000)) < bp
}

func (p *Profile) delay() time.Duration {
	base := p.delayMS.Load()
	jitter := p.jitterMS.Load()
	if base == 0 && jitter == 0 {
		return 0
	}
	ms := base
	if jitter > 0 {
		p.rngMu.Lock()
		ms += p.rng.Int63n(jitter + 1)
		p.rngMu.Unlock()
	}
	if ms <= 0 {
		return 0
	}
	return time.Duration(ms) * time.Millisecond
}
