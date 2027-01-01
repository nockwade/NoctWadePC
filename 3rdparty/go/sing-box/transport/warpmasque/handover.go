package warpmasque

import (
	"context"
	"crypto/tls"
	"net"
	"net/netip"
	"sync"
	"time"

	"github.com/sagernet/quic-go"
	"github.com/sagernet/sing-quic"
	"github.com/sagernet/sing-tun/gtcpip/header"
	E "github.com/sagernet/sing/common/exceptions"
	M "github.com/sagernet/sing/common/metadata"

	mDNS "github.com/miekg/dns"
)

const (
	handoverProbeInterval  = 150 * time.Millisecond
	handoverSettleTimeout  = 1200 * time.Millisecond
	handoverAttemptTimeout = 1600 * time.Millisecond
	handoverAttempts       = 5
	handoverProbePort      = 52000
	// Until it has validated the new path, a server sends at most three times the bytes that arrived on it.
	handoverProbePadding = 1000
)

// HandoverHandshake is an HTTP3Handshake made behind a detour, which Open moves to a direct socket.
type HandoverHandshake struct {
	*HTTP3Handshake
	packetConn   *handoverConn
	listenDirect func(ctx context.Context) (net.PacketConn, error)
	localAddress netip.Addr
}

// HandshakeHTTP3Detour takes ownership of packetConn. The probes that verify the direct path come from localAddress.
func HandshakeHTTP3Detour(ctx context.Context, packetConn net.PacketConn, listenDirect func(ctx context.Context) (net.PacketConn, error), localAddress netip.Addr, destination M.Socksaddr, tlsConfig *tls.Config, quicConfig *quic.Config) (*HandoverHandshake, error) {
	conn := &handoverConn{conn: packetConn, remote: destination.UDPAddr()}
	handshake, err := HandshakeHTTP3(ctx, conn, destination, tlsConfig, quicConfig)
	if err != nil {
		return nil, err
	}
	return &HandoverHandshake{HTTP3Handshake: handshake, packetConn: conn, listenDirect: listenDirect, localAddress: localAddress}, nil
}

func (h *HandoverHandshake) Open(ctx context.Context) (Conn, error) {
	conn, err := h.HTTP3Handshake.Open(ctx)
	if err != nil {
		return nil, err
	}
	err = h.handover(ctx, conn.(*http3Conn))
	if err != nil {
		conn.Close()
		return nil, err
	}
	return conn, nil
}

func (h *HandoverHandshake) handover(ctx context.Context, conn *http3Conn) error {
	// The tunnel should carry packets before its path changes, but the move decides.
	_, err := h.awaitReply(ctx, conn, handoverProbePort, handoverSettleTimeout)
	if err != nil {
		return err
	}
	for attempt := range handoverAttempts {
		packetConn, err := h.listenDirect(ctx)
		if err != nil {
			return E.Cause(err, "listen on the direct path")
		}
		qtls.SetDesiredBufferSizes(packetConn)
		err = h.packetConn.replace(packetConn)
		if err != nil {
			return err
		}
		replied, err := h.awaitReply(ctx, conn, handoverProbePort+1+uint16(attempt), handoverAttemptTimeout)
		if replied || err != nil {
			return err
		}
	}
	return E.New("no reply on the direct path: UDP is blocked, or the handshake detour reaches another data center")
}

// awaitReply sends probes from a port no other attempt uses, as late replies to those are no proof for this path.
func (h *HandoverHandshake) awaitReply(ctx context.Context, conn *http3Conn, port uint16, timeout time.Duration) (bool, error) {
	probe, err := buildHandoverProbe(h.localAddress, port)
	if err != nil {
		return false, err
	}
	replyCtx, cancel := context.WithTimeout(conn.ctx, timeout)
	defer cancel()
	stop := context.AfterFunc(ctx, cancel)
	defer stop()
	go func() {
		ticker := time.NewTicker(handoverProbeInterval)
		defer ticker.Stop()
		for replyCtx.Err() == nil {
			_ = conn.WritePacket(probe)
			select {
			case <-ticker.C:
			case <-replyCtx.Done():
			}
		}
	}()
	for {
		datagram, err := conn.stream.ReceiveDatagram(replyCtx)
		if err != nil {
			break
		}
		if isHandoverReply(datagram, port) {
			return true, nil
		}
	}
	if ctx.Err() != nil {
		return false, context.Cause(ctx)
	}
	return false, context.Cause(conn.ctx)
}

