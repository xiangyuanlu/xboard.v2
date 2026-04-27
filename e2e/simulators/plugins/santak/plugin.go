// Package santak implements a text-protocol UPS simulator that mimics
// Santak/typical MEGA-tec UPS boxes. It speaks Q1-style commands over TCP
// (default :2500) or an already-opened serial device.
package santak

import (
	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
)

type santakPlugin struct {
	cfg Config
}

func init() { plugin.Register(&santakPlugin{}) }

func (p *santakPlugin) Name() string { return "santak" }

func (p *santakPlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.cfg.Transport, "transport", "tcp", "tcp | serial")
	cmd.Flags().StringVar(&p.cfg.ListenAddr, "listen", ":2500", "TCP listen address (transport=tcp)")
	cmd.Flags().StringVar(&p.cfg.Serial, "serial", "", "serial device path (transport=serial)")
	cmd.Flags().IntVar(&p.cfg.BaudRate, "baud", 2400, "serial baud (transport=serial)")
	cmd.Flags().StringVar(&p.cfg.ConfigPath, "config", "",
		"path to a YAML file with commands[{id,response_head,response_tail,body}]; empty uses built-in Q1/F preset")
}
