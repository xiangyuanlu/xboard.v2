// Package pointstore holds the simulator's "what value do I return for
// address X" answer table. It is fed from the .sim.json companion file that
// e2e/tools/pointtable2xlsx emits, and can be mutated at runtime by the HTTP
// control plane.
//
// Concurrency: Get is called on the hot read path, Set/Reload are control
// plane only. A sync.RWMutex suffices; map-of-atomics would be premature.
package pointstore

import (
	"encoding/json"
	"fmt"
	"os"
	"sort"
	"sync"
)

// Point is the in-memory representation of one simulated point. Jitter is a
// relative perturbation applied at read time (see Reader.Read). IsWrite is
// informational – protocol plugins use it to decide whether to accept a
// client-side write to this address.
type Point struct {
	ID           int     `json:"id"`
	StandardID   string  `json:"standardID,omitempty"`
	StandardName string  `json:"standardName,omitempty"`
	Address      string  `json:"address"`
	Value        any     `json:"value,omitempty"`
	Jitter       float64 `json:"jitter,omitempty"`
	IsWrite      bool    `json:"isWrite,omitempty"`
}

// Meta mirrors the non-point fields of sim.Doc; exposed so /v1/status can
// describe the currently-loaded point table.
type Meta struct {
	SchemaVersion string `json:"schemaVersion"`
	CaseID        string `json:"caseID"`
	BoardType     string `json:"boardType"`
	Protocol      string `json:"protocol"`
}

// Store is safe for concurrent use.
type Store struct {
	mu     sync.RWMutex
	meta   Meta
	points map[string]Point
}

// New returns an empty store. Plugins that don't use .sim.json (rare – only
// while authoring) can Set points programmatically.
func New() *Store {
	return &Store{points: map[string]Point{}}
}

// Load reads filename as sim.Doc and populates the store. On error the
// previous state is untouched.
func Load(filename string) (*Store, error) {
	s := New()
	if err := s.Reload(filename); err != nil {
		return nil, err
	}
	return s, nil
}

// Reload replaces the store contents with the contents of filename.
// Atomic: either the whole file loads or the store is left as-is.
func (s *Store) Reload(filename string) error {
	raw, err := os.ReadFile(filename)
	if err != nil {
		return fmt.Errorf("pointstore: read %s: %w", filename, err)
	}
	var doc struct {
		Meta
		Points []Point `json:"points"`
	}
	if err := json.Unmarshal(raw, &doc); err != nil {
		return fmt.Errorf("pointstore: parse %s: %w", filename, err)
	}
	next := make(map[string]Point, len(doc.Points))
	for _, p := range doc.Points {
		if p.Address == "" {
			continue
		}
		next[p.Address] = p
	}
	s.mu.Lock()
	s.meta = doc.Meta
	s.points = next
	s.mu.Unlock()
	return nil
}

// Get returns the point for addr and whether it exists.
func (s *Store) Get(addr string) (Point, bool) {
	s.mu.RLock()
	defer s.mu.RUnlock()
	p, ok := s.points[addr]
	return p, ok
}

// Set updates the value of addr. If addr is unknown the point is inserted
// with IsWrite=false (control plane writes can seed new points).
func (s *Store) Set(addr string, value any) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if existing, ok := s.points[addr]; ok {
		existing.Value = value
		s.points[addr] = existing
		return
	}
	s.points[addr] = Point{Address: addr, Value: value}
}

// Len returns the number of points currently held.
func (s *Store) Len() int {
	s.mu.RLock()
	defer s.mu.RUnlock()
	return len(s.points)
}

// Meta returns a copy of the store meta.
func (s *Store) Meta() Meta {
	s.mu.RLock()
	defer s.mu.RUnlock()
	return s.meta
}

// Snapshot returns all points sorted by address – handy for GET /v1/points
// and tests.
func (s *Store) Snapshot() []Point {
	s.mu.RLock()
	out := make([]Point, 0, len(s.points))
	for _, p := range s.points {
		out = append(out, p)
	}
	s.mu.RUnlock()
	sort.Slice(out, func(i, j int) bool { return out[i].Address < out[j].Address })
	return out
}

// Range iterates all points in address order. fn must not call back into the
// store under the same goroutine (would deadlock writes).
func (s *Store) Range(fn func(Point) bool) {
	for _, p := range s.Snapshot() {
		if !fn(p) {
			return
		}
	}
}
