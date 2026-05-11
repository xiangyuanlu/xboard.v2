package lecs

import (
	"bufio"
	"context"
	"fmt"
	"io"
	"log/slog"
	"math"
	"net"
	"sort"
	"strings"
	"time"

	"go.bug.st/serial"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/serverutil"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// Start boots a LECS slave on TCP or serial. The server is deliberately
// forgiving: any malformed frame is logged and ignored, mirroring how a
// real UPS would simply discard bad traffic instead of NAK'ing.
func (p *lecsPlugin) Start(ctx context.Context, rt plugin.Runtime) error {
	if p.cfg.PointBytes <= 0 {
		p.cfg.PointBytes = 2
	}

	switch p.cfg.Transport {
	case "tcp":
		ln, err := net.Listen("tcp", p.cfg.ListenAddr)
		if err != nil {
			return fmt.Errorf("lecs listen tcp %s: %w", p.cfg.ListenAddr, err)
		}
		rt.Logger.Info("lecs listening", "transport", "tcp", "addr", ln.Addr().String(),
			"ver", fmt.Sprintf("0x%02X", p.cfg.Version), "addr_byte", fmt.Sprintf("0x%02X", p.cfg.Address))
		if rt.Control != nil {
			rt.Control.MarkProtocolReady()
			defer rt.Control.MarkProtocolNotReady()
		}
		return serverutil.AcceptLoop(ctx, ln, func(c net.Conn) {
			defer c.Close()
			serveConn(ctx, c, p.cfg, rt.Points, rt.Fault, rt.Trace, rt.Logger.With("remote", c.RemoteAddr().String()))
		})
	case "serial":
		if p.cfg.Serial == "" {
			return fmt.Errorf("lecs serial requires --serial <device>")
		}
		port, err := serial.Open(p.cfg.Serial, &serial.Mode{BaudRate: p.cfg.BaudRate})
		if err != nil {
			return fmt.Errorf("lecs serial %s: %w", p.cfg.Serial, err)
		}
		defer port.Close()
		rt.Logger.Info("lecs listening", "transport", "serial", "device", p.cfg.Serial)
		if rt.Control != nil {
			rt.Control.MarkProtocolReady()
			defer rt.Control.MarkProtocolNotReady()
		}
		serveConn(ctx, port, p.cfg, rt.Points, rt.Fault, rt.Trace, rt.Logger)
		return nil
	default:
		return fmt.Errorf("lecs: unknown transport %q", p.cfg.Transport)
	}
}

// serveConn reads frames from rw until the context is cancelled or the peer
// closes the connection. We read up to and including 0x0D, hand the buffer
// to Decode, consult fault/pointstore, and write a reply frame.
func serveConn(ctx context.Context, rw io.ReadWriter, cfg Config,
	store *pointstore.Store, fp *fault.Profile, tw *trace.Writer, logger *slog.Logger) {
	br := bufio.NewReader(rw)
	for {
		if ctx.Err() != nil {
			return
		}
		if conn, ok := rw.(net.Conn); ok && cfg.ReadTimeoutMS > 0 {
			_ = conn.SetReadDeadline(time.Now().Add(time.Duration(cfg.ReadTimeoutMS) * time.Millisecond))
		}
		raw, err := br.ReadBytes(EOI)
		if err != nil {
			if err == io.EOF {
				return
			}
			if ctx.Err() != nil {
				return
			}
			if isTimeout(err) {
				continue
			}
			logger.Debug("lecs: read error", "err", err)
			return
		}
		// Discard any bytes before SOI – real serial lines often have
		// noise between frames.
		if i := indexByte(raw, SOI); i > 0 {
			raw = raw[i:]
		}
		req, err := Decode(raw)
		if err != nil {
			logger.Warn("lecs: malformed request", "err", err, "frame", raw)
			continue
		}
		if req.Ver != byte(cfg.Version) || req.Addr != byte(cfg.Address) {
			logger.Debug("lecs: not for us", "want_ver", cfg.Version, "want_addr", cfg.Address,
				"got_ver", req.Ver, "got_addr", req.Addr)
			continue
		}

		addrKey := fmt.Sprintf("%02X/%02X", req.CID1, req.CID2)
		switch fp.Guard(ctx) {
		case fault.Drop:
			logger.Debug("lecs: drop (hang)")
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "lecs", Address: addrKey, FaultApplied: "drop"})
			continue
		case fault.Malform:
			// Reply with a checksum-broken frame; the driver's
			// unpack will reject it and treat it as "no response".
			bad := buildOK(cfg, req, nil)
			bad[len(bad)-2] ^= 0x01
			writeAll(rw, bad, logger)
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "lecs", Address: addrKey, FaultApplied: "malform"})
			continue
		case fault.Exception:
			writeAll(rw, buildException(cfg, req, 0x04), logger)
			tw.Emit(trace.Event{Event: trace.KindResponse, Proto: "lecs", Address: addrKey, FaultApplied: "exception"})
			continue
		}

		payload := encodePayload(cfg, req, store)
		writeAll(rw, buildOK(cfg, req, payload), logger)
		tw.Emit(trace.Event{
			Event:         trace.KindResponse,
			Proto:         "lecs",
			Address:       addrKey,
			ReturnedValue: string(payload),
		})
	}
}