func isHandoverReply(datagram []byte, port uint16) bool {
	if len(datagram) == 0 || datagram[0] != 0 {
		return false
	}
	packet := datagram[1:]
	headerLength := header.IPv6MinimumSize
	if header.IPVersion(packet) == header.IPv4Version {
		if len(packet) < header.IPv4MinimumSize {
			return false
		}
		headerLength = int(header.IPv4(packet).HeaderLength())
	}
	return len(packet) >= headerLength+header.UDPMinimumSize && header.UDP(packet[headerLength:]).DestinationPort() == port
}

func buildHandoverProbe(source netip.Addr, port uint16) ([]byte, error) {
	var message mDNS.Msg
	message.SetQuestion("cloudflare.com.", mDNS.TypeA)
	message.SetEdns0(mDNS.DefaultMsgSize, false)
	message.IsEdns0().Option = []mDNS.EDNS0{&mDNS.EDNS0_PADDING{Padding: make([]byte, handoverProbePadding)}}
	payload, err := message.Pack()
	if err != nil {
		return nil, E.Cause(err, "pack handover probe")
	}
	udpLength := header.UDPMinimumSize + len(payload)
	var (
		packet      []byte
		destination netip.Addr
	)
	if source.Is4() {
		destination = netip.AddrFrom4([4]byte{1, 1, 1, 1})
		packet = make([]byte, header.IPv4MinimumSize+udpLength)
		ipHeader := header.IPv4(packet)
		ipHeader.Encode(&header.IPv4Fields{
			TotalLength: uint16(len(packet)),
			TTL:         64,
			Protocol:    uint8(header.UDPProtocolNumber),
			SrcAddr:     source,
			DstAddr:     destination,
		})
		ipHeader.SetChecksum(^ipHeader.CalculateChecksum())
	} else {
		destination = netip.MustParseAddr("2606:4700:4700::1111")
		packet = make([]byte, header.IPv6MinimumSize+udpLength)
		header.IPv6(packet).Encode(&header.IPv6Fields{
			PayloadLength:     uint16(udpLength),
			TransportProtocol: header.UDPProtocolNumber,
			HopLimit:          64,
			SrcAddr:           source,
			DstAddr:           destination,
		})
	}
	udpHeader := header.UDP(packet[len(packet)-udpLength:])
	udpHeader.Encode(&header.UDPFields{
		SrcPort: port,
		DstPort: 53,
		Length:  uint16(udpLength),
	})
	copy(udpHeader.Payload(), payload)
	udpHeader.SetChecksumFromPayload(source.AsSlice(), destination.AsSlice())
	return packet, nil
}

var _ net.PacketConn = (*handoverConn)(nil)

// handoverConn swaps the socket under a QUIC connection, which the server takes for a NAT rebinding: Cloudflare
// refuses the migration quic-go can do by itself.
type handoverConn struct {
	remote *net.UDPAddr
	access sync.Mutex
	conn   net.PacketConn
	closed bool
}

func (c *handoverConn) current() net.PacketConn {
	c.access.Lock()
	defer c.access.Unlock()
	return c.conn
}

func (c *handoverConn) replace(conn net.PacketConn) error {
	c.access.Lock()
	previous := c.conn
	if c.closed {
		previous = conn
	} else {
		c.conn = conn
	}
	closed := c.closed
	c.access.Unlock()
	previous.Close()
	if closed {
		return net.ErrClosed
	}
	return nil
}

func (c *handoverConn) ReadFrom(p []byte) (int, net.Addr, error) {
	for {
		conn := c.current()
		n, _, err := conn.ReadFrom(p)
		if err != nil && conn != c.current() {
			continue
		}
		return n, c.remote, err
	}
}

func (c *handoverConn) WriteTo(p []byte, _ net.Addr) (int, error) {
	conn := c.current()
	n, err := conn.WriteTo(p, c.remote)
	if err != nil && conn != c.current() {
		return len(p), nil
	}
	return n, err
}

func (c *handoverConn) Close() error {
	c.access.Lock()
	c.closed = true
	conn := c.conn
	c.access.Unlock()
	return conn.Close()
}

func (c *handoverConn) LocalAddr() net.Addr {
	return c.current().LocalAddr()
}

func (c *handoverConn) SetDeadline(t time.Time) error {
	return c.current().SetDeadline(t)
}

func (c *handoverConn) SetReadDeadline(t time.Time) error {
	return c.current().SetReadDeadline(t)
}

func (c *handoverConn) SetWriteDeadline(t time.Time) error {
	return c.current().SetWriteDeadline(t)
}
