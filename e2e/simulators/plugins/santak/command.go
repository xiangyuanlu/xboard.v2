package santak

import (
	"bytes"
	"fmt"
	"os"
	"strings"
	"text/template"

	"gopkg.in/yaml.v3"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

// Command is the yaml representation of one santak command template loaded
// at start time. See examples/santak.yaml for the canonical format.
type Command struct {
	ID           string `yaml:"id"`
	ResponseHead string `yaml:"response_head"`
	ResponseTail string `yaml:"response_tail"`
	// Body is a text/template string. The following helpers are available:
	//
	//	{{.Point "Q1/0"}}      – raw point value by address
	//	{{.PointAt 0 2}}       – equivalent to .Point "Q1/2" where
	//	                          "Q1" is the command id of the current
	//	                          command; useful when test-point codes are
	//	                          numeric.
	//	{{.FaultBits}}         – raw string stored at point "<cmdID>/status"
	//	                          if present, allowing tests to inject status
	//	                          bits via PUT /v1/points/<cmdID>/status
	Body string `yaml:"body"`
}

// Config is the YAML shape passed in via --config.
type CommandConfig struct {
	Commands []Command `yaml:"commands"`
}

// LoadCommands reads a YAML file. An empty path returns a built-in Q1+F
// preset so demos and tests don't need a config file on disk.
func LoadCommands(path string) ([]Command, error) {
	if path == "" {
		return defaultCommands(), nil
	}
	raw, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("santak: read %s: %w", path, err)
	}
	var cfg CommandConfig
	if err := yaml.Unmarshal(raw, &cfg); err != nil {
		return nil, fmt.Errorf("santak: parse %s: %w", path, err)
	}
	if len(cfg.Commands) == 0 {
		return nil, fmt.Errorf("santak: config %s has no commands", path)
	}
	return cfg.Commands, nil
}

// defaultCommands returns Q1 (status query) and F (rated values) presets that
// mirror MEGA-tec compatible UPS documentation. Every placeholder reads from
// a concrete address so tests can seed values via the /v1/points API.
func defaultCommands() []Command {
	return []Command{
		{
			ID:           "Q1",
			ResponseHead: "(",
			ResponseTail: "\r",
			Body: `{{.Point "Q1/0"}} {{.Point "Q1/1"}} {{.Point "Q1/2"}} {{.Point "Q1/3"}} ` +
				`{{.Point "Q1/4"}} {{.Point "Q1/5"}} {{.Point "Q1/6"}} {{.FaultBits}}`,
		},
		{
			ID:           "F",
			ResponseHead: "#",
			ResponseTail: "\r",
			Body: `{{.Point "F/0"}} {{.Point "F/1"}} {{.Point "F/2"}} {{.Point "F/3"}}`,
		},
	}
}

// renderContext is the struct exposed to text/template. Keep the field names
// stable – they're part of the config contract.
type renderContext struct {
	cmdID string
	store *pointstore.Store
}

// Point returns the string representation of the point at addr, or an empty
// string if the address is unknown.
func (c renderContext) Point(addr string) string {
	p, ok := c.store.Get(addr)
	if !ok {
		return ""
	}
	return valueToString(p.Value)
}

// FaultBits is a convenience shortcut for .Point "<cmdID>/status".
func (c renderContext) FaultBits() string {
	p, ok := c.store.Get(c.cmdID + "/status")
	if !ok {
		return "00000000"
	}
	return valueToString(p.Value)
}

// valueToString stringifies sim.json values, formatting floats with a
// five-character fixed-point representation matching Q1 MEGA-tec output.
func valueToString(v any) string {
	switch x := v.(type) {
	case nil:
		return ""
	case string:
		return x
	case float64:
		return fmt.Sprintf("%05.1f", x)
	case float32:
		return fmt.Sprintf("%05.1f", x)
	case int:
		return fmt.Sprintf("%d", x)
	case int64:
		return fmt.Sprintf("%d", x)
	case bool:
		if x {
			return "1"
		}
		return "0"
	}
	return fmt.Sprint(v)
}

// renderResponse materialises the command response (without applying fault
// guards – the caller wraps this).
func renderResponse(cmd Command, store *pointstore.Store) ([]byte, error) {
	tpl, err := template.New(cmd.ID).Parse(cmd.Body)
	if err != nil {
		return nil, fmt.Errorf("santak: parse template for %s: %w", cmd.ID, err)
	}
	var body bytes.Buffer
	if err := tpl.Execute(&body, renderContext{cmdID: cmd.ID, store: store}); err != nil {
		return nil, fmt.Errorf("santak: render %s: %w", cmd.ID, err)
	}
	return []byte(cmd.ResponseHead + body.String() + unescapeCR(cmd.ResponseTail)), nil
}

// unescapeCR lets YAML authors write "\r" literally while keeping the field
// single-line ASCII. Matches xboard's <cr> convention in santak_packet.cpp.
func unescapeCR(s string) string {
	s = strings.ReplaceAll(s, "<cr>", "\r")
	s = strings.ReplaceAll(s, `\r`, "\r")
	return s
}
