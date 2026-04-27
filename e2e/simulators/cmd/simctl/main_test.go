package main

import (
	"context"
	"os"
	"path/filepath"
	"testing"

	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
)

type fakePlugin struct {
	name  string
	value string
}

type plainPlugin struct {
	name  string
	value string
}

func (p *fakePlugin) Name() string { return p.name }
func (p *plainPlugin) Name() string { return p.name }

func (p *fakePlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.value, "value", "default", "test value")
}

func (p *plainPlugin) BindFlags(cmd *cobra.Command) {
	cmd.Flags().StringVar(&p.value, "value", "default", "test value")
}

func (p *fakePlugin) Start(_ context.Context, _ plugin.Runtime) error { return nil }
func (p *plainPlugin) Start(_ context.Context, _ plugin.Runtime) error { return nil }

func (p *fakePlugin) LoadConfigFile(path string) error {
	raw, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	p.value = string(raw)
	return nil
}

func mustTempFile(t *testing.T, body string) string {
	t.Helper()
	dir := t.TempDir()
	path := filepath.Join(dir, "x.yaml")
	if err := os.WriteFile(path, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestApplyConfigFileReappliesCLIOverrides(t *testing.T) {
	p := &fakePlugin{name: "fake"}
	var sf sharedFlags
	cmd := &cobra.Command{Use: "fake"}
	cmd.Flags().StringVar(&sf.configFile, "config-file", "", "config file")
	cmd.Flags().StringVar(&sf.simJSON, "points", "", "points")
	p.BindFlags(cmd)

	path := mustTempFile(t, "yaml")
	if err := cmd.ParseFlags([]string{"--config-file", path, "--value", "cli"}); err != nil {
		t.Fatal(err)
	}
	if err := applyConfigFile(cmd, p, path); err != nil {
		t.Fatal(err)
	}
	if p.value != "cli" {
		t.Fatalf("value=%q, want cli", p.value)
	}
}

func TestApplyConfigFileRejectsUnsupportedPlugin(t *testing.T) {
	plain := &plainPlugin{name: "plain"}
	var sf sharedFlags
	cmd := &cobra.Command{Use: "plain"}
	cmd.Flags().StringVar(&sf.configFile, "config-file", "", "config file")
	cmd.Flags().StringVar(&sf.simJSON, "points", "", "points")
	plain.BindFlags(cmd)

	path := mustTempFile(t, "yaml")
	if err := cmd.ParseFlags([]string{"--config-file", path}); err != nil {
		t.Fatal(err)
	}
	if err := applyConfigFile(cmd, plain, path); err == nil {
		t.Fatal("expected unsupported plugin error")
	}
}
