/**
 * InkClock Worker test runner
 * Starts wrangler dev, waits for ready, runs tests, shuts down.
 * NOTE: keep this file ASCII-only to avoid Windows encoding issues.
 */

import { spawn } from 'node:child_process';
import { setTimeout as sleep } from 'node:timers/promises';

const NODE = process.env.NODE_BIN || 'node';
const PORT = 8790;
const BASE = `http://127.0.0.1:${PORT}`;

console.log('Starting wrangler dev ...');
const child = spawn(
  NODE,
  ['node_modules/wrangler/bin/wrangler.js', 'dev', '--port', String(PORT), '--local', '--ip', '127.0.0.1'],
  {
    cwd: process.cwd(),
    stdio: ['pipe', 'pipe', 'pipe'],
    env: { ...process.env, NO_COLOR: '1', FORCE_COLOR: '0' },
  },
);

let output = '';
child.stdout.on('data', (d) => {
  output += d.toString();
});
child.stderr.on('data', () => {});

let ready = false;
for (let i = 0; i < 90; i++) {
  await sleep(1000);
  try {
    const r = await fetch(`${BASE}/health`);
    if (r.ok) {
      ready = true;
      break;
    }
  } catch {
    /* keep waiting */
  }
}

if (!ready) {
  console.error('Server failed to start:\n' + output);
  child.kill();
  process.exit(2);
}

console.log('Server ready. Running tests.\n');

let pass = 0;
let fail = 0;
const failures = [];

function record(name, ok, detail) {
  if (ok) {
    pass++;
    console.log(`  PASS  ${name}`);
  } else {
    fail++;
    failures.push(`${name} -> ${detail}`);
    console.log(`  FAIL  ${name}  ->  ${detail}`);
  }
}

async function req(method, path, { body, token, apiKey } = {}) {
  const headers = {};
  if (body) headers['Content-Type'] = 'application/json';
  if (token) headers['Authorization'] = `Bearer ${token}`;
  if (apiKey) headers['X-API-Key'] = apiKey;
  const res = await fetch(`${BASE}${path}`, {
    method,
    headers,
    body: body ? JSON.stringify(body) : undefined,
  });
  let json = null;
  try {
    json = await res.json();
  } catch {
    /* empty */
  }
  return { status: res.status, json };
}

const section = (t) => console.log(`\n[${t}]`);

