package guard

import (
	"regexp"

	"NoctWadePCCore/internal/pfctl"
)

// /etc/pf.conf evaluates the com.apple/* children in name order: "000." runs before Apple's and the bridge's.
const pfAnchorPrefix = pfctl.RootAnchor + "/000.noctwade-guard."

var pfAnchorIDPattern = regexp.MustCompile(`^[0-9a-f]{8}$`)

func pfLockPath(id string) string {
	return "/var/run/noctwade-guard." + id + ".lock"
}
