package osupdate

import (
	"context"
	"errors"
	"os"
	"regexp"
	"slices"
	"strings"

	"NanoKVM-Server/internal/apkrollback"
)

// The repository line is the persistent source of truth, including on images.
// Never rewrite mirrors, tagged overlays or unrelated Alpine repositories.
var channelRepository = regexp.MustCompile(`^https://dormancygrace\.github\.io/NanoKVM-OS/(beta/|legacy/|stable/|testing/)?alpine/(v[0-9]+\.[0-9]+)/riscv64(?:/Packages\.adb)?/?$`)

// updateLock is Lock, which the channel tests replace: Lock needs the
// device's update state directory.
var updateLock = Lock

type ChannelStatus struct {
	Channel           string `json:"channel"`
	Available         bool   `json:"available"`
	RollbackAvailable bool   `json:"rollbackAvailable"`
}

func channelLine(data string) (int, string, ChannelStatus) {
	found, branch := -1, ""
	status := ChannelStatus{Channel: "custom"}
	for i, line := range strings.Split(data, "\n") {
		line = strings.TrimSpace(line)
		if line == "" || strings.HasPrefix(line, "#") || strings.HasPrefix(line, "https://dormancygrace.github.io/NanoKVM-OS/addons/") {
			continue
		}
		m := channelRepository.FindStringSubmatch(line)
		if m == nil {
			if strings.Contains(strings.ToLower(line), "nanokvm") {
				return -1, "", ChannelStatus{Channel: "custom"}
			}
			continue
		}
		if found >= 0 {
			return -1, "", ChannelStatus{Channel: "custom"}
		}
		found, branch = i, m[2]
		status.Channel = "legacy"
		switch m[1] {
		case "stable/":
			status.Channel = "stable"
		case "testing/":
			return -1, "", ChannelStatus{Channel: "custom"}
		}
	}
	status.Available = found >= 0
	return found, branch, status
}

// Extra untagged OS repositories participate in APK selection too. The
// settings can only edit the single official line in the primary file.
func configuredChannel(data string) (int, string, ChannelStatus) {
	i, branch, state := channelLine(data + "\n" + string(repositoryLists()))
	if i >= len(strings.Split(data, "\n")) {
		return -1, "", ChannelStatus{Channel: "custom"}
	}
	return i, branch, state
}

func GetChannel() ChannelStatus {
	data, err := os.ReadFile(repositoriesPath)
	if err != nil {
		return ChannelStatus{Channel: "custom"}
	}
	_, _, status := configuredChannel(string(data))
	if status.Available && status.Channel == "legacy" {
		installed, err := installedVersions()
		if err == nil {
			release := installed["nanokvm-release"]
			status.RollbackAvailable = strings.HasPrefix(release, "4.") && prereleasePackage.MatchString(release)
		}
	}
	return status
}

func SetChannel(channel string) error {
	if channel != "stable" && channel != "legacy" && channel != "beta" {
		return errors.New("invalid update channel")
	}
	lock, err := updateLock()
	if err != nil {
		return err
	}
	defer lock.Close()
	// Notice checks use their own cache and lock. Do not switch underneath one
	// or wait longer than the HTTP request: the caller can retry when it finishes.
	noticeLock, err := lockNotice(context.Background(), false)
	if err != nil {
		return err
	}
	if noticeLock == nil {
		return errors.New("update check is running; try again when it finishes")
	}
	defer noticeLock.Close()
	dbLock, err := lockCommunityDB()
	if err != nil {
		return err
	}
	defer dbLock.Close()
	data, err := os.ReadFile(repositoriesPath)
	if err != nil {
		return err
	}
	i, branch, status := configuredChannel(string(data))
	if !status.Available {
		return errors.New("update channel requires one official NanoKVM OS repository")
	}
	if channel == "beta" {
		return errors.New("upgrade to NanoKVM OS 5 on Stable before switching to Beta")
	}
	if err := requireBridgeVersion(); err != nil {
		return err
	}
	if status.Channel == channel {
		return nil
	}
	lines := strings.Split(string(data), "\n")
	lines[i] = "https://dormancygrace.github.io/NanoKVM-OS/" + channel + "/alpine/" + branch + "/riscv64/Packages.adb"
	// Clear old offers before the atomic switch. Failure may lose a cached
	// check, but can never offer packages from the old channel as current.
	if err = saveNotice(UpdateNotice{State: "never", Updates: []SoftwareUpdate{}}); err != nil {
		return err
	}
	if err = saveAPKStatus(APKStatus{State: "idle"}); err != nil {
		return err
	}
	return writeRepositories([]byte(strings.Join(lines, "\n")))
}

