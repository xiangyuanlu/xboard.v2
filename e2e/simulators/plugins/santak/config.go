package santak

// Config groups the knobs santak uses at startup.
type Config struct {
	Transport  string
	ListenAddr string
	Serial     string
	BaudRate   int
	ConfigPath string
}
