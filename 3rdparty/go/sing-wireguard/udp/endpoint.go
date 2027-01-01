package udp

import (
	"net"
	"net/netip"
	"slices"
	"sync"

	"github.com/sagernet/sing-wireguard"
	"github.com/sagernet/sing/common/buf"
	E "github.com/sagernet/sing/common/exceptions"
	M "github.com/sagernet/sing/common/metadata"
)

type endpoint struct {
	transport *Transport
	address   M.Socksaddr
	reserved  [3]byte
	batch     packetBatch

	access     sync.Mutex
	generation uint64
	roaming    M.Socksaddr
	local      packetInfo
	initiated  bool
	opening    bool
	attempt    uint64
	known      M.Socksaddr
	lookup     *lookup
}

type source struct {
	binding  *binding
	socket   *Socket
	address  M.Socksaddr
	local    packetInfo
	reserved [3]byte
}

func (s *source) Identity() []byte {
	identity, _ := netip.AddrPortFrom(s.address.Addr.WithZone(""), s.address.Port).MarshalBinary()
	return identity
}

func (s *source) Reply(packet *buf.Buffer) error {
	if s.reserved != [3]byte{} {
		copy(packet.Bytes()[1:4], s.reserved[:])
	}
	size := packet.Len()
	err := s.socket.batch.write(s.socket, []*buf.Buffer{packet}, s.address, s.local)
	if err == nil && s.binding.options.OnActivity != nil {
		s.binding.options.OnActivity(false, size, int64(size))
	}
	return err
}

func (e *endpoint) Authenticated(remote wireguard.Source) {
	s := remote.(*source)
	e.access.Lock()
	defer e.access.Unlock()
	if e.transport.current.Load() != s.binding {
		return
	}
	if e.roaming != s.address {
		if e.roaming.IsValid() {
			e.transport.options.Logger.Trace("WireGuard peer endpoint changed from ", e.roaming, " to ", s.address)
		} else if e.address != s.address {
			e.transport.options.Logger.Trace("learned WireGuard peer endpoint ", s.address)
		}
	}
	e.generation = s.binding.generation
	e.roaming = s.address
	if !s.socket.handshake {
		e.local = s.local
	}
	e.initiated = false
	e.known = s.address
	e.lookup = nil
}

func (e *endpoint) Send(packets []*buf.Buffer) error {
	return e.send(packets, false)
}

func (e *endpoint) SendInitiation(packet *buf.Buffer) error {
	return e.send([]*buf.Buffer{packet}, true)
}

func (e *endpoint) send(packets []*buf.Buffer, initiation bool) error {
	e.access.Lock()
	b := e.transport.current.Load()
	if b == nil {
		e.access.Unlock()
		buf.ReleaseMulti(packets)
		return net.ErrClosed
	}
	if e.generation != b.generation && !initiation && e.transport.options.Prelude != nil {
		// Only a handshake may open the flow.
		e.access.Unlock()
		buf.ReleaseMulti(packets)
		return nil
	}
	if e.generation != b.generation || initiation && e.initiated {
		if e.address.IsValid() {
			e.roaming = M.Socksaddr{}
		}
		e.local = packetInfo{}
		if e.generation != b.generation {
			e.lookup = nil
			e.generation = b.generation
		}
	}
	retry := e.initiated
	opening := e.opening
	if initiation {
		e.initiated = true
		e.attempt++
	}
	e.opening = initiation && e.transport.options.HandshakeDetour != nil
	destination, local := e.roaming, e.local
	if !destination.IsValid() {
		destination = e.address
	}
	// Behind a detour, the domain of a single peer is up to the detour.
	resolve := destination.IsDomain() && !b.remote.IsDomain()
	if resolve && (e.lookup == nil || initiation && e.lookup.finished()) {
		e.lookup = e.transport.resolve(b.ctx, destination)
	}
	lookup, known, attempt := e.lookup, e.known, e.attempt
	e.access.Unlock()
	if !destination.IsValid() {
		buf.ReleaseMulti(packets)
		return E.New("no WireGuard endpoint")
	}
	if initiation && b.remote.IsValid() {
		b.renew(retry)
	}
	if e.reserved != [3]byte{} {
		for _, packet := range packets {
			copy(packet.Bytes()[1:4], e.reserved[:])
		}
	}
	if !resolve {
		if initiation {
			return e.sendInitiation(b, packets, destination, local)
		}
		if opening {
			packets = e.transport.withPrelude(packets)
		}
		return b.send(&e.batch, packets, destination, local)
	}
	if initiation {
		return e.sendUnresolved(b, packets[0], known, lookup, attempt)
	}
	if !known.IsValid() || lookup.finished() {
		addresses, err := lookup.wait()
		if err == nil && !slices.Contains(addresses, known) {
			known = addresses[0]
		} else if !known.IsValid() {
			buf.ReleaseMulti(packets)
			return err
		}
	}
	if opening {
		packets = e.transport.withPrelude(packets)
	}
	return b.send(&e.batch, packets, known, packetInfo{})
}

func (e *endpoint) sendInitiation(b *binding, packets []*buf.Buffer, destination M.Socksaddr, local packetInfo) error {
	if b.options.HandshakeDetour != nil {
		return b.sendHandshake(packets, destination)
	}
	return b.send(&e.batch, e.transport.withPrelude(packets), destination, local)
}

// sendUnresolved tries the last known address without waiting for the lookup, which may itself
// depend on the tunnel.
func (e *endpoint) sendUnresolved(b *binding, packet *buf.Buffer, known M.Socksaddr, lookup *lookup, attempt uint64) error {
	defer packet.Release()
	send := func(destination M.Socksaddr) error {
		return e.sendInitiation(b, []*buf.Buffer{packet.ToOwned()}, destination, packetInfo{})
	}
	var sent bool
	if known.IsValid() {
		sent = send(known) == nil
	}
	addresses, err := lookup.wait()
	if err != nil {
		return err
	}
	e.access.Lock()
	superseded := !e.initiated || e.attempt != attempt
	e.access.Unlock()
	if superseded {
		return nil
	}
	for _, address := range addresses {
		if address != known {
			err = send(address)
			sent = sent || err == nil
		}
	}
	if sent {
		return nil
	}
	return err
}

func (t *Transport) withPrelude(initiation []*buf.Buffer) []*buf.Buffer {
	if t.options.Prelude == nil {
		return initiation
	}
	var packets []*buf.Buffer
	for _, packet := range t.options.Prelude() {
		packets = append(packets, buf.As(packet))
	}
	return append(packets, initiation...)
}
