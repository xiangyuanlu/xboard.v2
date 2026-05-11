package model

import (
	"bufio"
	"bytes"
	"encoding/json"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"sync"
	"time"
)

// Writer is the shared append-only JSONL sink used by all four collectors.
// Zero value is a no-op; open with NewWriter.
type Writer struct {
	mu      sync.Mutex
	w       io.Writer
	closer  io.Closer
}

// NewWriter opens filename for append, creating parent directories as
// needed. Passing "" returns a no-op writer.
func NewWriter(filename string) (*Writer, error) {
	if filename == "" {
		return &Writer{}, nil
	}
	if err := os.MkdirAll(filepath.Dir(filename), 0o755); err != nil {
		return nil, fmt.Errorf("writer: mkdir: %w", err)
	}
	f, err := os.OpenFile(filename, os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o644)
	if err != nil {
		return nil, fmt.Errorf("writer: open %s: %w", filename, err)
	}
	return &Writer{w: f, closer: f}, nil
}

// Close releases the underlying handle. Safe on zero-value.
func (w *Writer) Close() error {
	if w == nil || w.closer == nil {
		return nil
	}
	w.mu.Lock()
	defer w.mu.Unlock()
	err := w.closer.Close()
	w.closer = nil
	w.w = nil
	return err
}

// Emit serialises ev and writes one JSONL line. TS is auto-filled if zero
// so collectors can pass ev{Src,RID,Value,...} and let the writer stamp it.
// Errors are silent — losing a single trace line must never crash the
// collector in the middle of a test run.
func (w *Writer) Emit(ev Event) {
	if w == nil || w.w == nil {
		return
	}
	if ev.TS == 0 {
		ev.TS = float64(time.Now().UnixNano()) / float64(time.Second)
	}
	raw, err := json.Marshal(ev)
	if err != nil {
		return
	}
	raw = append(raw, '\n')
	w.mu.Lock()
	_, _ = w.w.Write(raw)
	w.mu.Unlock()
}

// ReadJSONL streams ev from filename, returning the aggregated slice. Empty
// lines and lines with a leading "#" are skipped (so tests can embed
// comments). Only used for medium-sized traces: CI runs stay well under
// 100k records, nightly peaks around a few million — both fit in RAM.
func ReadJSONL(filename string) ([]Event, error) {
	f, err := os.Open(filename)
	if err != nil {
		return nil, fmt.Errorf("read %s: %w", filename, err)
	}
	defer f.Close()

	var out []Event
	scanner := bufio.NewScanner(f)
	// JSON lines from simctl can be large (Universe responses include
	// nested payloads). Bump buffer to 1 MiB up front; scanner auto-grows
	// but only up to MaxTokenSize without our hint.
	scanner.Buffer(make([]byte, 0, 1<<20), 1<<20)

	for scanner.Scan() {
		line := scanner.Bytes()
		trim := bytes.TrimSpace(line)
		if len(trim) == 0 || trim[0] == '#' {
			continue
		}
		ev, err := DecodeEvent(trim)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", filename, err)
		}
		out = append(out, ev)
	}
	if err := scanner.Err(); err != nil {
		return nil, fmt.Errorf("%s: %w", filename, err)
	}
	return out, nil
}
