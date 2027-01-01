//go:build linux || darwin || windows

package ipc

import (
	"errors"
	"log"
	"net"
)

// ErrPeer marks a socket whose other end could not be proven to be NoctWadePC.
var ErrPeer = errors.New("untrusted ipc peer")

// ConnectIPC dials NoctWadePC's RPC socket and exits when another process owns it.
func ConnectIPC(socketName string, expectedPid int) (net.Conn, error) {
	conn, err := Dial(socketName, expectedPid)
	if errors.Is(err, ErrPeer) {
		log.Fatalf("ipc: %v", err)
	}
	return conn, err
}