// Keep in step with scripts/package-versions.py. Add-ons are independent and
// must never be included in a core firmware rollback.
var corePackages = apkrollback.CorePackages
var prereleasePackage = regexp.MustCompile(`_(alpha|beta|pre|rc)[0-9]*`)

func isCorePackage(name string) bool {
	for _, core := range corePackages {
		if name == core {
			return true
		}
	}
	return false
}

// A temporary solver constraint pins the whole core set for one transaction.
// Unlike upgrade --available, it does not broadly downgrade packages or clear
// the operator's world holds. A retry removes a leftover constraint first.
const rollbackConstraint = apkrollback.Constraint

func rollbackConstraintInstalled() bool {
	data, err := os.ReadFile(installedDBPath)
	return err == nil && strings.Contains("\n"+string(data), "\nP:"+rollbackConstraint+"\n")
}

// Require a complete stable set in the authenticated official index before
// invoking APK's solver. Missing packages must not leave beta components behind.
func stablePackageTargets(output string) ([]string, error) {
	found := map[string]string{}
	for _, line := range strings.Fields(output) {
		match := apkPackageVersion.FindStringSubmatch(line)
		if len(match) != 3 || !isCorePackage(match[1]) {
			continue
		}
		if prereleasePackage.MatchString(match[2]) {
			return nil, errors.New("stable repository contains prerelease packages")
		}
		if found[match[1]] != "" {
			return nil, errors.New("ambiguous stable package " + match[1])
		}
		found[match[1]] = match[2]
	}
	var targets []string
	for _, name := range corePackages {
		if found[name] == "" {
			provider := ""
			switch name {
			case "nanokvm-app":
				provider = "nanokvm-release"
			case "nanokvm-kernel-sg2002", "nanokvm-kmod-sg2002", "nanokvm-firmware-sg2002", "nanokvm-bootloader-sg2002":
				provider = strings.TrimSuffix(name, "-sg2002")
			}
			if found[provider] != "" {
				// The real package provides its compatibility name at its own version.
				// Keep an exact constraint: the mandatory APK simulation must
				// verify that the stable release really provides this version.
				// Omitting it could retain a beta's concrete compatibility APK.
				targets = append(targets, name+"="+found[provider])
				continue
			}
			if legacy := apkrollback.LegacyTargets(name); legacy != nil {
				targets = append(targets, legacy...)
				continue
			}
			return nil, errors.New("stable repository is missing " + name)
		}
		targets = append(targets, name+"="+found[name])
	}
	return targets, nil
}

// tpuDependents are the installed packages that need the TPU runtime (the
// model add-ons, by nanokvm-tpu-abi), when the targets remove it: a release
// from before nanokvm-tpu cannot keep them, and a rollback does not remove
// what was installed by hand.
func tpuDependents(targets []string, installedDB string) []string {
	if !slices.Contains(targets, "!nanokvm-tpu") {
		return nil
	}
	var names []string
	for _, record := range strings.Split(installedDB, "\n\n") {
		name, needs := "", false
		for _, line := range strings.Split(record, "\n") {
			if v, ok := strings.CutPrefix(line, "P:"); ok {
				name = v
			}
			if v, ok := strings.CutPrefix(line, "D:"); ok {
				for _, dep := range strings.Fields(v) {
					needs = needs || dep == "nanokvm-tpu-abi" || strings.HasPrefix(dep, "nanokvm-tpu-abi=")
				}
			}
		}
		if name != "" && needs {
			names = append(names, name)
		}
	}
	return names
}
