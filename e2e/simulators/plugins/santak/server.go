package santak

import (
	"bufio"
	"context"
	"fmt"
	"io"
	"net"
	"strings"

	"go.bug.st/serial"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/serverutil"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// Start boots a TCP or serial listener that speaks the santak ASCII UPS
// protocol. A single listener is used regardless of transport; both
// branches ultimately call serveConnection on an io.ReadWriteCloser.
func (p *santakPlugin) Start(ctx context.Context, rt plugin.Runtime) error {
	cmds, err := LoadCommands(p.cfg.ConfigPath)
	if err != nil {
		return err
	}
	byID := make(map[string]Command, len(cmds))
	for _, c := range cmds {
		byID[c.ID] = c
	}
	rt.Logger.Info("santak loaded commands", "count", len(cmds))

	switch p.cfg.Transport {
	case "tcp":
		ln, err := net.Listen("tcp", p.cfg.ListenAddr)
		if err != nil {
			return fmt.Errorf("santak listen tcp %s: %w", p.cfg.ListenAddr, err)
		}
		rt.Logger.Info("santak listening", "transport", "tcp", "addr", ln.Addr().String())
		if rt.Control != nil {
			rt.Control.MarkProtocolReady()
			defer rt.Control.MarkProtocolNotReady()
		}
		defer ln.Close()
		return serverutil.AcceptLoop(ctx, ln, func(c net.Conn) {
			defer c.Close()
			serveConnection(ctx, c, byID, rt.Points, rt.Fault, rt.Trace, rt.Logger.With("remote", c.RemoteAddr().String()))
		})
	case "serial":
		if p.cfg.Serial == "" {
			return fmt.Errorf("santak serial requires --serial <device>")
		}
		port, err := serial.Open(p.cfg.Serial, &serial.Mode{BaudRate: p.cfg.BaudRate})
		if err != nil {
			return fmt.Errorf("santak serial %s: %w", p.cfg.Serial, err)
		}
		defer port.Close()
		rt.Logger.Info("santak listening", "transport", "serial", "device", p.cfg.Serial)
		if rt.Control != nil {
			rt.Control.MarkProtocolReady()
			defer rt.Control.MarkProtocolNotReady()
		}
		serveConnection(ctx, port, byID, rt.Points, rt.Fault, rt.Trace, rt.Logger)
		return nil
	default:
		return fmt.Errorf("santak: unknown transport %q", p.cfg.Transport)
	}
}

// serveConnection is the common I/O loop. Commands are terminated by '\r'
// (santak_packet.cpp line 14 on the client side); we mirror that framing
// verbatim to ensure xboard's santak driver round-trips.
func serveConnection(ctx context.Context, rw io.ReadWriter, cmds map[string]Command,
	store *pointstore.Store, fp *fault.Profile, tw *trace.Writer, logger loggerish) {
	r := bufio.NewReader(rw)
	for {
		line, err := r.ReadString('\r')
		if err != nil {
			if err != io.EOF {
				logger.Debug("santak: read error", "err", err)
			}
			return
		}
		if ctx.Err() != nil {
			return
		}
		cmdID := strings.TrimRight(line, "\r")
		cmd, ok := cmds[cmdID]
		if !ok {
			logger.Warn("santak: unknown command", "cmd", cmdID)
			continue
		}

		switch fp.Guard(ctx) {
		case fault.Drop:
			logger.Debug("santak: drop (hang)", "cmd", cmdID)
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "santak", Address: cmdID, FaultApplied: "drop"})
			continue
		case fault.Exception:
			_, _ = rw.Write([]byte("NAK\r")) // simple protocol NAK
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "santak", Address: cmdID, FaultApplied: "exception", ReturnedValue: "NAK"})
			continue
		case fault.Malform:
			_, _ = rw.Write([]byte("(XXXXX\r"))
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "santak", Address: cmdID, FaultApplied: "malform"})
			continue
		}

		resp, err := renderResponse(cmd, store)
		if err != nil {
			logger.Warn("santak: render failed", "cmd", cmdID, "err", err)
			continue
		}
		if _, err := rw.Write(resp); err != nil {
			logger.Debug("santak: write failed", "err", err)
			return
		}
		tw.Emit(trace.Event{
			Event:         trace.KindResponse,
			Proto:         "santak",
			Address:       cmdID,
			ReturnedValue: strings.TrimRight(string(resp), "\r"),
		})
	}
}

// loggerish is the minimal surface we require from slog.Logger so serial
// callers don't need to build a full logger.
type loggerish interface {
	Debug(string, ...any)
	Warn(string, ...any)
}
