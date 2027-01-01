package wireguard

import (
	"bytes"
	"sync/atomic"
)

const defaultWindow = 500

// window is the largest datagram seen between a peer and its current address.
type window struct {
	size    atomic.Int32
	address []byte
}

func newWindow() *window {
	w := new(window)
	w.size.Store(defaultWindow)
	return w
}

func (w *window) follow(address []byte) {
	if !bytes.Equal(address, w.address) {
		w.address = address
		w.size.Store(defaultWindow)
	}
}

func (w *window) observe(size int) {
	for {
		current := w.size.Load()
		if current >= int32(size) || w.size.CompareAndSwap(current, int32(size)) {
			return
		}
	}
}

func (w *window) load() int {
	if w == nil {
		return defaultWindow
	}
	return int(w.size.Load())
}

func (p *Peer[T]) learn(source Source) {
	p.options.Endpoint.Authenticated(source)
	if p.window != nil {
		p.window.follow(source.Identity())
	}
}
