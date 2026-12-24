/**
 * 路由匹配引擎
 *
 * 支持 :param 占位符与 * 通配，采用「先具体后通配」的匹配优先级，
 * 避免 PHP 版路由中可能出现的通配吞并具体路径问题。
 */

import type { Route } from './types';

export interface MatchResult {
  route: Route;
  params: Record<string, string>;
}

interface CompiledRoute {
  route: Route;
  regex: RegExp;
  keys: string[];
  /** 通配路由优先级低于具体路由 */
  isWildcard: boolean;
  /** 字面量段数量，越多越具体 */
  literalCount: number;
}

export class Router {
  private compiled: CompiledRoute[] = [];

  add(route: Route): this {
    const { regex, keys, isWildcard, literalCount } = compilePattern(route.pattern);
    this.compiled.push({ route, regex, keys, isWildcard, literalCount });
    return this;
  }

  addAll(routes: Route[]): this {
    for (const r of routes) this.add(r);
    return this;
  }

  /** 查找匹配路由；同方法内按「具体度」排序后取第一个 */
  match(method: string, path: string): MatchResult | null {
    const candidates = this.compiled.filter(
      (c) => c.route.method === method && c.regex.test(path),
    );

    if (candidates.length === 0) return null;

    // 具体路由优先：非通配 > 字面量段多 > 定义顺序
    candidates.sort((a, b) => {
      if (a.isWildcard !== b.isWildcard) return a.isWildcard ? 1 : -1;
      return b.literalCount - a.literalCount;
    });

    const chosen = candidates[0];
    const m = chosen.regex.exec(path);
    const params: Record<string, string> = {};
    if (m) {
      chosen.keys.forEach((key, i) => {
        const v = m[i + 1];
        if (v !== undefined) {
          // 畸形百分号编码时保留原始串，不抛异常导致 500
          try {
            params[key] = decodeURIComponent(v);
          } catch {
            params[key] = v;
          }
        }
      });
    }
    return { route: chosen.route, params };
  }

  /** 列出已注册路由（调试用） */
  list(): Array<{ method: string; pattern: string; auth: string }> {
    return this.compiled.map((c) => ({
      method: c.route.method,
      pattern: c.route.pattern,
      auth: c.route.auth ?? 'none',
    }));
  }
}

function compilePattern(pattern: string): {
  regex: RegExp;
  keys: string[];
  isWildcard: boolean;
  literalCount: number;
} {
  const keys: string[] = [];
  let isWildcard = false;
  let literalCount = 0;

  const segments = pattern.split('/').filter(Boolean);
  const parts: string[] = [];

  for (const seg of segments) {
    if (seg === '*') {
      isWildcard = true;
      parts.push('(.*)');
      keys.push('wildcard');
    } else if (seg.startsWith(':')) {
      parts.push('([^/]+)');
      keys.push(seg.slice(1));
    } else if (seg.startsWith('{') && seg.endsWith('}')) {
      parts.push('([^/]+)');
      keys.push(seg.slice(1, -1));
    } else {
      literalCount++;
      parts.push(seg.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'));
    }
  }

  const regex = new RegExp(`^/${parts.join('/')}/?$`);
  return { regex, keys, isWildcard, literalCount };
}
