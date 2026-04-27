package snmp

import (
	"context"
	"fmt"
	"log/slog"
	"strconv"
	"strings"

	"github.com/gosnmp/gosnmp"
	gosnmpserver "github.com/slayercat/GoSNMPServer"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

type snmpCodec struct {
	asn    gosnmp.Asn1BER
	wrap   func(any) any
	unwrap func(any) (any, error)
}

// Start boots the SNMP agent and mounts /v1/snmp/trap on the shared control
// server.
func (p *snmpPlugin) Start(ctx context.Context, rt plugin.Runtime) error {
	readCommunity, writeCommunity := p.communities()
	p.mu.Lock()
	p.mergedRW = readCommunity == writeCommunity
	subLogger := gosnmpserver.NewDiscardLogger()
	if p.mergedRW {
		p.readSub = &gosnmpserver.SubAgent{
			CommunityIDs:        []string{readCommunity},
			Logger:              subLogger,
			UserErrorMarkPacket: true,
		}
		p.writeSub = nil
	} else {
		p.readSub = &gosnmpserver.SubAgent{
			CommunityIDs:        []string{readCommunity},
			Logger:              subLogger,
			UserErrorMarkPacket: true,
		}
		p.writeSub = &gosnmpserver.SubAgent{
			CommunityIDs:        []string{writeCommunity},
			Logger:              subLogger,
			UserErrorMarkPacket: true,
		}
	}
	p.mu.Unlock()
	if err := p.syncPointstore(rt.Points, rt.Fault, rt.Logger, rt.Trace); err != nil {
		return err
	}

	subAgents := []*gosnmpserver.SubAgent{p.readSub}
	if p.writeSub != nil {
		subAgents = append(subAgents, p.writeSub)
	}
	master := gosnmpserver.MasterAgent{
		Logger:    gosnmpserver.NewDiscardLogger(),
		SubAgents: subAgents,
	}
	server := gosnmpserver.NewSNMPServer(master)

	if err := server.ListenUDP("udp", p.cfg.ListenAddr); err != nil {
		return fmt.Errorf("snmp listen udp %s: %w", p.cfg.ListenAddr, err)
	}
	rt.Logger.Info("snmp listening",
		"addr", p.cfg.ListenAddr,
		"read_community", readCommunity,
		"write_community", writeCommunity,
	)

	if rt.Control != nil {
		rt.Control.Mount("/v1/snmp", trapHandler(p.cfg.TrapTarget, readCommunity, rt.Logger, rt.Trace))
		rt.Control.SetPointSyncer(func() error {
			return p.syncPointstore(rt.Points, rt.Fault, rt.Logger, rt.Trace)
		})
		rt.Control.MarkProtocolReady()
		defer rt.Control.MarkProtocolNotReady()
	}

	serveErr := make(chan error, 1)
	go func() { serveErr <- server.ServeForever() }()

	select {
	case <-ctx.Done():
		server.Shutdown()
		return nil
	case err := <-serveErr:
		return err
	}
}

func (p *snmpPlugin) communities() (string, string) {
	read := strings.TrimSpace(p.cfg.ReadCommunity)
	write := strings.TrimSpace(p.cfg.WriteCommunity)
	legacy := strings.TrimSpace(p.cfg.Community)
	if read == "" {
		if legacy != "" {
			read = legacy
		} else {
			read = "public"
		}
	}
	if write == "" {
		if legacy != "" {
			write = legacy
		} else {
			write = read
		}
	}
	return read, write
}

func (p *snmpPlugin) syncPointstore(store *pointstore.Store, fp *fault.Profile, logger *slog.Logger, tw *trace.Writer) error {
	p.mu.Lock()
	defer p.mu.Unlock()
	if p.readSub == nil {
		return nil
	}
	p.readSub.OIDs = buildOIDItems(store, fp, logger, tw, p.mergedRW)
	if err := p.readSub.SyncConfig(); err != nil {
		return err
	}
	if p.writeSub != nil {
		p.writeSub.OIDs = buildOIDItems(store, fp, logger, tw, true)
		if err := p.writeSub.SyncConfig(); err != nil {
			return err
		}
	}
	return nil
}

// buildOIDItems turns every .sim.json point whose address is an OID string
// into a PDUValueControlItem backed by pointstore.
func buildOIDItems(store *pointstore.Store, fp *fault.Profile, logger *slog.Logger, tw *trace.Writer, allowSet bool) []*gosnmpserver.PDUValueControlItem {
	out := make([]*gosnmpserver.PDUValueControlItem, 0, store.Len())
	for _, pt := range store.Snapshot() {
		if !looksLikeOID(pt.Address) {
			logger.Debug("snmp: skipping non-OID address", "addr", pt.Address)
			continue
		}
		addr := pt.Address
		rid := pt.StandardID
		codec := codecForValue(pt.Value)
		item := &gosnmpserver.PDUValueControlItem{
			OID:  addr,
			Type: codec.asn,
			OnGet: func() (any, error) {
				switch fp.Guard(context.Background()) {
				case fault.Drop:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "drop"})
					return nil, fmt.Errorf("injected drop")
				case fault.Exception:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "exception"})
					return nil, fmt.Errorf("injected exception")
				case fault.Malform:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "malform"})
					return nil, fmt.Errorf("injected malformed response")
				}
				current, ok := store.Get(addr)
				if !ok || current.Value == nil {
					return codec.wrap(nil), nil
				}
				return codec.wrap(current.Value), nil
			},
			Document: fmt.Sprintf("%s (%s)", pt.StandardID, pt.StandardName),
		}
		if allowSet && pt.IsWrite {
			item.OnSet = func(value any) error {
				switch fp.Guard(context.Background()) {
				case fault.Drop:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "drop"})
					return fmt.Errorf("injected drop")
				case fault.Exception:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "exception"})
					return fmt.Errorf("injected exception")
				case fault.Malform:
					tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "snmp", Address: addr, RID: rid, FaultApplied: "malform"})
					return fmt.Errorf("injected malformed set")
				}
				next, err := codec.unwrap(value)
				if err != nil {
					return err
				}
				store.Set(addr, next)
				tw.Emit(trace.Event{
					Event:    trace.KindPointChanged,
					Proto:    "snmp",
					Address:  addr,
					RID:      rid,
					NewValue: next,
					Reason:   "snmp_set",
				})
				return nil
			}
		}
		out = append(out, item)
	}
	return out
}

