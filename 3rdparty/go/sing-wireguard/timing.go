package wireguard

import (
	"math"
	"math/rand/v2"
	"strconv"
	"strings"
	"time"

	E "github.com/sagernet/sing/common/exceptions"
)

type Range struct {
	Min, Max uint32
}

// ParseRange accepts a single value or two joined by a dash.
func ParseRange(value string) (Range, error) {
	first, last, found := strings.Cut(value, "-")
	if !found {
		last = first
	}
	minimum, err := strconv.ParseUint(first, 10, 32)
	if err != nil {
		return Range{}, err
	}
	maximum, err := strconv.ParseUint(last, 10, 32)
	if err != nil {
		return Range{}, err
	}
	if minimum > maximum {
		return Range{}, E.New("invalid range: ", value)
	}
	return Range{Min: uint32(minimum), Max: uint32(maximum)}, nil
}

func (r Range) IsZero() bool {
	return r == Range{}
}

func (r Range) Contains(value uint32) bool {
	return r.Min <= value && value <= r.Max
}

func (r Range) Pick() uint32 {
	if r.Min == r.Max {
		return r.Min
	}
	return r.Min + uint32(rand.Uint64N(uint64(r.Max-r.Min)+1))
}

// Timing overrides the timers of the protocol, in seconds. A zero range keeps the default.
type Timing struct {
	RekeyAfterTime       Range
	RekeyTimeout         Range
	RejectAfterTime      Range
	KeepaliveTimeout     Range
	MaxHandshakeAttempts Range
}

type interval struct {
	min, max time.Duration
}

func (i interval) pick() time.Duration {
	if i.min == i.max {
		return i.min
	}
	return i.min + rand.N(i.max-i.min+1)
}

type timing struct {
	rekeyAfter   interval
	rekeyTimeout interval
	rejectAfter  interval
	keepalive    interval
	attempts     Range
}

func newTiming(options Timing) (timing, error) {
	t := timing{
		rekeyAfter:   interval{rekeyAfterTime, rekeyAfterTime},
		rekeyTimeout: interval{rekeyTimeout, rekeyTimeout},
		rejectAfter:  interval{rejectAfterTime, rejectAfterTime},
		keepalive:    interval{keepaliveTimeout, keepaliveTimeout},
		attempts:     options.MaxHandshakeAttempts,
	}
	for _, option := range []struct {
		name   string
		value  Range
		target *interval
	}{
		{"rekey after time", options.RekeyAfterTime, &t.rekeyAfter},
		{"rekey timeout", options.RekeyTimeout, &t.rekeyTimeout},
		{"reject after time", options.RejectAfterTime, &t.rejectAfter},
		{"keepalive timeout", options.KeepaliveTimeout, &t.keepalive},
		{"max handshake attempts", options.MaxHandshakeAttempts, nil},
	} {
		if option.value.Min > option.value.Max {
			return timing{}, E.New("invalid WireGuard ", option.name, " range")
		}
		if option.target != nil && !option.value.IsZero() {
			*option.target = interval{seconds(option.value.Min), seconds(option.value.Max)}
		}
	}
	if t.attempts.IsZero() && !options.RekeyTimeout.IsZero() {
		t.attempts = Range{maxHandshakeAttempts, maxHandshakeAttempts}
	}
	return t, nil
}

func seconds(value uint32) time.Duration {
	// The cap leaves room to add and multiply.
	return time.Duration(min(max(value, 1), math.MaxInt32)) * time.Second
}
