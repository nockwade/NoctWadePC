package rpc

import "NoctWadePCCore/internal/elevation"

func isElevated() bool {
	return elevation.Elevated()
}
