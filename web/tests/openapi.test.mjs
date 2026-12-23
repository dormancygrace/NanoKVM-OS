import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { test } from 'node:test';

const spec = JSON.parse(readFileSync(new URL('../public/openapi.json', import.meta.url), 'utf8'));

function sources(directory) {
  return readdirSync(directory, { recursive: true, withFileTypes: true })
    .filter((entry) => entry.isFile() && entry.name.endsWith('.cpp'))
    .map((entry) => readFileSync(`${entry.parentPath}/${entry.name}`, 'utf8'))
    .join('\n');
}

test('every described route is one of the server', () => {
  const server = sources(new URL('../../server-cpp/src', import.meta.url).pathname);
  for (const [path, methods] of Object.entries(spec.paths)) {
    for (const method of Object.keys(methods)) {
      assert.ok(server.includes(`add("${method.toUpperCase()}", "${path}"`), `${method} ${path}`);
    }
  }
});

test('every reference has its target, and every operation an id of its own', () => {
  const ids = new Set();
  const visit = (value) => {
    if (!value || typeof value !== 'object') return;
    if (typeof value.$ref === 'string') {
      const target = value.$ref
        .slice(2)
        .split('/')
        .reduce((node, key) => node?.[key], spec);
      assert.ok(target, value.$ref);
    }
    if (typeof value.operationId === 'string') {
      assert.ok(!ids.has(value.operationId), value.operationId);
      ids.add(value.operationId);
    }
    Object.values(value).forEach(visit);
  };
  visit(spec);
  assert.ok(ids.size > 0);
});
