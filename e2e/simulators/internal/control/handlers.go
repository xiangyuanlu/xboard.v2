package control

import (
	"net/http"
	"time"

	"github.com/go-chi/chi/v5"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

func (s *Server) mountBaseline() {
	s.Router.Get("/v1/health", s.handleHealth)
	s.Router.Get("/v1/status", s.handleStatus)
	s.Router.Post("/v1/inject", s.handleInject)
	s.Router.Post("/v1/inject/revert", s.handleRevert)
	s.Router.Get("/v1/points", s.handleListPoints)
	s.Router.Post("/v1/points/reload", s.handleReload)
	// Wildcard routes must be registered last; addresses may contain '/'
	// (e.g. Modbus "0x03/40001", LECS "0x40/0x41/BAT_VOLT").
	s.Router.Get("/v1/points/*", s.handleGetPoint)
	s.Router.Put("/v1/points/*", s.handlePutPoint)
	s.Router.Post("/v1/shutdown", s.handleShutdown)
}

func (s *Server) handleHealth(w http.ResponseWriter, r *http.Request) {
	if !s.ProtocolReady() {
		writeJSON(w, http.StatusServiceUnavailable, map[string]any{
			"ok":     false,
			"plugin": s.Opts.PluginName,
			"ready":  false,
		})
		return
	}
	writeJSON(w, http.StatusOK, map[string]any{
		"ok":     true,
		"plugin": s.Opts.PluginName,
		"ready":  true,
	})
}

type statusResponse struct {
	Plugin     string      `json:"plugin"`
	Ready      bool        `json:"ready"`
	UptimeMS   int64       `json:"uptime_ms"`
	PointCount int         `json:"point_count"`
	Meta       interface{} `json:"meta"`
	Fault      fault.Spec  `json:"fault"`
	SimJSON    string      `json:"sim_json,omitempty"`
}

func (s *Server) handleStatus(w http.ResponseWriter, r *http.Request) {
	writeJSON(w, http.StatusOK, statusResponse{
		Plugin:     s.Opts.PluginName,
		Ready:      s.ProtocolReady(),
		UptimeMS:   time.Since(s.startedAt).Milliseconds(),
		PointCount: s.Points.Len(),
		Meta:       s.Points.Meta(),
		Fault:      s.Fault.Snapshot(),
		SimJSON:    s.simJSON,
	})
}

func (s *Server) handleInject(w http.ResponseWriter, r *http.Request) {
	var spec fault.Spec
	if !readJSON(w, r, &spec) {
		return
	}
	s.Fault.Apply(spec)
	applied := s.Fault.Snapshot()
	s.Opts.Trace.Emit(trace.Event{
		Event: trace.KindFaultInjected,
		Proto: s.Opts.PluginName,
		FaultProfile: map[string]any{
			"delayMs":     applied.DelayMS,
			"jitterMs":    applied.JitterMS,
			"errorRate":   applied.ErrorRate,
			"malformRate": applied.MalformRate,
			"hang":        applied.Hang,
			"crashInMs":   applied.CrashInMS,
		},
	})
	writeJSON(w, http.StatusOK, map[string]any{"applied": applied})
}

func (s *Server) handleRevert(w http.ResponseWriter, r *http.Request) {
	s.Fault.Apply(fault.Spec{})
	s.Opts.Trace.Emit(trace.Event{
		Event:        trace.KindFaultInjected,
		Proto:        s.Opts.PluginName,
		Reason:       "revert",
		FaultProfile: map[string]any{},
	})
	writeJSON(w, http.StatusOK, map[string]any{"reverted": true})
}

func (s *Server) handleListPoints(w http.ResponseWriter, r *http.Request) {
	writeJSON(w, http.StatusOK, map[string]any{"points": s.Points.Snapshot()})
}

func (s *Server) handleGetPoint(w http.ResponseWriter, r *http.Request) {
	addr := chi.URLParam(r, "*")
	p, ok := s.Points.Get(addr)
	if !ok {
		writeJSON(w, http.StatusNotFound, map[string]string{"error": "no such address"})
		return
	}
	writeJSON(w, http.StatusOK, p)
}

type putPointReq struct {
	Value any `json:"value"`
}

func (s *Server) handlePutPoint(w http.ResponseWriter, r *http.Request) {
	addr := chi.URLParam(r, "*")
	var req putPointReq
	if !readJSON(w, r, &req) {
		return
	}
	s.Points.Set(addr, req.Value)
	if err := s.syncPoints(); err != nil {
		writeJSON(w, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	p, _ := s.Points.Get(addr)
	s.Opts.Trace.Emit(trace.Event{
		Event:    trace.KindPointChanged,
		Proto:    s.Opts.PluginName,
		Address:  addr,
		RID:      p.StandardID,
		NewValue: req.Value,
		Reason:   "control_plane_put",
	})
	writeJSON(w, http.StatusOK, p)
}

func (s *Server) handleReload(w http.ResponseWriter, r *http.Request) {
	if s.simJSON == "" {
		writeJSON(w, http.StatusPreconditionFailed, map[string]string{
			"error": "no sim.json path configured",
		})
		return
	}
	if err := s.Points.Reload(s.simJSON); err != nil {
		writeJSON(w, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	if err := s.syncPoints(); err != nil {
		writeJSON(w, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	for _, pt := range s.Points.Snapshot() {
		s.Opts.Trace.Emit(trace.Event{
			Event:    trace.KindPointChanged,
			Proto:    s.Opts.PluginName,
			Address:  pt.Address,
			RID:      pt.StandardID,
			NewValue: pt.Value,
			Reason:   "reload",
		})
	}
	writeJSON(w, http.StatusOK, map[string]any{"reloaded": true, "points": s.Points.Len()})
}

func (s *Server) handleShutdown(w http.ResponseWriter, r *http.Request) {
	writeJSON(w, http.StatusAccepted, map[string]bool{"stopping": true})
	if s.Opts.Shutdown != nil {
		go s.Opts.Shutdown()
	}
}
