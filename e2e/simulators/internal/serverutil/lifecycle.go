// Package serverutil holds small helpers shared by every plugin (context +
// signal wiring, graceful-close helpers) to keep the plugin files focused on
// protocol logic.
package serverutil

import (
	"context"
	"errors"
	"net"
)

// AcceptLoop runs a classic Accept/handle goroutine loop. It returns when
// ctx is cancelled (after closing ln to unblock Accept) or when ln.Accept
// fails for a reason other than "use of closed network connection".
func AcceptLoop(ctx context.Context, ln net.Listener, handle func(net.Conn)) error {
	go func() {
		<-ctx.Done()
		_ = ln.Close()
	}()
	for {
		conn, err := ln.Accept()
		if err != nil {
			if ctx.Err() != nil {
				return nil
			}
			if errors.Is(err, net.ErrClosed) {
				return nil
			}
			return err
		}
		go handle(conn)
	}
}
