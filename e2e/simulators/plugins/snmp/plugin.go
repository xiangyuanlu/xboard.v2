// Package snmp implements an SNMP v1/v2c agent that answers GET/GETNEXT/
// GETBULK/WALK/SET against the shared pointstore. Trap emission is triggered
// via POST /v1/snmp/trap.
package snmp

import (
	"sync"

	"github.com/spf13/cobra"
	gosnmpserver "github.com/slayercat/GoSNMPServer"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
)

type snmpPlugin struct {
	cfg Config
	mu  sync.RWMutex

	readSub  *gosnmpserver.SubAgent
	writeSub *gosnmpserver.SubAgent
	mergedRW bool
}

func init() { plugin.Register(&snmpPlugin{}) }

func (p *snmpPlugin) Name() string { return "snmp" }

func (p *snmpPlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.cfg.ListenAddr, "listen", "127.0.0.1:1161", "UDP listen address")
	cmd.Flags().StringVar(&p.cfg.Community, "community", "", "legacy read/write community (applies to both when read/write communities are unset)")
	cmd.Flags().StringVar(&p.cfg.ReadCommunity, "read-community", "public", "v1/v2c read community")
	cmd.Flags().StringVar(&p.cfg.WriteCommunity, "write-community", "", "v1/v2c write community; empty = same as read community")
	cmd.Flags().StringVar(&p.cfg.TrapTarget, "trap-target", "127.0.0.1:1162", "default trap destination")
}
