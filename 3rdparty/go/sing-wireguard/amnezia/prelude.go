package amnezia

import (
	"crypto/rand"
	"encoding/binary"
	"encoding/hex"
	mathRand "math/rand/v2"
	"strconv"
	"strings"
	"time"

	E "github.com/sagernet/sing/common/exceptions"
)

const (
	letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
	digits  = "0123456789"
)

type prelude struct {
	signatures           []signature
	count                int
	minimum, maximum     int
	largestSignatureSize int
}

// signature appends the parts of a packet one after another.
type signature []func(packet []byte) []byte

func newPrelude(options Options) (*prelude, error) {
	p := &prelude{count: options.Jc, minimum: options.Jmin, maximum: options.Jmax}
	if options.Jc < 0 {
		return nil, E.New("invalid junk packet count: ", options.Jc)
	}
	for _, size := range []int{options.Jmin, options.Jmax} {
		if size < 0 || size > maxDatagramSize {
			return nil, E.New("invalid junk packet size: ", size)
		}
	}
	for i, spec := range []string{options.I1, options.I2, options.I3, options.I4, options.I5} {
		signature, err := parseSignature(spec)
		if err != nil {
			return nil, E.Cause(err, "parse I", i+1)
		}
		size := len(signature.build())
		if size > maxDatagramSize {
			return nil, E.New("I", i+1, " is too large: ", size)
		}
		if size > 0 {
			p.signatures = append(p.signatures, signature)
			p.largestSignatureSize = max(p.largestSignatureSize, size)
		}
	}
	if p.count == 0 && len(p.signatures) == 0 {
		return nil, nil
	}
	return p, nil
}

func (p *prelude) maxPacketSize() int {
	if p.count == 0 {
		return p.largestSignatureSize
	}
	return max(p.largestSignatureSize, p.minimum, p.maximum)
}

func (p *prelude) packets() [][]byte {
	packets := make([][]byte, 0, len(p.signatures)+p.count)
	for _, signature := range p.signatures {
		packets = append(packets, signature.build())
	}
	for range p.count {
		size := p.minimum
		if p.maximum > p.minimum {
			size += mathRand.IntN(p.maximum - p.minimum)
		}
		packet := make([]byte, max(1, size))
		rand.Read(packet)
		packets = append(packets, packet)
	}
	return packets
}

func (s signature) build() []byte {
	var packet []byte
	for _, part := range s {
		packet = part(packet)
	}
	return packet
}

func parseSignature(spec string) (signature, error) {
	var parts signature
	for {
		_, rest, found := strings.Cut(spec, "<")
		if !found {
			return parts, nil
		}
		tag, rest, found := strings.Cut(rest, ">")
		if !found {
			return nil, E.New("missing > after <", tag)
		}
		spec = rest
		fields := append(strings.Fields(tag), "", "")
		part, err := parseTag(fields[0], fields[1])
		if err != nil {
			return nil, E.Cause(err, "tag <", tag, ">")
		}
		parts = append(parts, part)
	}
}

func parseTag(name, argument string) (func(packet []byte) []byte, error) {
	switch name {
	case "b":
		content, err := hex.DecodeString(strings.TrimPrefix(argument, "0x"))
		if err != nil {
			return nil, err
		}
		if len(content) == 0 {
			return nil, E.New("missing content")
		}
		return func(packet []byte) []byte {
			return append(packet, content...)
		}, nil
	case "t":
		return func(packet []byte) []byte {
			return binary.BigEndian.AppendUint32(packet, uint32(time.Now().Unix()))
		}, nil
	case "d", "ds":
		// These stand for the payload of a packet, and a signature packet has none.
		return func(packet []byte) []byte {
			return packet
		}, nil
	case "r", "rc", "rd", "dz":
		size, err := strconv.Atoi(argument)
		if err != nil {
			return nil, err
		}
		if size < 0 || size > maxDatagramSize {
			return nil, E.New("invalid size: ", size)
		}
		return func(packet []byte) []byte {
			start := len(packet)
			packet = append(packet, make([]byte, size)...)
			fill(name, packet[start:])
			return packet
		}, nil
	default:
		return nil, E.New("unknown tag")
	}
}

func fill(tag string, content []byte) {
	if tag == "dz" {
		return
	}
	rand.Read(content)
	alphabet := ""
	switch tag {
	case "rc":
		alphabet = letters
	case "rd":
		alphabet = digits
	default:
		return
	}
	for i, value := range content {
		content[i] = alphabet[int(value)%len(alphabet)]
	}
}