// looksLikeOID is intentionally permissive: any dot-separated decimal
// sequence qualifies.
func looksLikeOID(s string) bool {
	if s == "" || strings.ContainsAny(s, "/") {
		return false
	}
	for _, r := range s {
		if r != '.' && (r < '0' || r > '9') {
			return false
		}
	}
	return strings.Contains(s, ".")
}

func codecForValue(v any) snmpCodec {
	switch x := v.(type) {
	case bool:
		_ = x
		return snmpCodec{
			asn: gosnmp.Integer,
			wrap: func(a any) any {
				n, _ := toInt(a)
				return gosnmpserver.Asn1IntegerWrap(n)
			},
			unwrap: func(a any) (any, error) {
				n, ok := toInt(a)
				if !ok {
					return nil, fmt.Errorf("snmp: cannot coerce %T to bool/integer", a)
				}
				return n != 0, nil
			},
		}
	case float64:
		if x == float64(int64(x)) && x >= -2147483648 && x <= 2147483647 {
			return snmpCodec{
				asn: gosnmp.Integer,
				wrap: func(a any) any {
					n, _ := toInt(a)
					return gosnmpserver.Asn1IntegerWrap(n)
				},
				unwrap: func(a any) (any, error) {
					n, ok := toInt(a)
					if ok {
						return n, nil
					}
					return nil, fmt.Errorf("snmp: cannot coerce %T to integer", a)
				},
			}
		}
		return snmpCodec{
			asn: gosnmp.OpaqueFloat,
			wrap: func(a any) any {
				f, _ := toFloat32(a)
				return gosnmpserver.Asn1OpaqueFloatWrap(f)
			},
			unwrap: func(a any) (any, error) {
				f, ok := toFloat32(a)
				if !ok {
					return nil, fmt.Errorf("snmp: cannot coerce %T to float", a)
				}
				return float64(f), nil
			},
		}
	case int, int32, int64:
		return snmpCodec{
			asn: gosnmp.Integer,
			wrap: func(a any) any {
				n, _ := toInt(a)
				return gosnmpserver.Asn1IntegerWrap(n)
			},
			unwrap: func(a any) (any, error) {
				n, ok := toInt(a)
				if ok {
					return n, nil
				}
				return nil, fmt.Errorf("snmp: cannot coerce %T to integer", a)
			},
		}
	case string:
		if _, err := strconv.ParseFloat(x, 64); err == nil {
			return snmpCodec{
				asn: gosnmp.OpaqueFloat,
				wrap: func(a any) any {
					f, _ := toFloat32(a)
					return gosnmpserver.Asn1OpaqueFloatWrap(f)
				},
				unwrap: func(a any) (any, error) {
					f, ok := toFloat32(a)
					if ok {
						return float64(f), nil
					}
					return nil, fmt.Errorf("snmp: cannot coerce %T to float", a)
				},
			}
		}
		return snmpCodec{
			asn: gosnmp.OctetString,
			wrap: func(a any) any {
				s, _ := toString(a)
				return gosnmpserver.Asn1OctetStringWrap(s)
			},
			unwrap: func(a any) (any, error) {
				s, ok := toString(a)
				if ok {
					return s, nil
				}
				return nil, fmt.Errorf("snmp: cannot coerce %T to string", a)
			},
		}
	default:
		return snmpCodec{
			asn: gosnmp.Integer,
			wrap: func(a any) any {
				n, _ := toInt(a)
				return gosnmpserver.Asn1IntegerWrap(n)
			},
			unwrap: func(a any) (any, error) {
				n, ok := toInt(a)
				if ok {
					return n, nil
				}
				return nil, fmt.Errorf("snmp: cannot coerce %T to integer", a)
			},
		}
	}
}

func toInt(v any) (int, bool) {
	switch x := v.(type) {
	case int:
		return x, true
	case int32:
		return int(x), true
	case int64:
		return int(x), true
	case uint:
		return int(x), true
	case uint32:
		return int(x), true
	case uint64:
		return int(x), true
	case float32:
		return int(x), true
	case float64:
		return int(x), true
	case bool:
		if x {
			return 1, true
		}
		return 0, true
	}
	return 0, false
}

func toFloat32(v any) (float32, bool) {
	switch x := v.(type) {
	case float32:
		return x, true
	case float64:
		return float32(x), true
	case int:
		return float32(x), true
	case int32:
		return float32(x), true
	case int64:
		return float32(x), true
	case uint:
		return float32(x), true
	case uint32:
		return float32(x), true
	case uint64:
		return float32(x), true
	case string:
		f, err := strconv.ParseFloat(x, 32)
		if err != nil {
			return 0, false
		}
		return float32(f), true
	}
	return 0, false
}

func toString(v any) (string, bool) {
	switch x := v.(type) {
	case string:
		return x, true
	case []byte:
		return string(x), true
	}
	return "", false
}
