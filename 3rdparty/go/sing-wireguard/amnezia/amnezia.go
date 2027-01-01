package amnezia

import (
	"math/rand/v2"

	"github.com/sagernet/sing-wireguard"
	"github.com/sagernet/sing-wireguard/internal/cookie"
	"github.com/sagernet/sing-wireguard/internal/noise"
	E "github.com/sagernet/sing/common/exceptions"

	"golang.org/x/crypto/chacha20"
)

const (
	maxMessageSize  = 1692
	maxDatagramSize = 65507
)

type Options struct {
	Jc, Jmin, Jmax         int
	S1, S2, S3, S4         int
	H1, H2, H3, H4         wireguard.Range
	I1, I2, I3, I4, I5     string
	HeaderProtectionKey    [32]byte
	ContentPaddingAddition wireguard.Range
	RandomTrailers         bool
}

// Config holds what to put into the options of the device and of the transport.
type Config struct {
	// Framing is nil if the messages look like plain WireGuard.
	Framing wireguard.Framing
	Padding func(size, window int) int
	// Prelude returns the signature and junk packets to send ahead of an initiation.
	Prelude func() [][]byte
	// MaxPacketSize is the size of the largest packet in a prelude.
	MaxPacketSize int
}

func New(options Options) (*Config, error) {
	framing, err := newFraming(options)
	if err != nil {
		return nil, err
	}
	prelude, err := newPrelude(options)
	if err != nil {
		return nil, err
	}
	addition := options.ContentPaddingAddition
	if addition.Min > addition.Max {
		return nil, E.New("invalid content padding addition range")
	}
	config := new(Config)
	if framing != nil {
		config.Framing = framing
	}
	if !addition.IsZero() {
		config.Padding = func(size, window int) int {
			return int(min(addition.Pick(), uint32(max(0, window-size))))
		}
	} else if options.RandomTrailers {
		config.Padding = randomTrailer
	}
	if prelude != nil {
		config.Prelude = prelude.packets
		config.MaxPacketSize = prelude.maxPacketSize()
	}
	return config, nil
}

func newFraming(options Options) (*framing, error) {
	f := &framing{
		formats: [...]format{
			{wireguard.MessageInitiation, noise.InitiationSize, options.S1, options.H1},
			{wireguard.MessageResponse, noise.ResponseSize, options.S2, options.H2},
			{wireguard.MessageCookieReply, cookie.ReplySize, options.S3, options.H3},
			{wireguard.MessageTransport, transportSize, options.S4, options.H4},
		},
		key:            options.HeaderProtectionKey,
		protected:      options.HeaderProtectionKey != [32]byte{},
		randomTrailers: options.RandomTrailers,
	}
	changed := f.protected || f.randomTrailers
	for i := range f.formats {
		format := &f.formats[i]
		if format.header.Min > format.header.Max {
			return nil, E.New("invalid H", i+1, " range")
		}
		canonical := wireguard.Range{Min: uint32(format.message), Max: uint32(format.message)}
		if format.header.IsZero() {
			format.header = canonical
		}
		for j, other := range f.formats[:i] {
			if format.header.Min <= other.header.Max && other.header.Min <= format.header.Max {
				return nil, E.New("H", j+1, " and H", i+1, " overlap")
			}
		}
		if limit := maxMessageSize - format.size; format.prefix < 0 || format.prefix > limit {
			return nil, E.New("S", i+1, " must be between 0 and ", limit, ": ", format.prefix)
		}
		if f.protected && format.prefix < chacha20.NonceSize {
			return nil, E.New("S", i+1, " must be at least ", chacha20.NonceSize, " for header protection: ", format.prefix)
		}
		if format.prefix != 0 || format.header != canonical {
			changed = true
		}
	}
	if !changed {
		return nil, nil
	}
	return f, nil
}

func randomTrailer(size, window int) int {
	if window <= size {
		return 0
	}
	return rand.IntN(window - size)
}
