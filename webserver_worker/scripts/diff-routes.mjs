import fs from 'fs';
import path from 'path';

// ---- 读取 PHP 契约 ----
const contract = JSON.parse(
  fs.readFileSync('E:/QwenPaw Documents/InkClock/temp/php_contract.json', 'utf-8'),
);
const phpRoutes = new Set(
  contract.routes.map(([m, p]) => `${m} ${p.replace(/\{[^}]+\}/g, ':p').replace(/:\w+/g, ':p')}`),
);

// ---- 读取 Worker 路由 ----
const srcDir = path.join(process.cwd(), 'src', 'controllers');
const files = fs.readdirSync(srcDir).filter((f) => f.endsWith('.ts'));

const workerRoutes = new Set();
for (const f of files) {
  const content = fs.readFileSync(path.join(srcDir, f), 'utf-8');
  const re = /method:\s*'(GET|POST|PUT|DELETE|PATCH)'\s*,\s*pattern:\s*'([^']+)'/g;
  let m;
  while ((m = re.exec(content)) !== null) {
    // 归一化：把具名参数统一成 :p
    const norm = m[2].replace(/:\w+/g, ':p');
    workerRoutes.add(`${m[1]} ${norm}`);
  }
}

// ---- 比对 ----
const onlyPhp = [...phpRoutes].filter((r) => !workerRoutes.has(r));
const onlyWorker = [...workerRoutes].filter((r) => !phpRoutes.has(r));

console.log('='.repeat(64));
console.log(`PHP 路由（归一化去重）: ${phpRoutes.size}`);
console.log(`Worker 路由（归一化去重）: ${workerRoutes.size}`);
console.log('='.repeat(64));

if (onlyPhp.length === 0 && onlyWorker.length === 0) {
  console.log('\n✅ 完全一致，无缺失、无多余。\n');
} else {
  if (onlyPhp.length) {
    console.log('\n❌ PHP 有、Worker 缺失：');
    onlyPhp.forEach((r) => console.log(`   ${r}`));
  }
  if (onlyWorker.length) {
    console.log('\n⚠️  Worker 有、PHP 没有：');
    onlyWorker.forEach((r) => console.log(`   ${r}`));
  }
}
console.log('\n注：归一化会把 /api/user/{id} 与 /api/user/:id 视为同一路由，');
console.log('    故数量可能少于原始 118（存在同路径不同参数名的情况）。');
