// Package collector owns the four xboard output ingesters: HTTP /value
// polling, HTTP /collect/value polling, MQTT subscription, NATS
// subscription. Each collector writes into the shared model.Writer so
// downstream engine code reads a single unified JSONL.
package collector

import (
	"context"
)

// Collector is the contract every channel adapter satisfies. Start blocks
// until ctx is cancelled; Name identifies the collector in logs / reports.
type Collector interface {
	Name() string
	Start(ctx context.Context) error
}

// Config is the top-level YAML knob set. All four sub-configs are pointers
// so a case can subset the collectors it actually exercises.
type Config struct {
	HTTP *HTTPConfig `yaml:"http" json:"http,omitempty"`
	MQTT *MQTTConfig `yaml:"mqtt" json:"mqtt,omitempty"`
	NATS *NATSConfig `yaml:"nats" json:"nats,omitempty"`
}
