package snmp

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

// Config groups the flag-bindable bits. Kept separate so tests bypass cobra.
type Config struct {
	ListenAddr     string `yaml:"listen"`
	Community      string `yaml:"community"`
	ReadCommunity  string `yaml:"read_community"`
	WriteCommunity string `yaml:"write_community"`
	TrapTarget     string `yaml:"trap_target"`
}

func (p *snmpPlugin) LoadConfigFile(path string) error {
	raw, err := os.ReadFile(path)
	if err != nil {
		return fmt.Errorf("snmp load config %q: %w", path, err)
	}
	cfg := p.cfg
	if err := yaml.Unmarshal(raw, &cfg); err != nil {
		return fmt.Errorf("snmp decode config %q: %w", path, err)
	}
	p.cfg = cfg
	return nil
}
