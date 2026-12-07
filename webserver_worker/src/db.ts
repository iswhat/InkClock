/**
 * D1 数据访问层
 *
 * 提供与 PHP Database 类语义接近的封装：
 *   - query / queryOne / execute
 *   - 分页查询
 *   - 列存在性检查（schema 迁移）
 */

export class Db {
  constructor(private readonly d1: D1Database) {}

  /** 查询多行 */
  async query<T = Record<string, unknown>>(sql: string, params: unknown[] = []): Promise<T[]> {
    const stmt = this.d1.prepare(sql);
    const bound = params.length ? stmt.bind(...params) : stmt;
    const res = await bound.all<T>();
    return (res.results ?? []) as T[];
  }

  /** 查询单行 */
  async queryOne<T = Record<string, unknown>>(sql: string, params: unknown[] = []): Promise<T | null> {
    const stmt = this.d1.prepare(sql);
    const bound = params.length ? stmt.bind(...params) : stmt;
    const row = await bound.first<T>();
    return (row as T) ?? null;
  }

  /** 查询单个标量值 */
  async scalar<T = number>(sql: string, params: unknown[] = []): Promise<T | null> {
    const row = await this.queryOne<Record<string, T>>(sql, params);
    if (!row) return null;
    const keys = Object.keys(row);
    return keys.length ? row[keys[0]] : null;
  }

  /** 执行写入，返回 last_row_id 与变更行数 */
  async execute(
    sql: string,
    params: unknown[] = [],
  ): Promise<{ lastRowId: number; changes: number }> {
    const stmt = this.d1.prepare(sql);
    const bound = params.length ? stmt.bind(...params) : stmt;
    const res = await bound.run();
    return {
      lastRowId: Number(res.meta.last_row_id ?? 0),
      changes: Number(res.meta.changes ?? 0),
    };
  }

  /** 批量执行（同一条 SQL 多次） */
  async batch(statements: D1PreparedStatement[]): Promise<D1Result[]> {
    return this.d1.batch(statements);
  }

  /** 分页查询：自动执行 COUNT */
  async paginate<T = Record<string, unknown>>(
    baseSql: string,
    params: unknown[],
    page: number,
    pageSize: number,
  ): Promise<{ items: T[]; total: number }> {
    // 用 COUNT(*) 包裹原查询
    const countSql = `SELECT COUNT(*) AS n FROM (${baseSql})`;
    const total = Number((await this.scalar<number>(countSql, params)) ?? 0);

    const offset = (page - 1) * pageSize;
    const items = await this.query<T>(`${baseSql} LIMIT ? OFFSET ?`, [...params, pageSize, offset]);
    return { items, total };
  }

  /** 检查某表是否有某列（用于 schema 迁移兼容） */
  async hasColumn(table: string, column: string): Promise<boolean> {
    try {
      const rows = await this.query<{ name: string }>(`PRAGMA table_info(${table})`);
      return rows.some((r) => r.name === column);
    } catch {
      return false;
    }
  }

  /** 检查表是否存在 */
  async hasTable(table: string): Promise<boolean> {
    const row = await this.queryOne<{ name: string }>(
      `SELECT name FROM sqlite_master WHERE type='table' AND name = ?`,
      [table],
    );
    return !!row;
  }

  /** 记录系统日志（失败不抛出，避免影响主流程） */
  async log(level: string, message: string, context?: unknown, userId?: number): Promise<void> {
    try {
      await this.execute(
        `INSERT INTO system_logs (level, message, context, user_id) VALUES (?, ?, ?, ?)`,
        [level, message, context ? JSON.stringify(context) : null, userId ?? null],
      );
    } catch {
      // 日志失败忽略
    }
  }
}

/** 从 D1 结果构造 Db 实例 */
export function createDb(d1: D1Database): Db {
  return new Db(d1);
}
