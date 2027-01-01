package wireguard

import (
	"crypto/rand"
	"encoding/binary"

	"github.com/sagernet/sing/common/buf"
)

func (d *Device[T]) setType(message MessageType, packet []byte) {
	if d.options.Framing != nil {
		binary.LittleEndian.PutUint32(packet, d.options.Framing.Type(message))
	}
}

func (d *Device[T]) frameHandshake(message MessageType, packet []byte, window int) *buf.Buffer {
	framing := d.options.Framing
	headroom := d.options.FrontHeadroom + framing.Headroom(message)
	trailer := framing.Trailer(framing.Headroom(message)+len(packet), window)
	buffer := buf.NewSize(headroom + len(packet) + trailer + d.options.RearHeadroom)
	buffer.Resize(headroom, 0)
	buffer.Write(packet)
	framing.Encode(message, buffer)
	rand.Read(buffer.Extend(trailer))
	return buffer
}

// unframe returns the transport messages in place and queues the handshake messages, whose
// type stays as received until the MACs are checked.
func (d *Device[T]) unframe(packets []Datagram) []Datagram {
	transport := packets[:0]
	for _, packet := range packets {
		packet.message = d.options.Framing.Decode(packet.Buffer)
		switch packet.message {
		case MessageTransport:
			binary.LittleEndian.PutUint32(packet.Buffer.Bytes(), typeTransport)
			transport = append(transport, packet)
		case MessageCookieReply:
			binary.LittleEndian.PutUint32(packet.Buffer.Bytes(), uint32(MessageCookieReply))
			d.queueHandshake(packet)
		case MessageInitiation, MessageResponse:
			d.queueHandshake(packet)
		default:
			packet.Buffer.Release()
		}
	}
	return transport
}
