package collector

import (
	"context"
	"encoding/json"
	"fmt"
	"log/slog"
	"strings"
	"time"

	"github.com/nats-io/nats.go"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// NATSConfig describes the NATS core subject and server URL.
//
// xboard's default subject is "xboard" (see north/nats/nats_client.cpp).
// No JetStream is used on either side — Core pub/sub is enough because we
// sample during a test run.
type NATSConfig struct {
	URL     string `yaml:"url" json:"url"`
	Subject string `yaml:"subject" json:"subject"`
	// Format selects payload codec; currently "json" is the only
	// built-in. PB support is tracked for the nightly backlog.
	Format string `yaml:"format" json:"format"`
	// ConnectTimeoutMs caps dial latency — defaults to 5000.
	ConnectTimeoutMs int `yaml:"connectTimeoutMs" json:"connectTimeoutMs"`
}

// NATSCollector subscribes to the xboard subject and emits one Event per
// message received.
type NATSCollector struct {
	cfg    NATSConfig
	writer *model.Writer
	logger *slog.Logger
}

// NewNATS builds a collector. Call Start to connect.
func NewNATS(cfg NATSConfig, w *model.Writer, logger *slog.Logger) *NATSCollector {
	if cfg.Subject == "" {
		cfg.Subject = "xboard"
	}
	if cfg.Format == "" {
		cfg.Format = "json"
	}
	if cfg.ConnectTimeoutMs <= 0 {
		cfg.ConnectTimeoutMs = 5000
	}
	return &NATSCollector{cfg: cfg, writer: w, logger: logger}
}

// Name implements Collector.
func (c *NATSCollector) Name() string { return "nats" }

// Start implements Collector.
func (c *NATSCollector) Start(ctx context.Context) error {
	if c.cfg.URL == "" {
		c.logger.Warn("nats collector disabled: empty URL")
		<-ctx.Done()
		return nil
	}
	nc, err := nats.Connect(c.cfg.URL,
		nats.Timeout(time.Duration(c.cfg.ConnectTimeoutMs)*time.Millisecond),
		nats.Name(fmt.Sprintf("asserter-%d", time.Now().UnixNano())),
	)
	if err != nil {
		return fmt.Errorf("nats connect %s: %w", c.cfg.URL, err)
	}
	defer nc.Drain()

	sub, err := nc.Subscribe(c.cfg.Subject, func(msg *nats.Msg) {
		c.handle(msg.Subject, msg.Data)
	})
	if err != nil {
		return fmt.Errorf("nats subscribe %s: %w", c.cfg.Subject, err)
	}
	defer sub.Unsubscribe()
	c.logger.Info("nats subscribed", "url", c.cfg.URL, "subject", c.cfg.Subject)

	<-ctx.Done()
	return nil
}

func (c *NATSCollector) handle(subject string, payload []byte) {
	switch strings.ToLower(c.cfg.Format) {
	case "json":
		c.emitFromJSON(subject, payload)
	default:
		c.logger.Warn("nats unknown format", "format", c.cfg.Format)
		c.writer.Emit(model.Event{
			Src:    model.SrcNATS,
			Topic:  subject,
			Reason: "unsupported format",
			Extra:  map[string]any{"rawBytes": len(payload)},
		})
	}
}

// emitFromJSON decodes xboard's NATS payload. xboard's NorthUtil::EncodeByJson
// emits a nested envelope keyed on board resource_id, with a `spots` array
// of per-spot samples. We fan out one Event per spot so the assertion
// engine can index by spot RID just like it does for HTTP /value.
//
// Legacy flat shapes ({rid,value,...}) are still accepted as a fallback.
func (c *NATSCollector) emitFromJSON(subject string, payload []byte) {
	// Preferred: xboard's nested {resource_id, real_value, timestamp, status, spots:[...]}.
	var nested natsNorthPayload
	if err := json.Unmarshal(payload, &nested); err == nil && len(nested.Spots) > 0 {
		for _, s := range nested.Spots {
			var quality, status *int
			if s.Quality != nil {
				q := *s.Quality
				quality = &q
			}
			if s.Status != nil {
				st := *s.Status
				status = &st
			}
			spotRID := s.ResourceID
			if spotRID == "" {
				spotRID = nested.ResourceID
			}
			xbTsMs := s.TimeMs
			if xbTsMs == 0 {
				xbTsMs = s.DataTimeMs
			}
			if xbTsMs == 0 && s.Timestamp != 0 {
				xbTsMs = s.Timestamp * 1000
			}
			c.writer.Emit(model.Event{
				Src:         model.SrcNATS,
				Event:       "publish",
				RID:         spotRID,
				Value:       s.RealValue,
				Quality:     quality,
				Status:      status,
				XBTsMs:      xbTsMs,
				XBCollectMs: s.TimeMs,
				Topic:       subject,
				Extra: map[string]any{
					"boardRID":   nested.ResourceID,
					"substitute": s.Substitute,
					"simulation": s.Simulation,
				},
			})
		}
		return
	}

	// Fallback: legacy list-of-flat-envelopes.
	var list []mqttEnvelope
	if err := json.Unmarshal(payload, &list); err == nil && len(list) > 0 {
		for _, env := range list {
			ev := env.toEvent(subject)
			ev.Src = model.SrcNATS
			c.writer.Emit(ev)
		}
		return
	}
	// Fallback: single flat envelope.
	var one mqttEnvelope
	if err := json.Unmarshal(payload, &one); err == nil {
		ev := one.toEvent(subject)
		ev.Src = model.SrcNATS
		c.writer.Emit(ev)
		return
	}
	c.writer.Emit(model.Event{
		Src:    model.SrcNATS,
		Topic:  subject,
		Reason: "nats json decode failed",
		Extra:  map[string]any{"raw": string(payload)},
	})
}

// natsNorthPayload mirrors north/util/north_util.cpp EncodeByJson output.
// xboard emits one envelope per board-publish, with per-spot entries in
// `spots`. Keep fields pointer-valued where zero is distinguishable from
// absence (quality/status).
type natsNorthPayload struct {
	ResourceID string          `json:"resource_id"`
	RealValue  any             `json:"real_value"`
	Timestamp  int64           `json:"timestamp"`
	Status     *int            `json:"status,omitempty"`
	Spots      []natsNorthSpot `json:"spots"`
}

type natsNorthSpot struct {
	ResourceID string `json:"resource_id"`
	RealValue  any    `json:"real_value"`
	Timestamp  int64  `json:"timestamp"`
	TimeMs     int64  `json:"timestamp_ms"`
	DataTimeMs int64  `json:"data_timestamp_ms"`
	Status     *int   `json:"status,omitempty"`
	Quality    *int   `json:"quality,omitempty"`
	Substitute string `json:"substitute,omitempty"`
	Simulation string `json:"simulation,omitempty"`
}
