package rpc

import (
	"testing"
	"time"

	"NoctWadePCCore/internal/probe"
)

func TestCompletedURLResult(t *testing.T) {
	result := &probe.URLTestResult{Tag: "row", Duration: 21 * time.Millisecond, Stalled: true}
	if urlTestResultToProto(result).GetStalled() {
		t.Fatal("a progress poll must not read the final stall verdict")
	}
	final := completedURLResult(result, &probe.Outage{})
	if !final.GetStalled() || final.GetLatencyMs() != 21 || final.GetOutboundTag() != "row" {
		t.Fatal("the completed row and batch responses must include the stall verdict")
	}
}
