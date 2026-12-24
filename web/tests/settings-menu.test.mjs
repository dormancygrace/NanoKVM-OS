import assert from 'node:assert/strict';
import test from 'node:test';

import { builtinMenu, orderMenu } from '../src/pages/desktop/menu/settings/menu.ts';
import {
  isSettingsGroup,
  isSettingsSet,
  resolveSettingsTab,
  settingsCollectionOf,
  settingsGroupOf,
  settingsGroups,
  settingsParentOf,
  settingsSetOf,
  settingsSetPages
} from '../src/pages/desktop/menu/settings/tabs.ts';

const ids = builtinMenu.map((entry) => entry.id);
const known = new Set(ids);
// what is at the top of the navigation beside the groups
const topLevel = new Set(['dashboard', 'account', 'files', 'camera', 'about']);

test('every menu entry has one place in the navigation', () => {
  assert.equal(new Set(ids).size, ids.length, 'an id is listed twice');
  for (const id of ids) {
    const parent = settingsParentOf(id);
    if (isSettingsGroup(id) || topLevel.has(id)) {
      assert.equal(parent, undefined, `${id} is at the top`);
    } else {
      assert.ok(parent && known.has(parent), `${id} is under an entry of the menu`);
    }
  }
});

test('every group, row with tabs and collection is in the menu', () => {
  for (const group of settingsGroups) assert.ok(known.has(group), group);
  for (const id of ids.filter(isSettingsSet)) {
    assert.ok(settingsGroupOf(id), `${id} is in a group`);
    const pages = settingsSetPages(id);
    assert.ok(pages.length > 1, `${id} has tabs`);
    for (const page of pages) {
      assert.ok(known.has(page), `${page} is in the menu`);
      assert.equal(settingsSetOf(page), id);
      assert.equal(settingsGroupOf(page), settingsGroupOf(id));
    }
  }
  for (const id of ids) {
    const list = settingsCollectionOf(id);
    if (list) assert.ok(known.has(list), `${id} opens from ${list}`);
  }
});

test('the navigation order keeps every entry, each after what owns it', () => {
  const ordered = orderMenu(builtinMenu).map((entry) => entry.id);
  assert.deepEqual([...ordered].sort(), [...ids].sort());
  for (const [index, id] of ordered.entries()) {
    const parent = settingsParentOf(id);
    if (parent) assert.ok(ordered.indexOf(parent) < index, `${id} follows ${parent}`);
  }
  assert.deepEqual(
    ordered.filter((id) => isSettingsGroup(id)),
    [...settingsGroups]
  );
});

test('an address that names a group or a row opens a page', () => {
  for (const id of ids.filter((id) => isSettingsGroup(id) || isSettingsSet(id))) {
    const page = resolveSettingsTab(id);
    assert.ok(
      known.has(page) && !isSettingsGroup(page) && !isSettingsSet(page),
      `${id} -> ${page}`
    );
    assert.equal(settingsGroupOf(page), isSettingsGroup(id) ? id : settingsGroupOf(id));
  }
  assert.equal(resolveSettingsTab('usb'), 'usb-composition');
  assert.equal(resolveSettingsTab('system-upkeep'), settingsSetPages('system-upkeep')[0]);
});

test('addresses of pages that moved or merged still open one', () => {
  for (const old of [
    'vpn-overview',
    'system-memory',
    'services',
    'software',
    'device',
    'security',
    'system-bmc',
    'network-tailscale',
    'services-host-sensors'
  ]) {
    const page = resolveSettingsTab(old);
    assert.ok(known.has(page), `${old} -> ${page}`);
    assert.ok(!isSettingsGroup(page) && !isSettingsSet(page), `${old} opens a page`);
  }
  // pages that changed group keep their ids
  assert.equal(settingsGroupOf('computer-agent'), 'host');
  assert.equal(settingsGroupOf('network-webrtc'), 'access');
  assert.equal(settingsGroupOf('services-ups'), 'monitoring');
  assert.equal(settingsGroupOf('software-packages'), 'system');
  assert.equal(settingsGroupOf('vpn-wireguard'), 'network');
  assert.equal(settingsGroupOf('about-licenses'), undefined);
});
