import assert from 'node:assert/strict';
import test from 'node:test';

import {
  agentInfo,
  defaultPinned,
  groupSensors,
  isShown,
  memorySize,
  newerVersion,
  pinnedSensors,
  sensorFill,
  sensorKey,
  sensorParts,
  sensorTone,
  sensorValue,
  systemModel,
  tileColumns,
  uptimeParts,
  viewOverrides
} from '../src/lib/host-sensors.ts';

const s = (hw, type, name, kind, value) => ({ hw, type, name, kind, value });

test('parts are listed processor and board first, readings by kind', () => {
  const groups = groupSensors([
    s('Disk', 'storage', 'Temperature', 'temperature', 40),
    s('Board', 'motherboard', 'Fan #1', 'fan', 900),
    s('Odd', 'other', 'X', 'factor', 1),
    s('CPU', 'cpu', 'Package', 'power', 65),
    s('CPU', 'cpu', 'Core', 'temperature', 51.26),
    s('CPU', 'cpu', 'Core 2', 'temperature', 50)
  ]);
  assert.deepEqual(
    groups.map((group) => group.hardware),
    ['CPU', 'Board', 'Disk', 'Odd']
  );
  assert.deepEqual(
    groups[0].sensors.map((sensor) => sensor.name),
    ['Core', 'Core 2', 'Package']
  );
});

test('a value is printed with the unit of its kind', () => {
  assert.equal(sensorValue(s('', '', '', 'temperature', 51.26)), '51.3 °C');
  assert.equal(sensorValue(s('', '', '', 'fan', 912.4)), '912 RPM');
  assert.equal(sensorValue(s('', '', '', 'voltage', 12.0961)), '12.096 V');
  assert.equal(sensorValue(s('', '', '', 'factor', 1)), '1.00');
});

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

test('a rate of bytes is printed in the unit that keeps it short', () => {
  assert.equal(sensorValue(s('', '', '', 'throughput', 0)), '0 B/s');
  assert.equal(sensorValue(s('', '', '', 'throughput', 999)), '999 B/s');
  assert.equal(sensorValue(s('', '', '', 'throughput', 150000)), '146 KB/s');
  assert.equal(sensorValue(s('', '', '', 'throughput', 3355443)), '3.2 MB/s');
  assert.deepEqual(sensorParts(s('', '', '', 'temperature', 54)), { value: '54.0', unit: '°C' });
});

test('a share and a temperature have a top; a hot part and a full disk ask for attention', () => {
  assert.equal(sensorFill(s('', '', 'Used Space', 'load', 62)), 62);
  assert.equal(sensorFill(s('', '', 'Core', 'temperature', 120)), 100);
  assert.equal(sensorFill(s('', '', 'Fan', 'fan', 900)), undefined);
  assert.equal(sensorTone(s('', 'cpu', 'Core', 'temperature', 79)), undefined);
  assert.equal(sensorTone(s('', 'cpu', 'Core', 'temperature', 85)), 'warning');
  assert.equal(sensorTone(s('', 'cpu', 'Core', 'temperature', 95)), 'danger');
  assert.equal(sensorTone(s('', 'storage', 'Used Space', 'load', 96)), 'danger');
  // A busy processor is not a fault.
  assert.equal(sensorTone(s('', 'other', 'Processor load', 'load', 100)), undefined);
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

test('what the computer is, printed', () => {
  assert.equal(systemModel({ vendor: 'Supermicro', model: 'X13SAE-F' }), 'Supermicro X13SAE-F');
  assert.equal(systemModel({ vendor: 'Dell Inc.', model: 'Dell Inc. R740' }), 'Dell Inc. R740');
  assert.equal(systemModel({ model: 'Raspberry Pi 5' }), 'Raspberry Pi 5');
  assert.equal(systemModel(undefined), '');
  assert.equal(memorySize(67108864000), '62.5 GiB');
  assert.equal(memorySize(536870912), '512 MiB');
  assert.equal(memorySize(0), '');
  assert.deepEqual(uptimeParts(3567600), { days: 41, hours: 7, minutes: 0 });
  assert.equal(uptimeParts(undefined), undefined);
});

test('the tiles of the overview stand in even rows, as many a row as fit', () => {
  // room for four a row: nine stand three by three, not four, four and one
  assert.equal(tileColumns(9, 4 * 140 + 3 * 8), 3);
  assert.equal(tileColumns(9, 5 * 140 + 4 * 8), 5);
  assert.equal(tileColumns(7, 4 * 140 + 3 * 8), 4);
  assert.equal(tileColumns(12, 4 * 140 + 3 * 8), 4);
  assert.equal(tileColumns(3, 2000), 3);
  // too narrow for two, or not measured yet: one a row
  assert.equal(tileColumns(9, 200), 1);
  assert.equal(tileColumns(9, 0), 1);
  assert.equal(tileColumns(0, 600), 1);
});