// buildOK constructs the minimal "good" response: same VER/ADDR, CID1=0,
// RTN(=CID2)=0, LENGTH encodes data-bytes, checksum computed.
func buildOK(cfg Config, req Frame, data []byte) []byte {
	resp := Frame{
		Ver:  byte(cfg.Version),
		Addr: byte(cfg.Address),
		CID1: 0x00,
		CID2: 0x00,
		Data: data,
	}
	return resp.Encode()
}

// buildException mirrors buildOK but puts the RTN field at CID2. The real
// driver decodes RTN != 0 as a protocol error.
func buildException(cfg Config, req Frame, rtn byte) []byte {
	resp := Frame{
		Ver:  byte(cfg.Version),
		Addr: byte(cfg.Address),
		CID1: 0x00,
		CID2: rtn,
		Data: nil,
	}
	return resp.Encode()
}

// encodePayload walks the point store in address order and concatenates the
// ASCII-hex rendering of every point whose key begins with the request's
// (CID1,CID2) or (CID1,CID2,CMDINFO) tuple. Points are encoded as
// cfg.PointBytes big-endian bytes, i.e. 2*PointBytes ASCII hex chars.
//
// Address convention (matches e2e/tools/pointtable2xlsx/internal/sim.Doc):
//
//	<CID1 hex>/<CID2 hex>[/<cmdInfo>]
//
// CMDINFO in the request is the raw DATA segment. If the client sent one,
// points whose address ends in /<cmdInfo> are preferred; otherwise the
// CID1/CID2 prefix match wins.
func encodePayload(cfg Config, req Frame, store *pointstore.Store) []byte {
	prefix := fmt.Sprintf("%02X/%02X", req.CID1, req.CID2)
	fullKey := prefix
	if len(req.Data) > 0 {
		fullKey = prefix + "/" + string(req.Data)
	}

	var matches []pointstore.Point
	store.Range(func(p pointstore.Point) bool {
		if p.IsWrite {
			return true
		}
		if p.Address == fullKey ||
			strings.HasPrefix(p.Address, prefix+"/") && matchesCmdInfo(p.Address, prefix, string(req.Data)) {
			matches = append(matches, p)
		}
		return true
	})
	// Deterministic order by address.
	sort.Slice(matches, func(i, j int) bool { return matches[i].Address < matches[j].Address })

	width := cfg.PointBytes
	out := make([]byte, 0, len(matches)*width*2)
	for _, p := range matches {
		out = append(out, encodeValue(p.Value, width)...)
	}
	return out
}

// matchesCmdInfo implements the "cmdInfo filter" described in
// encodePayload. If the request carries no cmdInfo the caller accepts any
// point under the CID1/CID2 umbrella.
func matchesCmdInfo(addr, prefix, cmdInfo string) bool {
	suffix := strings.TrimPrefix(addr, prefix+"/")
	if cmdInfo == "" {
		return true
	}
	return suffix == cmdInfo
}

// encodeValue renders v as 2*width uppercase ASCII hex chars, big-endian.
// Unsupported shapes fall back to all-zeros; tests that rely on a specific
// value must use int/float/string.
func encodeValue(v any, width int) []byte {
	var n uint64
	switch x := v.(type) {
	case nil:
		n = 0
	case int:
		n = uint64(uint32(int32(x)))
	case int64:
		n = uint64(uint32(int32(x)))
	case float64:
		n = uint64(uint32(int32(math.Round(x))))
	case float32:
		n = uint64(uint32(int32(math.Round(float64(x)))))
	case bool:
		if x {
			n = 1
		}
	case string:
		// allow callers to hand-craft exact hex strings
		s := strings.ToUpper(x)
		if len(s) != width*2 {
			return []byte(strings.Repeat("0", width*2))
		}
		for _, c := range s {
			if !(c >= '0' && c <= '9' || c >= 'A' && c <= 'F') {
				return []byte(strings.Repeat("0", width*2))
			}
		}
		return []byte(s)
	default:
		n = 0
	}
	mask := uint64(1)<<(width*8) - 1
	n &= mask
	out := make([]byte, width*2)
	for i := width - 1; i >= 0; i-- {
		b := byte(n & 0xFF)
		hex2(out[i*2:], b)
		n >>= 8
	}
	return out
}

// writeAll swallows short-writes (reports via logger) so an errored connection
// can be noticed and dropped on the next iteration of the read loop.
func writeAll(rw io.Writer, buf []byte, logger *slog.Logger) {
	if _, err := rw.Write(buf); err != nil {
		logger.Debug("lecs: write failed", "err", err)
	}
}

// indexByte is a thin helper (avoids importing bytes for one call).
func indexByte(src []byte, c byte) int {
	for i, b := range src {
		if b == c {
			return i
		}
	}
	return -1
}

// isTimeout returns true when err is a net.Error indicating a read deadline
// fired. Used to keep the read loop alive when no frames arrive in the
// per-frame window.
func isTimeout(err error) bool {
	ne, ok := err.(net.Error)
	return ok && ne.Timeout()
}
