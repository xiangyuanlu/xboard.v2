package modbus

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

// Config captures everything mbPlugin needs at start time. Kept in its own
// file so tests can build a Config without going through cobra flags.
type Config struct {
	Transport     string `yaml:"transport"`
	ListenAddr    string `yaml:"listen"`
	Serial        string `yaml:"serial"`
	BaudRate      int    `yaml:"baud"`
	Parity        string `yaml:"parity"`
	DataBits      int    `yaml:"data_bits"`
	StopBits      int    `yaml:"stop_bits"`
	SlaveID       int    `yaml:"slave_id"`
	ExceptionCode string `yaml:"exception_code"`
}

func (p *mbPlugin) LoadConfigFile(path string) error {
	raw, err := os.ReadFile(path)
	if err != nil {
		return fmt.Errorf("modbus load config %q: %w", path, err)
	}
	cfg := p.cfg
	if err := yaml.Unmarshal(raw, &cfg); err != nil {
		return fmt.Errorf("modbus decode config %q: %w", path, err)
	}
	p.cfg = cfg
	return nil
}
