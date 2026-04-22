package collector

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"time"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// HTTPConfig configures the two HTTP pollers that read the two xboard
// caches. BaseURL is something like "http://127.0.0.1:8990" – matches
// ApiApp's default bind in internal/app/api/api_app.cc.
//
// IntervalMs is how often to poll. Keep it close to scanIntervalMs so the
// asserter doesn't lag too far behind the pipeline.
type HTTPConfig struct {
	BaseURL        string   `yaml:"baseURL" json:"baseURL"`
	IntervalMs     int      `yaml:"intervalMs" json:"intervalMs"`
	ValuePath      string   `yaml:"valuePath" json:"valuePath"`           // default /value
	CollectPath    string   `yaml:"collectPath" json:"collectPath"`       // default /collect/value
	RIDs           []string `yaml:"rids" json:"rids"`                     // which rids to poll
	RequestTimeoutMs int    `yaml:"requestTimeoutMs" json:"requestTimeoutMs"`
}

// HTTPCollector polls both xboard HTTP endpoints and emits one Event per
// rid per poll. Two separate GET cycles run in parallel — SpotValueManager
// and CollectApp::snapshotSpotValues_ are independent caches, so we must
// sample them independently.
type HTTPCollector struct {
	cfg    HTTPConfig
	writer *model.Writer
	logger *slog.Logger
	client *http.Client
}

// NewHTTP returns an HTTPCollector. Defaults are filled in so callers only
// need to set BaseURL + IntervalMs.
func NewHTTP(cfg HTTPConfig, w *model.Writer, logger *slog.Logger) *HTTPCollector {
	if cfg.ValuePath == "" {
		cfg.ValuePath = "/value"
	}
	if cfg.CollectPath == "" {
		cfg.CollectPath = "/collect/value"
	}
	if cfg.IntervalMs <= 0 {
		cfg.IntervalMs = 500
	}
	if cfg.RequestTimeoutMs <= 0 {
		cfg.RequestTimeoutMs = 2000
	}
	return &HTTPCollector{
		cfg:    cfg,
		writer: w,
		logger: logger,
		client: &http.Client{Timeout: time.Duration(cfg.RequestTimeoutMs) * time.Millisecond},
	}
}

// Name implements Collector.
func (c *HTTPCollector) Name() string { return "http" }

// Start implements Collector. It fires two poll goroutines and returns
// when both exit (ctx cancellation or unrecoverable error).
func (c *HTTPCollector) Start(ctx context.Context) error {
	if c.cfg.BaseURL == "" {
		c.logger.Warn("http collector disabled: empty baseURL")
		<-ctx.Done()
		return nil
	}
	done := make(chan struct{}, 2)
	go func() {
		c.pollLoop(ctx, c.cfg.ValuePath, model.SrcHTTPValue)
		done <- struct{}{}
	}()
	go func() {
		c.pollLoop(ctx, c.cfg.CollectPath, model.SrcHTTPCollect)
		done <- struct{}{}
	}()
	<-done
	<-done
	return nil
}

func (c *HTTPCollector) pollLoop(ctx context.Context, path string, src model.Source) {
	tick := time.NewTicker(time.Duration(c.cfg.IntervalMs) * time.Millisecond)
	defer tick.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-tick.C:
			c.pollOnce(ctx, path, src)
		}
	}
}

// httpValueResp is the shape of xboard's /value and /collect/value
// responses. xboard wraps results as
//
//	{"data":{"resource_id":"<board>","debug_id":"...","spots":[{...}]},
//	 "error_code":"00","error_msg":"success"}
//
// where each spot entry carries its own resource_id, real_value and
// timestamp fields. See xboard's ApiApp handlers in api_app.cc.
// Unknown fields are ignored.
type httpValueResp struct {
	Data      httpValueData `json:"data"`
	ErrorCode string        `json:"error_code"`
	ErrorMsg  string        `json:"error_msg"`
}

type httpValueData struct {
	ResourceID string           `json:"resource_id"`
	DebugID    string           `json:"debug_id"`
	Version    string           `json:"version"`
	Spots      []httpValueSpot  `json:"spots"`
}

