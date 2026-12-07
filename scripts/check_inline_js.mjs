/**
 * 校验 HTML 内联 <script> 的 JS 语法。
 * 用法：node temp/check_inline_js.mjs
 */
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';

const pubDir = path.resolve('webserver_php/public');
const files = fs.readdirSync(pubDir).filter((f) => f.endsWith('.html'));

let errors = 0;
let checked = 0;

for (const file of files) {
  const full = path.join(pubDir, file);
  const html = fs.readFileSync(full, 'utf8');

  // 提取所有不含 src 的内联 script
  const re = /<script(?![^>]*\bsrc=)[^>]*>([\s\S]*?)<\/script>/gi;
  let m;
  let idx = 0;

  while ((m = re.exec(html)) !== null) {
    idx++;
    const code = m[1];
    if (!code.trim()) continue;

    // 计算该 script 在文件中的起始行，便于定位
    const line = html.slice(0, m.index).split('\n').length;

    try {
      new vm.Script(code, { filename: `${file}:inline#${idx}` });
      checked++;
    } catch (e) {
      errors++;
      console.log(`FAIL ${file}:<script#${idx}> @line ${line}`);
      console.log(`     ${e.message}`);
    }
  }
}

console.log(`\nchecked=${checked} files=${files.length} errors=${errors}`);
process.exit(errors > 0 ? 1 : 0);
