// Package intent owns the intent.jsonl schema and helpers. Test scripts
// use Emit to record "this is what I was trying to do" so the engine can
// compare against sim.jsonl (what sim actually did) and xboard.jsonl
// (what xboard observed / reported).
//
// The schema mirrors trace.Event from the simulator but with a stricter
// Kind vocabulary centred on test actions rather than protocol I/O.
package intent

import (
	"sync"
	"time"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// Kind enumerates the vocabulary of intent events. Keep in sync with the
// design document; the engine switches on these values to decide which
// invariants apply.
type Kind string

const (
	KindCaseStart  Kind = "case-start"
	KindSetValue   Kind = "set-value"
	KindFaultOn    Kind = "fault-on"
	KindFaultOff   Kind = "fault-off"
	KindExpect     Kind = "expect"
	KindCaseEnd    Kind = "case-end"
)

// Emitter wraps a model.Writer with a stable Src = intent tag. It is
// goroutine-safe via the underlying Writer mutex.
type Emitter struct {
	mu sync.Mutex
	w  *model.Writer
}

// NewEmitter returns an Emitter that appends to filename. Pass "" for
// no-op (useful in unit tests).
func NewEmitter(filename string) (*Emitter, error) {
	w, err := model.NewWriter(filename)
	if err != nil {
		return nil, err
	}
	return &Emitter{w: w}, nil
}

// Close releases the file handle.
func (e *Emitter) Close() error {
	if e == nil {
		return nil
	}
	return e.w.Close()
}

// Emit writes one intent record. Unspecified TS is auto-filled.
func (e *Emitter) Emit(kind Kind, rid string, value any, extra map[string]any) {
	if e == nil {
		return
	}
	e.mu.Lock()
	defer e.mu.Unlock()
	e.w.Emit(model.Event{
		TS:    float64(time.Now().UnixNano()) / float64(time.Second),
		Src:   model.SrcIntent,
		Event: string(kind),
		RID:   rid,
		Value: value,
		Extra: extra,
	})
}
