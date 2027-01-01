package udp

import (
	"cmp"
	"context"
	"net"
	"net/netip"
	"runtime"
	"sync"
	"sync/atomic"
	"time"

	"github.com/sagernet/sing-wireguard"
	"github.com/sagernet/sing/common/buf"
	"github.com/sagernet/sing/common/bufio"
	E "github.com/sagernet/sing/common/exceptions"
	"github.com/sagernet/sing/common/logger"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

type Device interface {
	MTU() int
	Framing() wireguard.Framing
	Receive([]wireguard.Datagram)
	RetryHandshakes()
}

type Options struct {
	Device            Device
	Logger            logger.Logger
	FrontHeadroom     int
	UDPListener       Listener
	UDPDetour         N.Dialer
	Connected         bool
	OnListenerError   func(context.Context, error)
	OnSelectionChange func(context.Context)
	Lookup            func(context.Context, string) ([]netip.Addr, error)
	OnActivity        func(inbound bool, firstSize int, total int64)

	// HandshakeDetour carries the handshakes this side initiates, while everything else goes through UDPListener.
	// The peer follows the first packet after a handshake to the address of the listener.
	HandshakeDetour N.Dialer

	// Prelude returns the packets to send ahead of every handshake initiation, or with a HandshakeDetour ahead of
	// the first direct packet after one.
	Prelude func() [][]byte
	// NewOpener returns a packet to send ahead of the first one to an address from a socket.
	// It is not used behind a detour.
	NewOpener func() []byte
	// MaxPacketSize is the size of the largest packet that Prelude or NewOpener returns.
	MaxPacketSize int
}

const (
	silentFlowTimeout = 15 * time.Second
	redialInterval    = time.Second
)

type socketMode uint8

const (
	modeListen socketMode = iota
	modeConnected
	modeDetour
)

type Transport struct {
	options     Options
	readOptions N.ReadWaitOptions
	mode        socketMode
	peers       int
	remote      M.Socksaddr
	framed      bool
	hasReserved atomic.Bool
	current     atomic.Pointer[binding]
	generation  uint64
	readers     sync.WaitGroup
}

type binding struct {
	*Transport
	ctx        context.Context
	cancel     context.CancelFunc
	mode       socketMode
	generation uint64
	sockets    [2]*Socket
	dialAccess sync.Mutex

	handshakeAccess sync.Mutex
	handshakeFlows  map[M.Socksaddr]*handshakeFlow

	// remote is the address of the only peer behind a detour.
	remote M.Socksaddr
	dialed time.Time
}

func NewTransport(options Options) *Transport {
	mtu := max(1500, options.Device.MTU()) + wireguard.HeaderSize + wireguard.Tailroom
	framing := options.Device.Framing()
	if framing != nil {
		mtu += max(
			framing.Headroom(wireguard.MessageInitiation), framing.Headroom(wireguard.MessageResponse),
			framing.Headroom(wireguard.MessageCookieReply), framing.Headroom(wireguard.MessageTransport),
		)
	}
	t := &Transport{
		options: options,
		framed:  framing != nil,
		readOptions: N.ReadWaitOptions{
			MTU:           max(mtu, options.MaxPacketSize),
			FrontHeadroom: max(0, options.FrontHeadroom-wireguard.HeaderSize),
		},
	}
	if options.UDPDetour != nil {
		t.mode = modeDetour
	} else if options.UDPListener == nil {
		t.options.UDPListener = systemListener{}
	}
	return t
}

func (t *Transport) Endpoint(address M.Socksaddr, reserved [3]byte) wireguard.Endpoint {
	if t.framed {
		reserved = [3]byte{}
	}
	if reserved != [3]byte{} {
		t.hasReserved.Store(true)
	}
	canConnect := runtime.GOOS == "darwin" || (runtime.GOOS == "linux" || runtime.GOOS == "android") && t.options.Connected
	t.peers++
	if t.mode == modeDetour {
		t.remote = M.Socksaddr{}
		if t.peers == 1 {
			t.remote = address
		}
	} else if canConnect {
		// A connected socket is replaced after an error, which opens a flow without the prelude.
		if t.peers == 1 && address.IsIP() && t.options.Prelude == nil {
			t.mode = modeConnected
		} else {
			t.mode = modeListen
		}
	}
	e := &endpoint{transport: t, address: address, reserved: reserved}
	if t.mode != modeDetour {
		e.batch.newOpener = t.options.NewOpener
	}
	return e
}

func (t *Transport) Bound() bool {
	return t.current.Load() != nil
}

func (t *Transport) Bind(ctx context.Context, port uint16) (uint16, error) {
	t.Unbind()
	ctx, cancel := context.WithCancel(ctx)
	t.generation++
	b := &binding{Transport: t, ctx: ctx, cancel: cancel, mode: t.mode, generation: t.generation, remote: t.remote}
	if b.mode == modeConnected && port != 0 {
		b.mode = modeListen
	}
	if b.mode != modeListen {
		t.current.Store(b)
		if b.mode == modeDetour {
			t.options.Logger.Debug("using UDP detour")
		} else {
			t.options.Logger.Debug("using connected UDP transport")
		}
		return 0, nil
	}
	listener := t.options.UDPListener
	sockets, errs := listenPair(ctx, listener, port, t.readOptions, t.options.OnSelectionChange)
	for index, err := range errs {
		if err == nil || E.IsMulti(err, errFamilyUnsupported) {
			continue
		}
		if index == 1 && sockets[0] != nil && !E.IsMulti(err, errPortInUse) {
			continue
		}
		cancel()
		closePair(sockets)
		return 0, err
	}
	sockets, err := acceptPair(ctx, listener, t.options.Logger, sockets, errs, t.readOptions)
	if err != nil {
		cancel()
		return 0, err
	}
	for index, socket := range sockets {
		if socket == nil || socket.native == nil {
			continue
		}
		err = socket.native.enableSticky(index == 1)
		if err != nil {
			cancel()
			closePair(sockets)
			return 0, err
		}
	}
	b.sockets = sockets
	t.current.Store(b)
	for index, socket := range b.sockets {
		if socket != nil {
			socket.StartReaders(&t.readers, func(socket *Socket) { b.receive(index, socket) })
		}
	}
	port = cmp.Or(sockets[0].LocalPort(), sockets[1].LocalPort())
	t.options.Logger.Debug("listening on UDP port ", port)
	return port, nil
}

func (t *Transport) Unbind() {
	b := t.current.Swap(nil)
	if b == nil {
		return
	}
	b.cancel()
	b.dialAccess.Lock()
	closePair(b.sockets)
	b.dialAccess.Unlock()
	b.handshakeAccess.Lock()
	b.handshakeFlows = nil
	b.handshakeAccess.Unlock()
}

func (t *Transport) Close() error {
	t.Unbind()
	t.readers.Wait()
	return nil
}

func (b *binding) dial(index int, destination M.Socksaddr) (*Socket, error) {
	b.dialAccess.Lock()
	defer b.dialAccess.Unlock()
	if b.ctx.Err() != nil {
		return nil, net.ErrClosed
	}
	if socket := b.sockets[index]; socket != nil {
		if b.mode == modeDetour || socket.remote == destination {
			return socket, nil
		}
		b.sockets[index] = nil
		socket.Close()
	}
	var socket *Socket
	if b.mode == modeConnected {
		var err error
		socket, err = dialSocket(b.ctx, b.options.UDPListener, destination, b.readOptions)
		if err != nil {
			return nil, err
		}
	} else {
		if b.remote.IsValid() && time.Since(b.dialed) < redialInterval {
			return nil, E.New("UDP flow to ", b.remote, " closed by detour")
		}
		var err error
		socket, err = b.dialDetour(destination)
		b.dialed = time.Now()
		if err != nil {
			return nil, err
		}
	}
	b.sockets[index] = socket
	b.options.Logger.Trace("opened UDP socket for ", destination)
	b.readers.Go(func() { b.receive(index, socket) })
	return socket, nil
}

func (b *binding) dialDetour(destination M.Socksaddr) (*Socket, error) {
	if b.remote.IsValid() {
		destination = b.remote
	}
	if destination.IsDomain() {
		conn, err := b.options.UDPDetour.DialContext(b.ctx, N.NetworkUDP, destination)
		if err != nil {
			return nil, err
		}
		socket := newConnectedSocket(conn, destination, b.readOptions)
		socket.reserveHeadroom()
		return socket, nil
	}
	conn, err := b.options.UDPDetour.ListenPacket(b.ctx, destination)
	if err != nil {
		return nil, err
	}
	return newDetourSocket(conn, b.readOptions), nil
}

func (b *binding) discard(index int, socket *Socket) {
	b.dialAccess.Lock()
	defer b.dialAccess.Unlock()
	if b.ctx.Err() == nil && b.sockets[index] == socket {
		b.sockets[index] = nil
		socket.Close()
	}
}

// renew lets an initiation open a new flow. A retry replaces a flow that has been silent for
// long, since a detour can lose one without an error.
func (b *binding) renew(retry bool) {
	b.dialAccess.Lock()
	defer b.dialAccess.Unlock()
	b.dialed = time.Time{}
	socket := b.sockets[0]
	if !retry || socket == nil {
		return
	}
	// This compares wall clocks, so the time asleep counts.
	since := socket.unanswered.Load()
	if since == 0 || time.Since(time.Unix(0, since)) < silentFlowTimeout {
		return
	}
	b.options.Logger.Debug("no reply from ", b.remote, ", replacing UDP flow")
	b.sockets[0] = nil
	socket.Close()
}

func (b *binding) send(batch *packetBatch, packets []*buf.Buffer, destination M.Socksaddr, local packetInfo) error {
	index := 0
	if destination.IsIPv6() && !b.remote.IsValid() {
		index = 1
	}
	var socket *Socket
	if b.mode == modeListen {
		socket = b.sockets[index]
		if socket == nil {
			buf.ReleaseMulti(packets)
			return E.Cause(errFamilyUnsupported, "no UDP socket for ", destination)
		}
	} else {
		var err error
		socket, err = b.dial(index, destination)
		if err != nil {
			buf.ReleaseMulti(packets)
			return err
		}
	}
	var firstSize, total int
	if b.options.OnActivity != nil {
		firstSize, total = packets[0].Len(), buf.LenMulti(packets)
	}
	if b.remote.IsValid() && socket.unanswered.Load() == 0 {
		socket.unanswered.Store(time.Now().UnixNano())
	}
	err := batch.write(socket, packets, destination, local)
	if err != nil {
		if b.mode != modeListen && !N.IsPacketTooBig(err) {
			b.discard(index, socket)
			if b.remote.IsValid() {
				b.options.Device.RetryHandshakes()
			}
		}
		return err
	}
	if b.options.OnActivity != nil {
		b.options.OnActivity(false, firstSize, int64(total))
	}
	return nil
}

func (b *binding) receive(index int, socket *Socket) {
	var batch [bufio.DefaultPacketReadBatchSize]wireguard.Datagram
	var remote *source
	replySocket := socket
	if b.mode == modeListen && !socket.handshake {
		replySocket = b.sockets[index]
	}
	for {
		packets, addresses, locals, err := socket.readPackets()
		if err != nil {
			if b.ctx.Err() != nil || socket.Closed() {
				return
			}
			if socket.handshake {
				b.options.Logger.Debug(E.Cause(err, "receive WireGuard handshake packets"))
				socket.Close()
				b.options.Device.RetryHandshakes()
			} else if b.mode == modeListen {
				b.options.OnListenerError(b.ctx, err)
			} else {
				if !E.IsClosedOrCanceled(err) {
					b.options.Logger.Debug(E.Cause(err, "receive WireGuard packets"))
				}
				b.discard(index, socket)
				if b.remote.IsValid() {
					b.options.Device.RetryHandshakes()
				}
			}
			return
		}
		if b.remote.IsValid() {
			socket.unanswered.Store(0)
		}
		hasReserved := b.hasReserved.Load()
		for i, packet := range packets {
			address := addresses[i].Unwrap()
			if socket.remote.IsDomain() || socket.handshake {
				address = socket.remote
			}
			var local packetInfo
			if locals != nil {
				local = locals[i]
			}
			var reserved [3]byte
			if data := packet.Bytes(); hasReserved && len(data) >= 4 && data[0] >= 1 && data[0] <= 4 {
				reserved = [3]byte(data[1:4])
				clear(data[1:4])
			}
			if remote == nil || remote.address != address || remote.local != local || remote.reserved != reserved {
				remote = &source{binding: b, socket: replySocket, address: address, local: local, reserved: reserved}
			}
			batch[i] = wireguard.Datagram{Source: remote, Buffer: packet}
		}
		if b.options.OnActivity != nil && !socket.handshake {
			b.options.OnActivity(true, packets[0].Len(), int64(buf.LenMulti(packets)))
		}
		b.options.Device.Receive(batch[:len(packets)])
		clear(batch[:len(packets)])
	}
}
