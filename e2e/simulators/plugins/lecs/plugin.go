// Package lecs implements an LECS slave that answers requests framed as
//
//	0x7E <ver:2> <addr:2> <cid1:2> <cid2:2> <lenchk:4> <ascii-hex data> <chk:4> 0x0D
//
// See drivers/lecs/protocol/lecs_packet.cpp for the authoritative framing.
package lecs

import (
	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
)

type lecsPlugin struct {
	cfg Config
}

func init() { plugin.Register(&lecsPlugin{}) }

func (p *lecsPlugin) Name() string { return "lecs" }

func (p *lecsPlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.cfg.Transport, "transport", "tcp", "tcp | serial")
	cmd.Flags().StringVar(&p.cfg.ListenAddr, "listen", ":7000", "TCP listen address (transport=tcp)")
	cmd.Flags().StringVar(&p.cfg.Serial, "serial", "", "serial device path (transport=serial)")
	cmd.Flags().IntVar(&p.cfg.BaudRate, "baud", 9600, "serial baud (transport=serial)")
	cmd.Flags().IntVar(&p.cfg.Version, "ver", 0x20, "LECS version byte")
	cmd.Flags().IntVar(&p.cfg.Address, "addr", 0x01, "LECS device address byte")
	cmd.Flags().IntVar(&p.cfg.PointBytes, "point-bytes", 2, "raw bytes per point in DATA payload (hex width is 2x this)")
	cmd.Flags().IntVar(&p.cfg.ReadTimeoutMS, "read-timeout-ms", 1500, "per-frame read timeout; 0 disables")
}
