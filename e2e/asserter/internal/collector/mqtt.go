package collector

import (
	"context"
	"encoding/json"
	"fmt"
	"log/slog"
	"strings"
	"time"

	mqtt "github.com/eclipse/paho.mqtt.golang"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// MQTTConfig describes the broker to subscribe to and the topic filter
// that catches xboard's spot-value publishes.
//
// xboard hardcodes the topic shape to "xlink/v1/{SN}/bizmod.UpSide/PushValue"
// (see north/mqtt/mqtt_client.cpp InitTopic). Test cases typically use
// "xlink/v1/+/bizmod.UpSide/PushValue" to match any SN.
//
// Payload is Protocol Buffer-encoded by xboard (north/util/north_util.cpp
// EncodeByProtobuf); we decode only the envelope — a shallow JSON fallback
// is also accepted so test wiring that rewrites MQTT payloads to JSON
// works without changing the asserter.
type MQTTConfig struct {
	BrokerURL string `yaml:"brokerURL" json:"brokerURL"`
	ClientID  string `yaml:"clientID" json:"clientID"`
	Username  string `yaml:"username" json:"username,omitempty"`
	Password  string `yaml:"password" json:"password,omitempty"`
	Topic     string `yaml:"topic" json:"topic"`
	QoS       byte   `yaml:"qos" json:"qos"`
	// Format selects payload codec: "json" | "pb".
	// Default "json" — fits the test-oriented default. Real deployments
	// emit "pb" and an external decoder wraps it before this collector
	// sees it.
	Format string `yaml:"format" json:"format"`
}

// MQTTCollector owns a single paho client and emits one Event per message
// received.
type MQTTCollector struct {
	cfg    MQTTConfig
	writer *model.Writer
	logger *slog.Logger
}

// NewMQTT builds a collector. Call Start to connect.
func NewMQTT(cfg MQTTConfig, w *model.Writer, logger *slog.Logger) *MQTTCollector {
	if cfg.Topic == "" {
		cfg.Topic = "xlink/v1/+/bizmod.UpSide/PushValue"
	}
	if cfg.ClientID == "" {
		cfg.ClientID = fmt.Sprintf("asserter-%d", time.Now().UnixNano())
	}
	if cfg.Format == "" {
		cfg.Format = "json"
	}
	return &MQTTCollector{cfg: cfg, writer: w, logger: logger}
}

// Name implements Collector.
func (c *MQTTCollector) Name() string { return "mqtt" }

// Start implements Collector.
func (c *MQTTCollector) Start(ctx context.Context) error {
	if c.cfg.BrokerURL == "" {
		c.logger.Warn("mqtt collector disabled: empty brokerURL")
		<-ctx.Done()
		return nil
	}
	opts := mqtt.NewClientOptions().
		AddBroker(c.cfg.BrokerURL).
		SetClientID(c.cfg.ClientID).
		SetAutoReconnect(true).
		SetConnectTimeout(5 * time.Second)
	if c.cfg.Username != "" {
		opts.SetUsername(c.cfg.Username)
	}
	if c.cfg.Password != "" {
		opts.SetPassword(c.cfg.Password)
	}
	client := mqtt.NewClient(opts)
	tok := client.Connect()
	if !tok.WaitTimeout(5 * time.Second) || tok.Error() != nil {
		return fmt.Errorf("mqtt connect %s: %v", c.cfg.BrokerURL, tok.Error())
	}
	defer client.Disconnect(250)

	handler := func(_ mqtt.Client, msg mqtt.Message) {
		c.handle(msg.Topic(), msg.Payload())
	}
	if tok := client.Subscribe(c.cfg.Topic, c.cfg.QoS, handler); !tok.WaitTimeout(5*time.Second) || tok.Error() != nil {
		return fmt.Errorf("mqtt subscribe %s: %v", c.cfg.Topic, tok.Error())
	}
	c.logger.Info("mqtt subscribed", "broker", c.cfg.BrokerURL, "topic", c.cfg.Topic)

	<-ctx.Done()
	return nil
}

// handle decodes one payload into zero-or-more Event records.
func (c *MQTTCollector) handle(topic string, payload []byte) {
	switch strings.ToLower(c.cfg.Format) {
	case "json":
		c.emitFromJSON(topic, payload)
	case "pb", "protobuf":
		// Protobuf schema lives in pkg/gen-pb — we intentionally don't
		// wire it here to keep the asserter's module graph tiny. Tests
		// that need PB can attach an external decoder and rewrite to
		// JSON before the broker; we accept both.
		c.logger.Warn("mqtt pb decode not built-in; treat as raw", "topic", topic, "bytes", len(payload))
		c.writer.Emit(model.Event{
			Src:   model.SrcMQTT,
			Topic: topic,
			Extra: map[string]any{"rawBytes": len(payload)},
		})
	default:
		c.logger.Warn("mqtt unknown format", "format", c.cfg.Format)
	}
}

// emitFromJSON accepts two payload shapes:
//   1. A single object {rid,value,quality,status,ts_ms,...}
//   2. A list [{...}, {...}] — xboard's push batches multiple points
//
// Unknown fields are preserved into Extra for forensic reports.
func (c *MQTTCollector) emitFromJSON(topic string, payload []byte) {
	// Try list first; fall back to single object.
	var list []mqttEnvelope
	if err := json.Unmarshal(payload, &list); err == nil && len(list) > 0 {
		for _, env := range list {
			c.writer.Emit(env.toEvent(topic))
		}
		return
	}
	var one mqttEnvelope
	if err := json.Unmarshal(payload, &one); err == nil {
		c.writer.Emit(one.toEvent(topic))
		return
	}
	// Fallback: record raw bytes so the asserter can complain visibly.
	c.writer.Emit(model.Event{
		Src:    model.SrcMQTT,
		Topic:  topic,
		Reason: "mqtt json decode failed",
		Extra:  map[string]any{"raw": string(payload)},
	})
}

type mqttEnvelope struct {
	RID       string `json:"rid"`
	Value     any    `json:"value"`
	Quality   *int   `json:"quality,omitempty"`
	Status    *int   `json:"status,omitempty"`
	TsMs      int64  `json:"ts_ms,omitempty"`
	TimeMs    int64  `json:"time_ms,omitempty"`
	CollectMs int64  `json:"collect_ms,omitempty"`
}

func (e mqttEnvelope) toEvent(topic string) model.Event {
	return model.Event{
		Src:         model.SrcMQTT,
		Event:       "publish",
		RID:         e.RID,
		Value:       e.Value,
		Quality:     e.Quality,
		Status:      e.Status,
		XBTsMs:      firstNonZero(e.TsMs, e.TimeMs),
		XBCollectMs: e.CollectMs,
		Topic:       topic,
	}
}
