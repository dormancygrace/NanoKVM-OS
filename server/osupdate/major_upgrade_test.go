package osupdate

import (
	"strings"
	"testing"
)

func TestMajorTargetSet(t *testing.T) {
	var packages []string
	for _, name := range majorCore {
		packages = append(packages, name+"-5.0.1-r0")
	}
	index := strings.Join(packages, "\n")
	for _, tc := range []struct {
		name, index string
		valid       bool
	}{
		{"complete", index, true},
		{"short_component_revision", strings.Replace(index, "nanokvm-kernel-5.0.1-r0", "nanokvm-kernel-7.3.6-r1", 1), true},
		{"missing_core", strings.Replace(index, "nanokvm-musl-5.0.1-r0", "", 1), false},
		{"ambiguous_core", index + "\nnanokvm-openssl3-3.6.5-r1", false},
		{"beta", strings.Replace(index, "nanokvm-release-5.0.1-r0", "nanokvm-release-5.0.1_beta-r0", 1), false},
		{"other_major", strings.Replace(index, "nanokvm-release-5.0.1-r0", "nanokvm-release-6.0.0-r0", 1), false},
	} {
		t.Run(tc.name, func(t *testing.T) {
			_, err := majorTargets(tc.index)
			if (err == nil) != tc.valid {
				t.Fatalf("valid=%t, err=%v", tc.valid, err)
			}
		})
	}
}
