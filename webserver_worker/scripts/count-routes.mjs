import fs from 'fs';
import path from 'path';

const srcDir = path.join(process.cwd(), 'src', 'controllers');
const files = fs.readdirSync(srcDir).filter((f) => f.endsWith('.ts'));

let total = 0;
const perFile = [];

for (const f of files) {
  const content = fs.readFileSync(path.join(srcDir, f), 'utf-8');
  // 匹配 { method: 'GET', pattern: '/api/...' }（允许跨行定义）
  const matches = content.match(/method:\s*'(GET|POST|PUT|DELETE|PATCH)'\s*,\s*pattern:\s*'([^']+)'/g) || [];
  perFile.push({ file: f, count: matches.length });
  total += matches.length;
}

perFile.sort((a, b) => b.count - a.count);
console.log('='.repeat(56));
for (const p of perFile) {
  console.log(`  ${p.file.padEnd(20)} ${String(p.count).padStart(3)} 条`);
}
console.log('='.repeat(56));
console.log(`  合计 ${' '.repeat(14)} ${String(total).padStart(3)} 条`);
console.log('='.repeat(56));
