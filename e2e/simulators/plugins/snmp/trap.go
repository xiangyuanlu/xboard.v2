package snmp

import (
	"encoding/json"
	"fmt"
	"log/slog"
	"net"
	"net/http"
	"strconv"
	"strings"
	"time"

	"github.com/go-chi/chi/v5"
	"github.com/gosnmp/gosnmp"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// trapSpec is the wire shape for POST /v1/snmp/trap. Callers can override
// the target host:port; otherwise the plugin default is used.
type trapSpec struct {
	Target    string        `json:"target,omitempty"`
	Community string        `json:"community,omitempty"`
	EnterpriseOID string    `json:"enterprise_oid,omitempty"`
	Varbinds  []trapVarbind `json:"varbinds"`
}

type trapVarbind struct {
	OID   string `json:"oid"`
	Type  string `json:"type"`  // "int" | "string" | "float"
	Value any    `json:"value"`
}

// trapHandler returns a chi.Router with a single POST /v1/snmp/trap route.
func trapHandler(defaultTarget, defaultCommunity string, logger *slog.Logger, tw *trace.Writer) http.Handler {
	r := chi.NewRouter()
	r.Post("/trap", func(w http.ResponseWriter, req *http.Request) {
		var spec trapSpec
		if err := json.NewDecoder(req.Body).Decode(&spec); err != nil {
			http.Error(w, err.Error(), http.StatusBadRequest)
			return
		}
		if spec.Target == "" {
			spec.Target = defaultTarget
		}
		if spec.Community == "" {
			spec.Community = defaultCommunity
		}
		if err := sendTrap(spec, logger); err != nil {
			http.Error(w, err.Error(), http.StatusInternalServerError)
			return
		}
		tw.Emit(trace.Event{
			Event: trace.KindTrap,
			Proto: "snmp",
			Extra: map[string]any{
				"target":        spec.Target,
				"enterpriseOid": spec.EnterpriseOID,
				"varbindCount":  len(spec.Varbinds),
			},
		})
		w.WriteHeader(http.StatusAccepted)
		_, _ = w.Write([]byte(`{"sent":true}`))
	})
	return r
}

// sendTrap dials the target (host:port) and fires a single v2c trap.
// Target must be <host>:<port>; defaults are applied before this call.
func sendTrap(spec trapSpec, logger *slog.Logger) error {
	host, portStr, err := net.SplitHostPort(spec.Target)
	if err != nil {
		return fmt.Errorf("bad target %q: %w", spec.Target, err)
	}
	port, err := strconv.ParseUint(portStr, 10, 16)
	if err != nil {
		return fmt.Errorf("bad port %q: %w", portStr, err)
	}
	g := &gosnmp.GoSNMP{
		Target:    host,
		Port:      uint16(port),
		Community: spec.Community,
		Version:   gosnmp.Version2c,
		Timeout:   2 * time.Second,
		Retries:   0,
	}
	if err := g.Connect(); err != nil {
		return err
	}
	defer g.Conn.Close()

	var pdus []gosnmp.SnmpPDU
	for _, vb := range spec.Varbinds {
		pdu, err := encodeVarbind(vb)
		if err != nil {
			return err
		}
		pdus = append(pdus, pdu)
	}
	trap := gosnmp.SnmpTrap{Variables: pdus}
	if spec.EnterpriseOID != "" {
		trap.Enterprise = spec.EnterpriseOID
	}
	if _, err := g.SendTrap(trap); err != nil {
		return err
	}
	if logger != nil {
		logger.Info("snmp trap sent",
			"target", spec.Target,
			"varbinds", len(pdus),
		)
	}
	return nil
}

func encodeVarbind(vb trapVarbind) (gosnmp.SnmpPDU, error) {
	switch strings.ToLower(vb.Type) {
	case "int", "integer":
		n, _ := toInt(vb.Value)
		return gosnmp.SnmpPDU{Name: vb.OID, Type: gosnmp.Integer, Value: n}, nil
	case "string", "octet", "octetstring":
		s, _ := vb.Value.(string)
		return gosnmp.SnmpPDU{Name: vb.OID, Type: gosnmp.OctetString, Value: s}, nil
	case "float":
		var f float32
		switch x := vb.Value.(type) {
		case float64:
			f = float32(x)
		case float32:
			f = x
		case int:
			f = float32(x)
		}
		return gosnmp.SnmpPDU{Name: vb.OID, Type: gosnmp.OpaqueFloat, Value: f}, nil
	default:
		return gosnmp.SnmpPDU{}, fmt.Errorf("unsupported type %q", vb.Type)
	}
}
