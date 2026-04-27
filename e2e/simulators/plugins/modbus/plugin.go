package modbus

import (
	"log/slog"
	"sync"

	"github.com/spf13/cobra"
	"github.com/tbrandon/mbserver"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

type mbPlugin struct {
	cfg Config
	mu  sync.RWMutex
	srv *mbserver.Server
}

func init() { plugin.Register(&mbPlugin{}) }

func (p *mbPlugin) Name() string { return "modbus" }

// syncPointstore re-imports the pointstore into the live mbserver register
// / coil slices so mutations performed outside the Modbus wire (e.g. PUT
// /v1/points or pointstore.Reload) become immediately visible to clients.
// Safe to call at any time after Start; no-op before Start or after the
// server has shut down.
func (p *mbPlugin) syncPointstore(store *pointstore.Store, logger *slog.Logger) error {
	p.mu.RLock()
	srv := p.srv
	p.mu.RUnlock()
	if srv == nil {
		return nil
	}
	syncFromStore(srv, store, logger)
	return nil
}

func (p *mbPlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.cfg.Transport, "transport", "tcp", "tcp | rtu")
	cmd.Flags().StringVar(&p.cfg.ListenAddr, "listen", ":5020", "TCP listen address (transport=tcp)")
	cmd.Flags().StringVar(&p.cfg.Serial, "serial", "", "serial device path, e.g. /dev/pts/3 (transport=rtu)")
	cmd.Flags().IntVar(&p.cfg.BaudRate, "baud", 9600, "serial baud rate")
	cmd.Flags().StringVar(&p.cfg.Parity, "parity", "N", "serial parity: N | E | O")
	cmd.Flags().IntVar(&p.cfg.DataBits, "data-bits", 8, "serial data bits")
	cmd.Flags().IntVar(&p.cfg.StopBits, "stop-bits", 1, "serial stop bits")
	cmd.Flags().IntVar(&p.cfg.SlaveID, "slave-id", 1, "Modbus unit id")
	cmd.Flags().StringVar(&p.cfg.ExceptionCode, "exception-code", "0x04",
		"exception code returned when Fault.Exception fires: 0x01..0x04")
}
