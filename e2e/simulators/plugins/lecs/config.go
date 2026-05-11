package lecs

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

// Config holds the knobs LECS reads at startup.
type Config struct {
	Transport  string `yaml:"transport"`
	ListenAddr string `yaml:"listen"`
	Serial     string `yaml:"serial"`
	BaudRate   int    `yaml:"baud"`
	Version    int    `yaml:"ver"`
	Address    int    `yaml:"addr"`
	// PointBytes is the default payload width, in raw bytes, that each
	// point contributes to the response. The wire shape is twice this
	// many ASCII hex characters. LECS driver defaults to 2-byte values
	// (see configs/xtemplate/protocol/lecs.json), so keep this in sync.
	PointBytes int `yaml:"point_bytes"`
	// ReadTimeout bounds a single inbound frame read; zero disables it.
	// Used as a lightweight resync guard when clients send garbage.
	ReadTimeoutMS int `yaml:"read_timeout_ms"`
}

func (p *lecsPlugin) LoadConfigFile(path string) error {
	raw, err := os.ReadFile(path)
	if err != nil {
		return fmt.Errorf("lecs load config %q: %w", path, err)
	}
	cfg := p.cfg
	if err := yaml.Unmarshal(raw, &cfg); err != nil {
		return fmt.Errorf("lecs decode config %q: %w", path, err)
	}
	p.cfg = cfg
	return nil
}
