package udp

import (
	"context"

	E "github.com/sagernet/sing/common/exceptions"
	M "github.com/sagernet/sing/common/metadata"
)

type lookup struct {
	done      chan struct{}
	addresses []M.Socksaddr
	err       error
}

func (t *Transport) resolve(ctx context.Context, destination M.Socksaddr) *lookup {
	l := &lookup{done: make(chan struct{})}
	go func() {
		defer close(l.done)
		addresses, err := t.options.Lookup(ctx, destination.Fqdn)
		if err != nil {
			l.err = E.Cause(err, "resolve peer ", destination.Fqdn)
			return
		}
		if len(addresses) == 0 {
			l.err = E.New("no address for peer ", destination.Fqdn)
			return
		}
		for _, address := range addresses {
			l.addresses = append(l.addresses, M.SocksaddrFrom(address.Unmap(), destination.Port))
		}
	}()
	return l
}

func (l *lookup) finished() bool {
	select {
	case <-l.done:
		return true
	default:
		return false
	}
}

func (l *lookup) wait() ([]M.Socksaddr, error) {
	<-l.done
	return l.addresses, l.err
}
