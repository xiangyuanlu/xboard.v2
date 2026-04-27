// Package control implements the simulator's HTTP control plane. Every
// simctl process exposes the same baseline REST surface so run.sh / CI can
// talk to any protocol uniformly:
//
//	GET  /v1/health               liveness
//	GET  /v1/status               fault profile + point count + uptime
//	POST /v1/inject               overwrite fault profile
//	POST /v1/inject/revert        clear fault profile
//	GET  /v1/points               snapshot all points
//	GET  /v1/points/{addr}        snapshot one point
//	PUT  /v1/points/{addr}        overwrite point value
//	POST /v1/points/reload        re-read sim.json
//	POST /v1/shutdown             graceful stop
//
// Plugins may mount additional endpoints (e.g. /v1/snmp/trap) via Mount.
package control

import (
	"context"
	"encoding/json"
	"errors"
	"net/http"
	"sync"
	"time"

	"github.com/go-chi/chi/v5"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// Options groups the few knobs that do not belong to the Plugin Runtime.
type Options struct {
	PluginName string
	// Shutdown is invoked by POST /v1/shutdown. Return a non-nil cancel to
	// trigger graceful termination of the main context.
	Shutdown func()
	// Trace is the sim-side JSONL sink. nil is fine – Emit is a no-op on
	// the zero-value writer.
	Trace *trace.Writer
}

// PointSyncFunc lets protocol plugins mirror pointstore changes into their
// own transport-specific runtime state after PUT / reload.
type PointSyncFunc func() error

// Server wraps chi.Router so plugins can add their own routes.
type Server struct {
	Router     *chi.Mux
	Points     *pointstore.Store
	Fault      *fault.Profile
	Opts       Options
	simJSON    string
	startedAt  time.Time
	httpServer *http.Server
	mu         sync.RWMutex
	ready      bool
	pointSync  PointSyncFunc
}

// New builds a Server with all baseline routes mounted. simJSONPath is kept
// so POST /v1/points/reload can re-read the file.
func New(store *pointstore.Store, fp *fault.Profile, simJSONPath string, opts Options) *Server {
	s := &Server{
		Router:    chi.NewRouter(),
		Points:    store,
		Fault:     fp,
		Opts:      opts,
		simJSON:   simJSONPath,
		startedAt: time.Now(),
	}
	s.mountBaseline()
	return s
}

// Mount lets a plugin add protocol-specific routes (SNMP trap trigger, Modbus
// slaveID switch, ...) without touching the baseline set.
func (s *Server) Mount(pattern string, h http.Handler) {
	s.Router.Mount(pattern, h)
}

// MarkProtocolReady flips /v1/health into success. Plugins should call this
// only after their protocol listener is genuinely ready to accept traffic.
func (s *Server) MarkProtocolReady() {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.ready = true
}

// MarkProtocolNotReady flips /v1/health back to 503.
func (s *Server) MarkProtocolNotReady() {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.ready = false
}

// ProtocolReady reports whether the protocol-facing listener is ready.
func (s *Server) ProtocolReady() bool {
	s.mu.RLock()
	defer s.mu.RUnlock()
	return s.ready
}

// SetPointSyncer registers a callback that runs after pointstore writes or
// reloads so protocol plugins can refresh transport-side caches.
func (s *Server) SetPointSyncer(fn PointSyncFunc) {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.pointSync = fn
}

func (s *Server) syncPoints() error {
	s.mu.RLock()
	fn := s.pointSync
	s.mu.RUnlock()
	if fn == nil {
		return nil
	}
	return fn()
}

// Serve starts the HTTP listener and blocks until ctx is cancelled. It uses
// an http.Server with short timeouts so the control plane never becomes a
// source of resource leaks during long test runs.
func (s *Server) Serve(ctx context.Context, addr string) error {
	s.httpServer = &http.Server{
		Addr:              addr,
		Handler:           s.Router,
		ReadHeaderTimeout: 5 * time.Second,
		WriteTimeout:      10 * time.Second,
		IdleTimeout:       60 * time.Second,
	}
	errCh := make(chan error, 1)
	go func() {
		err := s.httpServer.ListenAndServe()
		if errors.Is(err, http.ErrServerClosed) {
			err = nil
		}
		errCh <- err
	}()

	select {
	case <-ctx.Done():
		shutdownCtx, cancel := context.WithTimeout(context.Background(), 2*time.Second)
		defer cancel()
		_ = s.httpServer.Shutdown(shutdownCtx)
		return <-errCh
	case err := <-errCh:
		return err
	}
}

// writeJSON is the single place we convert Go values to the wire. All
// handlers route through it so the Content-Type is never forgotten.
func writeJSON(w http.ResponseWriter, status int, body any) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(body)
}

// readJSON is the symmetric helper. It returns 400 and writes an error body
// automatically on parse failure so handlers can stay tiny.
func readJSON(w http.ResponseWriter, r *http.Request, dst any) bool {
	dec := json.NewDecoder(r.Body)
	dec.DisallowUnknownFields()
	if err := dec.Decode(dst); err != nil {
		writeJSON(w, http.StatusBadRequest, map[string]string{"error": err.Error()})
		return false
	}
	return true
}
