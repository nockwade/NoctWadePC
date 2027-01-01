package wireguard

import (
	"io"
	"net/netip"
	"time"

	"github.com/sagernet/sing/common/buf"
	"github.com/sagernet/sing/common/logger"
)

const (
	HeaderSize = 16
	Tailroom   = 16 + 15
)

type Endpoint interface {
	Send(packets []*buf.Buffer) error
	SendInitiation(packet *buf.Buffer) error
	Authenticated(source Source)
}

type Source interface {
	Identity() []byte
	Reply(packet *buf.Buffer) error
}

type Datagram struct {
	Source Source
	Buffer *buf.Buffer

	message MessageType
}

type MessageType uint32

const (
	MessageInitiation MessageType = iota + 1
	MessageResponse
	MessageCookieReply
	MessageTransport
)

// Framing changes how messages look on the wire.
type Framing interface {
	// Type returns the value for the type field, which the device sets before it adds the MACs.
	Type(message MessageType) uint32
	// Headroom returns the space Encode needs in front of a message.
	Headroom(message MessageType) int
	// Trailer returns the number of random bytes to append to a handshake message.
	Trailer(size, window int) int
	Encode(message MessageType, packet *buf.Buffer)
	// Decode removes everything but the message, whose type field stays as received.
	// It returns zero if the packet holds none.
	Decode(packet *buf.Buffer) MessageType
}

type Verdict uint8

const (
	Send Verdict = iota
	Unmatched
	Drop
)

type Options[T any] struct {
	Logger        logger.Logger
	PrivateKey    [32]byte
	MTU           int
	Workers       int
	FrontHeadroom int
	RearHeadroom  int

	Framing Framing
	// Padding replaces the padding to 16 bytes. The size is the datagram without padding,
	// the window is the largest one seen between the peer and its address.
	Padding        func(size, window int) int
	Timing         Timing
	DisableCookies bool

	WriteInbound     func(peer *Peer[T], packets []*buf.Buffer) error
	PrepareOutbound  func(peer *Peer[T], packet *buf.Buffer, routed bool) Verdict
	NewOutboundQueue func(write func(packets []*buf.Buffer)) io.Closer
	NewPeer          func(peer *Peer[T]) T
	ClosePeer        func(state T)
}

type PeerOptions struct {
	PublicKey                  [32]byte
	PreSharedKey               [32]byte
	RequireCurrentPreSharedKey bool
	AllowedIPs                 []netip.Prefix
	Endpoint                   Endpoint
	PersistentKeepalive        time.Duration
	Hybrid                     bool
	OnSession                  func() *buf.Buffer

	// PersistentKeepaliveJitter is the most to add at random to every PersistentKeepalive.
	PersistentKeepaliveJitter time.Duration
}
