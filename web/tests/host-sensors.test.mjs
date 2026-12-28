import assert from 'node:assert/strict';
import test from 'node:test';

import {
  agentInfo,
  defaultPinned,
  isShown,
  newerVersion,
  pinnedSensors,
  sensorKey,
  viewOverrides
} from '../src/lib/host-sensors.ts';

const s = (hw, type, name, kind, value) => ({ hw, type, name, kind, value });

test('the stored choice is the exceptions to the default, kept for absent readings', () => {
  const temp = s('CPU', 'cpu', 'Core', 'temperature', 50);
  const load = s('CPU', 'cpu', 'Total', 'load', 3);
  const gone = 'storage\tOld disk\ttemperature\tTemperature';
  const overrides = viewOverrides(
    [temp, load],
    { [sensorKey(temp)]: false, [sensorKey(load)]: false },
    { [gone]: false, [sensorKey(load)]: true }
  );
  // A hidden temperature is an exception; a hidden load is the default again.
  assert.deepEqual(overrides, { [gone]: false, [sensorKey(temp)]: false });
  assert.equal(isShown(temp, overrides), false);
  assert.equal(isShown(load, overrides), false);
  assert.equal(isShown(s('GPU', 'gpu', 'Core', 'temperature', 40), overrides), true);
});

test('the agent of a report and whether the add-on brings a newer one', () => {
  assert.deepEqual(agentInfo('nanokvm-sensors/1.2.3 windows'), {
    version: '1.2.3',
    system: 'windows'
  });
  assert.equal(agentInfo('fake/0'), undefined);
  assert.equal(newerVersion('1.10.0', '1.9.5'), true);
  assert.equal(newerVersion('1.0.0', '1.0.0'), false);
  assert.equal(newerVersion('1.0', '1.0.1'), false);
});

// What the two agents call the same things.
const linux = [
  s('Xeon (coretemp)', 'cpu', 'Core 0', 'temperature', 50),
  s('Xeon (coretemp)', 'cpu', 'Package id 0', 'temperature', 54),
  s('srv', 'other', 'Processor load', 'load', 18),
  s('Xeon', 'cpu', 'CPU Core #1', 'load', 30),
  s('srv', 'other', 'Memory used', 'load', 33),
  s('srv', 'other', 'Memory used', 'data', 21.3),
  s('nct6798', 'motherboard', 'fan1', 'fan', 0),
  s('nct6798', 'motherboard', 'fan2', 'fan', 1240),
  s('Samsung (nvme)', 'storage', 'Composite', 'temperature', 41),
  s('/ (nvme0n1p2)', 'storage', 'Used Space', 'load', 62),
  s('eno1', 'network', 'Download Speed', 'throughput', 3355443)
];
const windows = [
  s('AMD Ryzen 7', 'cpu', 'Core #1', 'load', 12),
  s('AMD Ryzen 7', 'cpu', 'CPU Total', 'load', 9),
  s('AMD Ryzen 7', 'cpu', 'Core (Tctl/Tdie)', 'temperature', 51.5),
  s('AMD Ryzen 7', 'cpu', 'Package', 'power', 38),
  s('Virtual Memory', 'memory', 'Memory', 'load', 20),
  s('Total Memory', 'memory', 'Memory', 'load', 41),
  s('NVIDIA RTX', 'gpu', 'GPU Core', 'temperature', 47),
  s('NVIDIA RTX', 'gpu', 'GPU Core', 'load', 3)
];

test('while none are chosen the overview shows the main readings, one of each', () => {
  assert.deepEqual(
    defaultPinned(linux).map((x) => `${x.name}/${x.kind}`),
    [
      'Package id 0/temperature',
      'Processor load/load',
      'Memory used/load',
      'fan2/fan',
      'Composite/temperature',
      'Used Space/load',
      'Download Speed/throughput'
    ]
  );
  assert.deepEqual(
    defaultPinned(windows).map((x) => `${x.hw}/${x.name}/${x.kind}`),
    [
      'AMD Ryzen 7/Core (Tctl/Tdie)/temperature',
      'AMD Ryzen 7/CPU Total/load',
      'Total Memory/Memory/load',
      'NVIDIA RTX/GPU Core/temperature',
      'AMD Ryzen 7/Package/power'
    ]
  );
  assert.deepEqual(defaultPinned([]), []);
});

test('the chosen readings are shown in the order chosen, those the report has', () => {
  const fan = linux[7];
  const net = linux[10];
  const chosen = [sensorKey(net), 'storage\tGone\ttemperature\tT', sensorKey(fan)];
  assert.deepEqual(pinnedSensors(linux, chosen), [net, fan]);
  assert.deepEqual(pinnedSensors(linux, []), defaultPinned(linux));
  assert.deepEqual(pinnedSensors(linux, undefined), defaultPinned(linux));
});