type httpValueSpot struct {
	ResourceID string      `json:"resource_id"`
	RealValue  any         `json:"real_value"`
	Value      any         `json:"value"` // /value cache uses "value" instead
	Quality    *int        `json:"quality,omitempty"`
	Status     *int        `json:"status,omitempty"`
	Timestamp  int64       `json:"timestamp,omitempty"`
	TimeMs     int64       `json:"time_ms,omitempty"`
	CollectMs  interface{} `json:"collect_ms,omitempty"`
	Reason     int         `json:"reason,omitempty"`
}

func (c *HTTPCollector) pollOnce(ctx context.Context, path string, src model.Source) {
	for _, rid := range c.cfg.RIDs {
		url := fmt.Sprintf("%s%s?resource_id=%s", c.cfg.BaseURL, path, rid)
		req, err := http.NewRequestWithContext(ctx, http.MethodGet, url, nil)
		if err != nil {
			c.logger.Debug("http build", "url", url, "err", err)
			continue
		}
		resp, err := c.client.Do(req)
		if err != nil {
			// Transport error is itself meaningful – record it so L1/L2
			// can reason about "channel unreachable".
			c.writer.Emit(model.Event{
				Src:    src,
				RID:    rid,
				Reason: fmt.Sprintf("transport: %v", err),
			})
			continue
		}
		body, _ := io.ReadAll(resp.Body)
		_ = resp.Body.Close()
		if resp.StatusCode != http.StatusOK {
			c.writer.Emit(model.Event{
				Src:    src,
				RID:    rid,
				Reason: fmt.Sprintf("http %d: %s", resp.StatusCode, string(body)),
			})
			continue
		}
		var parsed httpValueResp
		if err := json.Unmarshal(body, &parsed); err != nil {
			c.writer.Emit(model.Event{
				Src:    src,
				RID:    rid,
				Reason: fmt.Sprintf("decode: %v", err),
				Extra:  map[string]any{"rawBody": string(body)},
			})
			continue
		}
		// xboard returns error_code="00" on success. Anything else is
		// a board-level error (e.g. "201 device not load"); surface it as
		// a reason event so the engine can distinguish "no sample yet"
		// from "channel down".
		if parsed.ErrorCode != "" && parsed.ErrorCode != "00" {
			c.writer.Emit(model.Event{
				Src:    src,
				RID:    rid,
				Reason: fmt.Sprintf("xboard %s: %s", parsed.ErrorCode, parsed.ErrorMsg),
			})
			continue
		}
		// Fan out one Event per spot — each spot has its own rid and is
		// how the engine indexes samples.
		if len(parsed.Data.Spots) == 0 {
			c.writer.Emit(model.Event{
				Src:    src,
				RID:    parsed.Data.ResourceID,
				Reason: "empty spots",
			})
			continue
		}
		for _, s := range parsed.Data.Spots {
			val := s.RealValue
			if val == nil {
				val = s.Value
			}
			spotRID := s.ResourceID
			if spotRID == "" {
				spotRID = parsed.Data.ResourceID
			}
			collectMs := parseInt64(s.CollectMs)
			c.writer.Emit(model.Event{
				Src:         src,
				Event:       "sample",
				RID:         spotRID,
				Value:       val,
				Quality:     s.Quality,
				Status:      s.Status,
				XBTsMs:      firstNonZero(s.TimeMs, s.Timestamp*1000),
				XBCollectMs: collectMs,
				Extra: map[string]any{
					"boardRID": parsed.Data.ResourceID,
					"debugID":  parsed.Data.DebugID,
				},
			})
		}
	}
}

// parseInt64 normalises either a JSON number or a string-encoded int64
// into int64. xboard's collect_ms is emitted as a string today (see
// /collect/value snapshot); treat missing/invalid as 0.
func parseInt64(v any) int64 {
	switch x := v.(type) {
	case float64:
		return int64(x)
	case int64:
		return x
	case int:
		return int64(x)
	case string:
		// cheap atoi without importing strconv at the top of the file
		var n int64
		for _, c := range x {
			if c < '0' || c > '9' {
				return 0
			}
			n = n*10 + int64(c-'0')
		}
		return n
	}
	return 0
}

func firstNonZero(vals ...int64) int64 {
	for _, v := range vals {
		if v != 0 {
			return v
		}
	}
	return 0
}
