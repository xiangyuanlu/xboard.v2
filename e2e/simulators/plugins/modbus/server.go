package modbus

import (
	"context"
	"encoding/binary"
	"fmt"
	"io"
	"net"

	"github.com/goburrow/serial"
	"github.com/tbrandon/mbserver"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/serverutil"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

type warnLogger interface {
	Warn(string, ...any)
}

// Start wires the mbserver memory model to pointstore + fault profile and
// blocks until ctx is cancelled.
func (p *mbPlugin) Start(ctx context.Context, rt plugin.Runtime) error {
	srv := mbserver.NewServer()
	p.setServer(srv)
	defer func() {
		if rt.Control != nil {
			rt.Control.MarkProtocolNotReady()
		}
		p.setServer(nil)
		srv.Close()
	}()

	if err := p.syncPointstore(rt.Points, rt.Logger); err != nil {
		return err
	}
	handlers := buildHandlers(srv, rt.Fault, p.cfg.ExceptionCode, rt.Points, rt.Trace)
	if rt.Control != nil {
		rt.Control.SetPointSyncer(func() error {
			return p.syncPointstore(rt.Points, rt.Logger)
		})
	}

	switch p.cfg.Transport {
	case "tcp":
		return p.serveTCP(ctx, rt, srv, handlers)
	case "rtu":
		return p.serveRTU(ctx, rt, srv, handlers)
	default:
		return fmt.Errorf("modbus: unknown transport %q", p.cfg.Transport)
	}
}

func (p *mbPlugin) serveTCP(ctx context.Context, rt plugin.Runtime, srv *mbserver.Server, handlers map[uint8]handlerFn) error {
	ln, err := net.Listen("tcp", p.cfg.ListenAddr)
	if err != nil {
		return fmt.Errorf("modbus listen tcp %s: %w", p.cfg.ListenAddr, err)
	}
	rt.Logger.Info("modbus listening", "transport", "tcp", "addr", p.cfg.ListenAddr, "slave_id", p.cfg.SlaveID)
	if rt.Control != nil {
		rt.Control.MarkProtocolReady()
	}
	return serverutil.AcceptLoop(ctx, ln, func(conn net.Conn) {
		defer conn.Close()
		if err := p.serveTCPConn(conn, srv, handlers); err != nil && err != io.EOF && ctx.Err() == nil {
			rt.Logger.Warn("modbus tcp session ended", "remote", conn.RemoteAddr().String(), "err", err)
		}
	})
}

func (p *mbPlugin) serveTCPConn(conn net.Conn, srv *mbserver.Server, handlers map[uint8]handlerFn) error {
	for {
		packet, err := readTCPPacket(conn)
		if err != nil {
			return err
		}
		frame, err := mbserver.NewTCPFrame(packet)
		if err != nil {
			return err
		}
		if !matchesUnitID(frame, p.cfg.SlaveID) {
			continue
		}
		resp := dispatchFrame(srv, handlers, frame)
		if _, err := conn.Write(resp.Bytes()); err != nil {
			return err
		}
	}
}

func (p *mbPlugin) serveRTU(ctx context.Context, rt plugin.Runtime, srv *mbserver.Server, handlers map[uint8]handlerFn) error {
	if p.cfg.Serial == "" {
		return fmt.Errorf("modbus rtu requires --serial <device>")
	}
	port, err := serial.Open(&serial.Config{
		Address:  p.cfg.Serial,
		BaudRate: p.cfg.BaudRate,
		DataBits: p.cfg.DataBits,
		StopBits: p.cfg.StopBits,
		Parity:   p.cfg.Parity,
	})
	if err != nil {
		return fmt.Errorf("modbus listen rtu %s: %w", p.cfg.Serial, err)
	}
	defer port.Close()
	go func() {
		<-ctx.Done()
		_ = port.Close()
	}()

	rt.Logger.Info("modbus listening",
		"transport", "rtu",
		"device", p.cfg.Serial,
		"baud", p.cfg.BaudRate,
		"slave_id", p.cfg.SlaveID,
	)
	if rt.Control != nil {
		rt.Control.MarkProtocolReady()
	}

	buf := make([]byte, 512)
	for {
		n, err := port.Read(buf)
		if err != nil {
			if ctx.Err() != nil {
				return nil
			}
			if err == io.EOF {
				continue
			}
			return err
		}
		if n == 0 {
			if ctx.Err() != nil {
				return nil
			}
			continue
		}
		frame, err := mbserver.NewRTUFrame(buf[:n])
		if err != nil {
			rt.Logger.Warn("modbus: dropping bad RTU frame", "err", err)
			continue
		}
		if !matchesUnitID(frame, p.cfg.SlaveID) {
			continue
		}
		resp := dispatchFrame(srv, handlers, frame)
		if _, err := port.Write(resp.Bytes()); err != nil {
			if ctx.Err() != nil {
				return nil
			}
			return err
		}
	}
}

func (p *mbPlugin) setServer(srv *mbserver.Server) {
	p.mu.Lock()
	defer p.mu.Unlock()
	p.srv = srv
}

func readTCPPacket(r io.Reader) ([]byte, error) {
	header := make([]byte, 6)
	if _, err := io.ReadFull(r, header); err != nil {
		return nil, err
	}
	length := binary.BigEndian.Uint16(header[4:6])
	body := make([]byte, int(length))
	if _, err := io.ReadFull(r, body); err != nil {
		return nil, err
	}
	packet := append([]byte{}, header...)
	packet = append(packet, body...)
	return packet, nil
}

func matchesUnitID(frame mbserver.Framer, want int) bool {
	switch f := frame.(type) {
	case *mbserver.TCPFrame:
		return int(f.Device) == want
	case *mbserver.RTUFrame:
		return int(f.Address) == want
	default:
		return true
	}
}

func dispatchFrame(srv *mbserver.Server, handlers map[uint8]handlerFn, frame mbserver.Framer) mbserver.Framer {
	resp := frame.Copy()
	fn := handlers[frame.GetFunction()]
	if fn == nil {
		ex := mbserver.IllegalFunction
		resp.SetException(&ex)
		return resp
	}
	data, ex := fn(srv, frame)
	resp.SetData(data)
	if ex != nil && *ex != mbserver.Success {
		resp.SetException(ex)
	}
	return resp
}

// syncFromStore copies every address in store that matches a known Modbus
// function-code bank into the corresponding mbserver register slice.
func syncFromStore(srv *mbserver.Server, store *pointstore.Store, logger warnLogger) {
	for _, pt := range store.Snapshot() {
		fc, reg, err := parseAddress(pt.Address)
		if err != nil {
			logger.Warn("modbus: skipping address", "addr", pt.Address, "err", err)
			continue
		}
		if pt.Value == nil {
			continue
		}
		u16 := valueToUint16(pt.Value)
		switch fc {
		case 1, 5, 15:
			var b byte
			if u16 != 0 {
				b = 1
			}
			if int(reg) < len(srv.Coils) {
				srv.Coils[reg] = b
			}
		case 2:
			var b byte
			if u16 != 0 {
				b = 1
			}
			if int(reg) < len(srv.DiscreteInputs) {
				srv.DiscreteInputs[reg] = b
			}
		case 3, 6, 16:
			if int(reg) < len(srv.HoldingRegisters) {
				srv.HoldingRegisters[reg] = u16
			}
		case 4:
			if int(reg) < len(srv.InputRegisters) {
				srv.InputRegisters[reg] = u16
			}
		}
	}
}

// valueToUint16 converts a sim.json value (int/float/bool) to a 16-bit word
// without trying to be clever about multi-word encodings – tests can seed
// multi-word floats directly via two consecutive registers.
func valueToUint16(v any) uint16 {
	switch x := v.(type) {
	case bool:
		if x {
			return 1
		}
		return 0
	case float64:
		return uint16(int64(x))
	case int:
		return uint16(x)
	case int64:
		return uint16(x)
	case uint16:
		return x
	}
	return 0
}

// handlerFn matches mbserver's built-in function handlers.
type handlerFn func(*mbserver.Server, mbserver.Framer) ([]byte, *mbserver.Exception)

func buildHandlers(srv *mbserver.Server, fp *fault.Profile, exceptionCode string, store *pointstore.Store, tw *trace.Writer) map[uint8]handlerFn {
	return map[uint8]handlerFn{
		1:  wrapFault(mbserver.ReadCoils, fp, exceptionCode, tw, 1),
		2:  wrapFault(mbserver.ReadDiscreteInputs, fp, exceptionCode, tw, 2),
		3:  wrapFault(mbserver.ReadHoldingRegisters, fp, exceptionCode, tw, 3),
		4:  wrapFault(mbserver.ReadInputRegisters, fp, exceptionCode, tw, 4),
		5:  wrapFault(wrapWrite(mbserver.WriteSingleCoil, srv, store, tw), fp, exceptionCode, tw, 5),
		6:  wrapFault(wrapWrite(mbserver.WriteHoldingRegister, srv, store, tw), fp, exceptionCode, tw, 6),
		15: wrapFault(wrapWrite(mbserver.WriteMultipleCoils, srv, store, tw), fp, exceptionCode, tw, 15),
		16: wrapFault(wrapWrite(mbserver.WriteHoldingRegisters, srv, store, tw), fp, exceptionCode, tw, 16),
	}
}

// wrapFault gives every function code the same injected-fault semantics.
func wrapFault(inner handlerFn, fp *fault.Profile, exceptionCode string, tw *trace.Writer, code uint8) handlerFn {
	return func(s *mbserver.Server, frame mbserver.Framer) ([]byte, *mbserver.Exception) {
		switch fp.Guard(context.Background()) {
		case fault.Drop:
			ex := mbserver.Exception(exceptionCodeFromString(exceptionCode))
			tw.Emit(trace.Event{
				Event:        trace.KindResponse,
				Proto:        "modbus",
				FaultApplied: "drop",
				Extra:        map[string]any{"funcCode": int(code)},
			})
			return nil, &ex
		case fault.Exception:
			ex := mbserver.Exception(exceptionCodeFromString(exceptionCode))
			tw.Emit(trace.Event{
				Event:        trace.KindResponse,
				Proto:        "modbus",
				FaultApplied: "exception",
				Extra:        map[string]any{"funcCode": int(code), "exceptionCode": exceptionCode},
			})
			return nil, &ex
		case fault.Malform:
			tw.Emit(trace.Event{
				Event:        trace.KindResponse,
				Proto:        "modbus",
				FaultApplied: "malform",
				Extra:        map[string]any{"funcCode": int(code)},
			})
			return []byte{0xDE, 0xAD, 0xBE, 0xEF}, &mbserver.Success
		}
		return inner(s, frame)
	}
}

// wrapWrite mirrors the write-side handler: after the underlying write
// succeeds we push the new value into pointstore so HTTP /v1/points and the
// Modbus wire stay in sync.
func wrapWrite(inner handlerFn, srv *mbserver.Server, store *pointstore.Store, tw *trace.Writer) handlerFn {
	return func(s *mbserver.Server, frame mbserver.Framer) ([]byte, *mbserver.Exception) {
		resp, ex := inner(s, frame)
		if ex != nil && *ex != mbserver.Success {
			return resp, ex
		}
		for _, pt := range store.Snapshot() {
			fc, reg, err := parseAddress(pt.Address)
			if err != nil {
				continue
			}
			var newVal any
			switch fc {
			case 3, 6, 16:
				if int(reg) < len(srv.HoldingRegisters) {
					newVal = srv.HoldingRegisters[reg]
				}
			case 1, 5, 15:
				if int(reg) < len(srv.Coils) {
					newVal = srv.Coils[reg] != 0
				}
			default:
				continue
			}
			if newVal == nil || eq(pt.Value, newVal) {
				continue
			}
			store.Set(pt.Address, newVal)
			tw.Emit(trace.Event{
				Event:    trace.KindPointChanged,
				Proto:    "modbus",
				Address:  pt.Address,
				RID:      pt.StandardID,
				NewValue: newVal,
				Reason:   "wire_write",
			})
		}
		return resp, ex
	}
}

// eq compares two pointstore values for equality across the (int, uint16,
// float64, bool) spectrum we actually emit in sim.json / wrapWrite.
func eq(a, b any) bool {
	if a == nil || b == nil {
		return a == nil && b == nil
	}
	return fmt.Sprintf("%v", a) == fmt.Sprintf("%v", b)
}
