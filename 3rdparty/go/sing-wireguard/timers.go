package wireguard

import (
	"context"
	"math/rand/v2"
	"net"
	"time"

	"github.com/sagernet/sing/common/buf"
	E "github.com/sagernet/sing/common/exceptions"
)

const (
	rekeyAfterTime      = 120 * time.Second
	rejectAfterTime     = 180 * time.Second
	rekeyTimeout        = 5 * time.Second
	handshakeTimeout    = 90 * time.Second
	keepaliveTimeout    = 10 * time.Second
	rekeyAfterMessages  = 1 << 60
	rejectAfterMessages = 1<<64 - 1<<13 - 1

	maxHandshakeAttempts = uint32(handshakeTimeout / rekeyTimeout)
)

type timers struct {
	timer                             *time.Timer
	armed                             time.Time
	retry, giveUp                     time.Time
	unanswered, keepalive, persistent time.Time
	erase                             time.Time

	requested time.Time
	attempts  uint64
}

func (p *Peer[T]) schedule() {
	t := &p.timers
	var first time.Time
	for _, deadline := range [...]time.Time{t.retry, t.unanswered, t.keepalive, t.persistent, t.erase} {
		if !deadline.IsZero() && (first.IsZero() || deadline.Before(first)) {
			first = deadline
		}
	}
	if first.IsZero() || !p.enabled || !t.armed.IsZero() && !first.Before(t.armed) {
		return
	}
	t.armed = first
	if t.timer == nil {
		t.timer = time.AfterFunc(time.Until(first), p.tick)
	} else {
		t.timer.Reset(time.Until(first))
	}
}

func (p *Peer[T]) requestHandshake(now time.Time) {
	t := &p.timers
	if !t.retry.IsZero() {
		return
	}
	t.retry = now
	if earliest := p.lastInitiated.Add(p.device.timing.rekeyTimeout.min); earliest.After(now) {
		t.retry = earliest
	}
	t.requested = now
	t.giveUp = now.Add(handshakeTimeout)
	if attempts := p.device.timing.attempts; !attempts.IsZero() {
		// As in wireguard-go, neither the first initiation nor the last one counts.
		t.attempts = uint64(attempts.Pick()) + 2
		t.giveUp = time.Time{}
	}
	p.schedule()
}

func (p *Peer[T]) authenticated(now time.Time) {
	interval := p.options.PersistentKeepalive
	if jitter := p.options.PersistentKeepaliveJitter; jitter != 0 {
		interval += rand.N(jitter + 1)
	} else if interval == 0 {
		return
	}
	p.timers.persistent = now.Add(interval)
}

func due(deadline, now time.Time) bool {
	return !deadline.IsZero() && !now.Before(deadline)
}

func (p *Peer[T]) tick() {
	p.access.Lock()
	t := &p.timers
	now := time.Now()
	if !due(t.armed, now) {
		p.access.Unlock()
		return
	}
	t.armed = time.Time{}
	if due(t.erase, now) {
		t.erase = time.Time{}
		p.dropKeys()
	}
	if due(t.unanswered, now) {
		t.unanswered = time.Time{}
		p.device.options.Logger.Debug(p, ": no response for ", p.device.timing.keepalive.max+p.device.timing.rekeyTimeout.min)
		p.requestHandshake(now)
	}
	keepalive := due(t.keepalive, now) || due(t.persistent, now)
	if keepalive {
		t.keepalive = time.Time{}
		t.persistent = time.Time{}
	}
	var packet []byte
	var retry bool
	if due(t.retry, now) {
		if due(t.giveUp, now) {
			elapsed := now.Sub(t.requested).Round(time.Second)
			if len(p.staged) != 0 {
				p.device.options.Logger.Warn(p, ": handshake timed out after ", elapsed, ", queued packets dropped: ", len(p.staged))
			} else {
				p.device.options.Logger.Debug(p, ": handshake timed out after ", elapsed)
			}
			p.forgetInitiation()
			buf.ReleaseMulti(p.takeStaged())
			if t.persistent.IsZero() {
				p.authenticated(now)
			}
		} else {
			retry = p.initiation != nil
			packet = p.initiate(now)
			t.retry = now.Add(p.device.timing.rekeyTimeout.pick() + rand.N(334*time.Millisecond))
			if t.attempts > 0 {
				t.attempts--
				if t.attempts == 0 {
					t.giveUp = t.retry
				}
			}
		}
	}
	p.schedule()
	if packet != nil {
		destination := p.options.Endpoint
		p.writers.Add(1)
		p.access.Unlock()
		defer p.writers.Done()
		if err := destination.SendInitiation(p.device.handshakeBuffer(MessageInitiation, packet, p.window)); err != nil && !E.IsMulti(err, net.ErrClosed, context.Canceled) {
			if retry {
				p.device.options.Logger.Debug(E.Cause(err, p, ": send handshake initiation"))
			} else {
				p.device.options.Logger.Warn(E.Cause(err, p, ": send handshake initiation"))
			}
		}
		return
	}
	if keepalive {
		p.transmit(nil, true)
	}
	p.access.Unlock()
}
