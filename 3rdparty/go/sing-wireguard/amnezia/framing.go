package amnezia

import (
	"crypto/rand"
	"encoding/binary"

	"github.com/sagernet/sing-wireguard"
	"github.com/sagernet/sing/common/buf"

	"golang.org/x/crypto/chacha20"
	"golang.org/x/crypto/chacha20poly1305"
)

const transportSize = wireguard.HeaderSize + chacha20poly1305.Overhead

var _ wireguard.Framing = (*framing)(nil)

type format struct {
	message wireguard.MessageType
	size    int
	prefix  int
	header  wireguard.Range
}

type framing struct {
	// The order is the one packets are matched in: only the size of a transport message varies.
	formats        [4]format
	key            [32]byte
	protected      bool
	randomTrailers bool
}

func (f *framing) format(message wireguard.MessageType) *format {
	return &f.formats[message-wireguard.MessageInitiation]
}

func (f *framing) Type(message wireguard.MessageType) uint32 {
	return f.format(message).header.Pick()
}

func (f *framing) Headroom(message wireguard.MessageType) int {
	return f.format(message).prefix
}

func (f *framing) Trailer(size, window int) int {
	if !f.randomTrailers {
		return 0
	}
	return randomTrailer(size, window)
}

func (f *framing) Encode(message wireguard.MessageType, packet *buf.Buffer) {
	header := packet.Bytes()
	if message == wireguard.MessageTransport {
		header = header[:wireguard.HeaderSize]
	}
	prefix := packet.ExtendHeader(f.format(message).prefix)
	rand.Read(prefix)
	if f.protected {
		f.cipher(prefix).XORKeyStream(header, header)
	}
}

func (f *framing) Decode(packet *buf.Buffer) wireguard.MessageType {
	data := packet.Bytes()
	var cipher *chacha20.Cipher
	var mask [4]byte
	if f.protected {
		if len(data) < chacha20.NonceSize {
			return 0
		}
		cipher = f.cipher(data)
		cipher.XORKeyStream(mask[:], mask[:])
	}
	for i := range f.formats {
		format := &f.formats[i]
		size := len(data) - format.prefix
		if size < format.size || size > format.size && format.message != wireguard.MessageTransport && !f.randomTrailers {
			continue
		}
		kind := binary.LittleEndian.Uint32(data[format.prefix:]) ^ binary.LittleEndian.Uint32(mask[:])
		if !format.header.Contains(kind) {
			continue
		}
		packet.Advance(format.prefix)
		header := packet.To(wireguard.HeaderSize)
		if format.message != wireguard.MessageTransport {
			packet.Truncate(format.size)
			header = packet.Bytes()
		}
		if f.protected {
			binary.LittleEndian.PutUint32(header, kind)
			cipher.XORKeyStream(header[4:], header[4:])
		}
		return format.message
	}
	return 0
}

func (f *framing) cipher(prefix []byte) *chacha20.Cipher {
	cipher, err := chacha20.NewUnauthenticatedCipher(f.key[:], prefix[:chacha20.NonceSize])
	if err != nil {
		panic(err)
	}
	return cipher
}
