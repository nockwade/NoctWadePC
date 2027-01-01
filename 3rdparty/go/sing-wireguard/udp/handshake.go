package udp

import (
	"context"
	"net"
	"time"

	"github.com/sagernet/sing/common/buf"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

// A replaced flow is still read until it times out.
const handshakeFlowTimeout = 2 * silentFlowTimeout

type handshakeFlow struct {
	*Socket
	dialed time.Time
}

func (b *binding) sendHandshake(packets []*buf.Buffer, destination M.Socksaddr) error {
	flow, err := b.dialHandshake(destination)
	if err != nil {
		buf.ReleaseMulti(packets)
		return err
	}
	err = flow.batch.write(flow.Socket, packets, destination, packetInfo{})
	if err != nil {
		flow.Close()
	}
	return err
}

func (b *binding) dialHandshake(destination M.Socksaddr) (*handshakeFlow, error) {
	b.handshakeAccess.Lock()
	defer b.handshakeAccess.Unlock()
	if b.ctx.Err() != nil {
		return nil, net.ErrClosed
	}
	flow := b.handshakeFlows[destination]
	if flow != nil && !flow.Closed() && time.Since(flow.dialed) < silentFlowTimeout {
		return flow, nil
	}
	conn, err := b.options.HandshakeDetour.DialContext(b.ctx, N.NetworkUDP, destination)
	if err != nil {
		return nil, err
	}
	socket := newConnectedSocket(conn, destination, b.readOptions)
	socket.reserveHeadroom()
	socket.handshake = true
	flow = &handshakeFlow{Socket: socket, dialed: time.Now()}
	if b.handshakeFlows == nil {
		b.handshakeFlows = make(map[M.Socksaddr]*handshakeFlow)
	}
	b.handshakeFlows[destination] = flow
	b.options.Logger.Trace("opened handshake flow to ", destination)
	ctx, cancel := context.WithTimeout(b.ctx, handshakeFlowTimeout)
	context.AfterFunc(ctx, func() {
		cancel()
		socket.Close()
	})
	b.readers.Go(func() {
		defer cancel()
		b.receive(0, socket)
	})
	return flow, nil
}
