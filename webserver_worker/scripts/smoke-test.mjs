/**
 * InkClock Worker 端到端冒烟测试
 * 用 Node 原生 fetch（Node 22 已内置）逐项验证接口。
 */

const BASE = process.env.BASE || 'http://127.0.0.1:8790';

let pass = 0;
let fail = 0;
const failures = [];

function record(name, ok, detail) {
  if (ok) {
    pass++;
    console.log(`  PASS  ${name}`);
  } else {
    fail++;
    failures.push({ name, detail });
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
    /* 空响应 */
  }
  return { status: res.status, json };
}

function section(title) {
  console.log(`\n${title}`);
}

(async () => {
  console.log('='.repeat(62));
  console.log('  InkClock Worker 端到端冒烟测试');
  console.log(`  目标: ${BASE}`);
  console.log('='.repeat(62));

  // ---- 1. 基础接口 ----
  section('[1] 基础接口');
  {
    const r = await req('GET', '/health');
    record('健康检查', r.status === 200 && r.json?.success === true, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/');
    record('服务信息', r.status === 200 && r.json?.data?.service === 'InkClock API', `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/status');
    record('状态接口', r.status === 200 && typeof r.json?.data?.devices === 'number', `status=${r.status}`);
  }

  // ---- 2. 用户流程 ----
  section('[2] 用户注册与登录');
  {
    const r = await req('GET', '/api/user/exist');
    record('用户存在检查', r.status === 200 && r.json?.download !== undefined || r.status === 200, `status=${r.status}`);
  }

  const adminUser = `admin_${Date.now()}`;
  {
    const r = await req('POST', '/api/user/first-admin', { body: { username: adminUser, password: 'Admin12345' } });
    // 已有用户时返回 409，同样视为逻辑正确
    record('创建管理员（或已存在）', r.status === 201 || r.status === 409, `status=${r.status} msg=${r.json?.message}`);
  }

  // 若 first-admin 失败（已存在），改用注册 + 直接登录既有账号
  let token = null;
  {
    const r = await req('POST', '/api/user/login', { body: { username: adminUser, password: 'Admin12345' } });
    const okLogin = r.status === 200 && !!r.json?.data?.token;
    record('管理员登录并签发 JWT', okLogin, `status=${r.status} msg=${r.json?.message}`);
    if (okLogin) token = r.json.data.token;
  }

  // 若上面失败，回退到内置 admin 账号
  if (!token) {
    const r = await req('POST', '/api/user/login', { body: { username: 'admin', password: 'Admin12345' } });
    if (r.status === 200) token = r.json.data.token;
  }

  // ---- 3. 鉴权 ----
  section('[3] 鉴权控制');
  {
    const r = await req('GET', '/api/user/info');
    record('无凭证访问被拒绝', r.status === 401, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user/info', { token });
    record('带 JWT 访问成功', r.status === 200 && r.json?.success === true, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user', { token });
    record('管理员列表用户', r.status === 200 && Array.isArray(r.json?.data?.items), `status=${r.status}`);
  }
  {
    const r = await req('POST', '/api/device', { body: { mac_address: 'AA:BB:CC:DD:EE:01', model: 'E1001' } });
    record('设备注册无 Key 被拒绝', r.status === 401, `status=${r.status}`);
  }

  // ---- 4. 密码校验 ----
  section('[4] 密码强度校验');
  {
    const r = await req('POST', '/api/user/register', { body: { username: 'weakuser', password: '123' } });
    record('弱密码被拒绝', r.status === 400, `status=${r.status} msg=${r.json?.message}`);
  }
  {
    const r = await req('POST', '/api/user/register', { body: { username: 'nouber', password: 'abcdefgh' } });
    record('纯字母密码被拒绝', r.status === 400, `status=${r.status} msg=${r.json?.message}`);
  }

  // ---- 5. 业务接口 ----
  section('[5] 业务接口');
  {
    const r = await req('GET', '/api/device', { token });
    record('设备列表分页结构', r.status === 200 && r.json?.data?.total_pages !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/group', { token });
    record('设备分组列表', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/tag', { token });
    record('设备标签列表', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/firmware', { token });
    record('固件版本列表', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/plugin', { token });
    record('插件列表', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/notification', { token });
    record('通知列表', r.status === 200 && r.json?.data?.items !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/monitoring/status', { token });
    record('监控状态', r.status === 200 && r.json?.data?.devices_total !== undefined, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/system/info', { token });
    record('系统信息', r.status === 200 && r.json?.data?.runtime === 'Cloudflare Workers', `status=${r.status}`);
  }

  // ---- 6. 错误处理 ----
  section('[6] 错误处理');
  {
    const r = await req('GET', '/api/nonexistent');
    record('不存在的路由返回 404', r.status === 404, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/user/99999', { token });
    record('不存在的资源返回 404', r.status === 404, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/gateway/unknown/path', { token });
    record('网关未实现接口明确报错', r.status === 404 && r.json?.error_code === 'NOT_IMPLEMENTED', `status=${r.status}`);
  }

  // ---- 7. 路由优先级 ----
  section('[7] 路由优先级（具体路由不被通配吞并）');
  {
    // /api/group/tree 必须命中 tree，而不是 /api/group/:id
    const r = await req('GET', '/api/group/tree', { token });
    record('/api/group/tree 命中具体路由', r.status === 200 && Array.isArray(r.json?.data), `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/tag/device_tags/IC-TEST', { token });
    record('/api/tag/device_tags/:id 命中', r.status === 200, `status=${r.status}`);
  }
  {
    const r = await req('GET', '/api/plugin/stats', { token });
    record('/api/plugin/stats 不被 :id 吞并', r.status === 200 && r.json?.data?.total !== undefined, `status=${r.status}`);
  }

  // ---- 汇总 ----
  console.log('\n' + '='.repeat(62));
  console.log(`  通过: ${pass}    失败: ${fail}    总计: ${pass + fail}`);
  console.log('='.repeat(62));

  if (failures.length) {
    console.log('\n失败明细:');
    for (const f of failures) console.log(`  - ${f.name}: ${f.detail}`);
  }

  process.exit(fail === 0 ? 0 : 1);
})().catch((e) => {
  console.error('测试执行异常:', e);
  process.exit(2);
});