try {
  /* ---------- 1. basic ---------- */
  section('1. Basic endpoints');
  {
    const r = await req('GET', '/health');
    record('health check', r.status === 200 && r.json?.success === true, `status=${r.status}`);
    record('D1 connected', r.json?.data?.database === 'ok', `database=${r.json?.data?.database}`);
  }
  {
    const r = await req('GET', '/');
    record('service info', r.json?.data?.service === 'InkClock API', `service=${r.json?.data?.service}`);
    record('route count is 118', r.json?.data?.routes === 118, `routes=${r.json?.data?.routes}`);
  }
  {
    const r = await req('GET', '/api/status');
    record('status endpoint', r.status === 200 && typeof r.json?.data?.devices === 'number', `status=${r.status}`);
  }

  /* ---------- 2. user flow ---------- */
  section('2. User flow');
  const stamp = Date.now().toString(36);
  const adminUser = `admin_${stamp}`;
  const adminPass = 'Admin12345';
  {
    const r = await req('POST', '/api/user/first-admin', {
      body: { username: adminUser, password: adminPass },
    });
    record('create first admin', r.status === 201, `status=${r.status} msg=${r.json?.message}`);
    if (r.status !== 201) {
      // 库中已有管理员：测试无法获得 admin 身份，提前说明并退出
      console.log('\n  NOTE: admin already exists; this run cannot obtain admin privileges.');
      console.log('  NOTE: reset local D1 to get a clean run:');
      console.log('  NOTE:   npx wrangler d1 execute inkclock --local --command "DELETE FROM users"');
      child.kill('SIGTERM');
      await sleep(800);
      process.exit(3);
    }
  }
  let token = null;
  {
    const r = await req('POST', '/api/user/login', {
      body: { username: adminUser, password: adminPass },
    });
    const okLogin = r.status === 200 && !!r.json?.data?.token;
    record('login issues JWT', okLogin, `status=${r.status} msg=${r.json?.message}`);
    if (okLogin) token = r.json.data.token;
  }
  {
    const r = await req('POST', '/api/user/login', {
      body: { username: adminUser, password: 'WrongPass123' },
    });
    record('wrong password rejected', r.status === 401, `status=${r.status}`);
  }

  /* ---------- 3. auth ---------- */
  section('3. Auth control');
  {
    const r = await req('GET', '/api/user/info');
    record('anonymous access denied', r.status === 401, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user/info', { token });
    record('JWT access ok', r.status === 200 && r.json?.success === true, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user', { token });
    record('admin lists users', r.status === 200 && Array.isArray(r.json?.data?.items), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/system/info', { token });
    record('admin hits system api', r.status === 200, `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/device', { body: { mac_address: 'AA:BB:CC:DD:EE:01' } });
    record('device register without key denied', r.status === 401, `status=${r.status}`);
  }

  /* ---------- 4. password policy ---------- */
  section('4. Password policy');
  {
    const r = await req('POST', '/api/user/register', { body: { username: `weak_${stamp}`, password: '123' } });
    record('short password rejected', r.status === 400, `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/user/register', { body: { username: `letters_${stamp}`, password: 'abcdefgh' } });
    record('letters-only password rejected', r.status === 400, `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/user/register', { body: { username: `good_${stamp}`, password: 'GoodPass123' } });
    record('valid password accepted', r.status === 201, `status=${r.status} msg=${r.json?.message}`);
  }

  /* ---------- 5. business ---------- */
  section('5. Business endpoints');
  {
    const r = await req('GET', '/api/device', { token });
    record('device list paginated', r.status === 200 && r.json?.data?.total_pages !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/group', { token });
    record('group list', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/group', { token, body: { name: `group_${stamp}` } });
    record('create group', r.status === 201, `status=${r.status} msg=${r.json?.message}`);
  }
  {
    const r = await req('GET', '/api/group/tree', { token });
    record('group tree', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/tag', { token, body: { name: `tag_${stamp}`, color: '#ff0000' } });
    record('create tag', r.status === 201, `status=${r.status} msg=${r.json?.message}`);
  }
  {
    const r = await req('GET', '/api/firmware', { token });
    record('firmware list', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/plugin', { token });
    record('plugin list', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/plugin/initialize', { token });
    record('initialize builtin plugins', r.status === 200 && r.json?.data?.total === 5, `created=${r.json?.data?.created}`);
  }
  {
    const r = await req('GET', '/api/plugin/stats', { token });
    record('plugin stats', r.status === 200 && r.json?.data?.total === 5, `total=${r.json?.data?.total}`);
  }
  {
    const r = await req('GET', '/api/notification', { token });
    record('notification list', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/notification/publish', {
      token,
      body: { title: 'test notice', content: 'hello' },
    });
    record('publish notification', r.status === 201, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/notification/unread-count', { token });
    record('unread count', r.status === 200 && r.json?.data?.unread === 1, `unread=${r.json?.data?.unread}`);
  }
  {
    const r = await req('GET', '/api/monitoring/status', { token });
    record('monitoring status', r.status === 200 && r.json?.data?.devices_total !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/monitoring/logs', { token });
    record('log analysis', r.status === 200 && Array.isArray(r.json?.data?.logs), `status=${r.status}`);
  }

  /* ---------- 6. errors ---------- */
  section('6. Error handling');
  {
    const r = await req('GET', '/api/nonexistent');
    record('unknown route 404', r.status === 404 && r.json?.error_code === 'NOT_FOUND', `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user/99999', { token });
    record('missing resource 404', r.status === 404, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/gateway/unknown/path', { token });
    record('gateway fallback explicit', r.status === 404 && r.json?.error_code === 'NOT_IMPLEMENTED', `status=${r.status}`);
  }

  /* ---------- 7. route priority ---------- */
  section('7. Route priority');
  {
    const r = await req('GET', '/api/group/tree', { token });
    record('/api/group/tree beats :id', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/plugin/pending', { token });
    record('/api/plugin/pending beats :id', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/firmware/active/E1001', { token });
    record('/api/firmware/active/:model routed', r.status === 404 || r.status === 200, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/health');
    record('/api/health alias works', r.status === 200, `status=${r.status}`);
  }
} catch (e) {
  console.error('\nTest exception: ' + e.message);
  fail++;
}

console.log('\n' + '='.repeat(62));
console.log(`  PASS: ${pass}    FAIL: ${fail}    TOTAL: ${pass + fail}`);
console.log('='.repeat(62));

if (failures.length) {
  console.log('\nFailures:');
  failures.forEach((f) => console.log('  - ' + f));
}

child.kill('SIGTERM');
await sleep(800);
process.exit(fail === 0 ? 0 : 1);
