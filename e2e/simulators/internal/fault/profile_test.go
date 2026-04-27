package fault

import (
	"context"
	"sync/atomic"
	"testing"
	"time"
)

func TestProfile_CleanByDefault(t *testing.T) {
	p := NewProfile()
	ctx, cancel := context.WithTimeout(context.Background(), 50*time.Millisecond)
	defer cancel()
	for i := 0; i < 100; i++ {
		if got := p.Guard(ctx); got != Proceed {
			t.Fatalf("iter %d: want Proceed, got %v", i, got)
		}
	}
}

func TestProfile_HangBlocksUntilCancel(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{Hang: true})
	ctx, cancel := context.WithCancel(context.Background())
	done := make(chan Decision, 1)
	go func() { done <- p.Guard(ctx) }()

	select {
	case d := <-done:
		t.Fatalf("Guard returned before cancel: %v", d)
	case <-time.After(20 * time.Millisecond):
	}

	cancel()
	select {
	case d := <-done:
		if d != Drop {
			t.Fatalf("after hang+cancel want Drop, got %v", d)
		}
	case <-time.After(500 * time.Millisecond):
		t.Fatal("Guard did not unblock after cancel")
	}
}

func TestProfile_ErrorRate100PctAlwaysException(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{ErrorRate: 10000}) // 100 %
	ctx := context.Background()
	for i := 0; i < 100; i++ {
		if got := p.Guard(ctx); got != Exception {
			t.Fatalf("iter %d: want Exception, got %v", i, got)
		}
	}
}

func TestProfile_MalformRateOverridesErrorRate(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{ErrorRate: 10000, MalformRate: 10000})
	ctx := context.Background()
	for i := 0; i < 100; i++ {
		if got := p.Guard(ctx); got != Malform {
			t.Fatalf("iter %d: want Malform (wins), got %v", i, got)
		}
	}
}

func TestProfile_ErrorRate30PctRoughlyMatches(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{ErrorRate: 30}) // 30 % via percent shorthand
	ctx := context.Background()

	hits := 0
	const n = 10000
	for i := 0; i < n; i++ {
		if p.Guard(ctx) == Exception {
			hits++
		}
	}
	pct := float64(hits) / float64(n)
	if pct < 0.27 || pct > 0.33 {
		t.Fatalf("error rate out of band: want ~0.30, got %.3f", pct)
	}
}

func TestProfile_DelayApproximate(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{DelayMS: 40, JitterMS: 10})
	ctx := context.Background()

	start := time.Now()
	_ = p.Guard(ctx)
	elapsed := time.Since(start)

	if elapsed < 35*time.Millisecond || elapsed > 60*time.Millisecond {
		t.Fatalf("delay out of band: want 35..60ms, got %v", elapsed)
	}
}

func TestProfile_CrashUsesInjectedExit(t *testing.T) {
	p := NewProfile()
	var code atomic.Int32
	code.Store(-1)
	p.SetExitFunc(func(c int) { code.Store(int32(c)) })
	p.Apply(Spec{CrashInMS: 10})

	time.Sleep(30 * time.Millisecond)
	_ = p.Guard(context.Background())

	if got := code.Load(); got != 1 {
		t.Fatalf("expected crash exit=1, got %d", got)
	}
}

func TestProfile_SnapshotAfterApply(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{DelayMS: 100, JitterMS: 20, ErrorRate: 30, MalformRate: 10, Hang: true})
	s := p.Snapshot()
	if s.DelayMS != 100 || s.JitterMS != 20 || !s.Hang {
		t.Fatalf("snapshot mismatch: %+v", s)
	}
	if s.ErrorRate != 3000 || s.MalformRate != 1000 {
		t.Fatalf("basis-point conversion failed: %+v", s)
	}
}

func TestProfile_ApplyEmptyReverts(t *testing.T) {
	p := NewProfile()
	p.Apply(Spec{DelayMS: 200, Hang: true, ErrorRate: 50})
	p.Apply(Spec{})
	s := p.Snapshot()
	if s != (Spec{}) {
		t.Fatalf("expected clean spec, got %+v", s)
	}
}
