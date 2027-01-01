package probe

import (
	"context"
	"net/http"
	"net/http/httptest"
	"testing"
	"time"
)

func TestStallDetection(t *testing.T) {
	for _, stall := range []bool{false, true} {
		srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			if r.Header.Get("Range") != "bytes=0-32767" {
				t.Error("unexpected probe size")
			}
			w.WriteHeader(http.StatusPartialContent)
			w.Write(make([]byte, 16384))
			if stall {
				w.(http.Flusher).Flush()
				<-r.Context().Done()
			} else {
				w.Write(make([]byte, 16384))
			}
		}))
		old := stallURLs
		stallURLs = [2]string{srv.URL, srv.URL}
		ctx, cancel := context.WithTimeout(context.Background(), 9*time.Second)
		check := stallCheck{batch: &stallBatch{loading: 1}, client: srv.Client()}
		got := check.run(ctx)
		cancel()
		srv.Close()
		stallURLs = old
		if got != stall {
			t.Errorf("stall = %v, want %v", got, stall)
		}
	}
}
