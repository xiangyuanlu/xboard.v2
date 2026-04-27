package fault

import "os"

// defaultExit is a var so tests that cannot use SetExitFunc (e.g. running
// inside a goroutine started before Profile creation) can still swap it.
var defaultExit = os.Exit
