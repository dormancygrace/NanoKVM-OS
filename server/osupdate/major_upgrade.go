package osupdate

import (
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"strings"

	"NanoKVM-Server/internal/apkrollback"
	"NanoKVM-Server/internal/apkrun"
)

// 5.x has concrete packages only. Check every core component, including
// providers whose upstream version stays the same and whose new APK revision
// is lower than the one installed by 4.x.
var majorCore = []string{"nanokvm", "nanokvm-base", "nanokvm-bootloader", "nanokvm-exfatprogs1",
	"nanokvm-firmware", "nanokvm-kernel", "nanokvm-keys", "nanokvm-kmod", "nanokvm-musl",
	"nanokvm-openssl3", "nanokvm-release", "nanokvm-tpu", "nanokvm-web", "nanokvm-zlib"}

func majorTargets(output string) (map[string]string, error) {
	expected := map[string]string{}
	for _, name := range majorCore {
		expected[name] = ""
	}
	for _, row := range strings.Fields(output) {
		m := apkPackageVersion.FindStringSubmatch(row)
		if len(m) != 3 {
			continue
		}
		old, ok := expected[m[1]]
		if !ok {
			continue
		}
		if old != "" || prereleasePackage.MatchString(m[2]) {
			return nil, fmt.Errorf("ambiguous or prerelease Stable package %s", m[1])
		}
		expected[m[1]] = m[2]
	}
	for _, name := range majorCore {
		if expected[name] == "" {
			return nil, fmt.Errorf("Stable is missing %s", name)
		}
	}
	if !strings.HasPrefix(expected["nanokvm-release"], "5.") {
		return nil, errors.New("Stable must offer a NanoKVM OS 5 release")
	}
	return expected, nil
}

func verifyMajorPlan(db, plan string, targets map[string]string) error {
	versions := parseInstalledDB(db)
	for _, line := range strings.Split(plan, "\n") {
		action, name, detail, ok := parseAPKStep(line)
		if !ok {
			if apkStepLine.MatchString(strings.TrimSpace(line)) {
				return fmt.Errorf("cannot verify APK operation: %s", line)
			}
			continue
		}
		if action == "Purging" {
			delete(versions, name)
			continue
		}
		if _, after, changes := strings.Cut(detail, " -> "); changes {
			detail = after
		}
		versions[name] = detail
	}
	for _, name := range majorCore {
		if versions[name] != targets[name] {
			return fmt.Errorf("Stable requires %s=%s; the APK solver selected %q", name, targets[name], versions[name])
		}
	}
	for _, alias := range []string{"nanokvm-i2c-tools", "nanokvm-openssl", "nanokvm-exfatprogs"} {
		if versions[alias] != "" {
			return fmt.Errorf("the APK plan retains obsolete package %s", alias)
		}
	}
	return nil
}

func worldPackageName(entry string) string {
	name := strings.TrimPrefix(entry, "!")
	if i := strings.IndexAny(name, "@=<>~"); i >= 0 {
		name = name[:i]
	}
	return name
}

func requireBridgeVersion() error {
	installed, err := installedVersions()
	if err != nil {
		return err
	}
	version := installed["nanokvm-release"]
	if !strings.HasPrefix(version, "4.") || compareAPKVersions(version, "4.3.2-r0") < 0 {
		return errors.New("the 4.x channel selector requires NanoKVM OS 4.3.2 or a later 4.x release")
	}
	return nil
}

func installMajorUpgrade(ctx context.Context, repo string, run func(...string) error) error {
	args := append([]string{"--repositories-file=/dev/null", "--repository=" + repo, "search", "--exact"}, majorCore...)
	var index, diagnostics strings.Builder
	query := apkrun.Command(ctx, apkExecutable, args...)
	query.Stdout, query.Stderr = &index, &diagnostics
	if err := query.Run(); err != nil {
		return fmt.Errorf("cannot read signed Stable repository: %w: %s", err, diagnostics.String())
	}
	targets, err := majorTargets(index.String())
	if err != nil {
		return err
	}

	world, err := os.ReadFile(worldPath)
	if err != nil {
		return err
	}
	const floor = "nanokvm-release>=5.0.0_alpha0"
	for _, entry := range strings.Fields(string(world)) {
		if worldPackageName(entry) == "nanokvm-release" &&
			entry != "nanokvm-release" && entry != floor && !strings.HasPrefix(entry, "nanokvm-release><") {
			return fmt.Errorf("remove the APK world constraint %s before changing major versions", entry)
		}
	}
	normalize := exec.CommandContext(ctx, "/bin/sh", "-c", apkrollback.MajorWorldPlan)
	normalize.Stdin = strings.NewReader(string(world))
	normalize.Stderr = os.Stderr
	changes, err := normalize.Output()
	if err != nil {
		return fmt.Errorf("cannot translate legacy APK selections: %w", err)
	}
	for _, change := range strings.Split(strings.TrimSpace(string(changes)), "\n") {
		if change == "" {
			continue
		}
		args := append([]string{"--no-network", "--repositories-file=/dev/null"}, strings.Fields(change)...)
		if err := run(args...); err != nil {
			return fmt.Errorf("cannot transfer legacy APK selections: %w", err)
		}
	}

	// The release APK pins the revisions which can decrease. APK commits
	// its world and package changes together; a successful install leaves a
	// persistent 5.x floor and no temporary constraints to remove on reboot.
	// Keep using the just-refreshed index throughout this solve.
	args = []string{"--cache-max-age=1440", "add", floor}
	simulated, err := apkrun.Command(ctx, apkExecutable, append(append([]string{}, args...), "--simulate")...).CombinedOutput()
	if err != nil {
		return fmt.Errorf("cannot upgrade to Stable: %s", strings.TrimSpace(string(simulated)))
	}
	db, err := os.ReadFile(installedDBPath)
	if err != nil {
		return err
	}
	if err := verifyMajorPlan(string(db), string(simulated), targets); err != nil {
		return err
	}
	if err := run(args...); err != nil {
		return fmt.Errorf("installing NanoKVM OS 5 failed: %w", err)
	}
	db, err = os.ReadFile(installedDBPath)
	if err != nil {
		return err
	}
	return verifyMajorPlan(string(db), "", targets)
}
