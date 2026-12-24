/** 运行时绑定与配置 */
export interface Env {
  DB: D1Database;
  /** 设备侧 API Key（固件 X-API-Key） */
  API_KEY: string;
  /** JWT 签名密钥（前端登录态） */
  JWT_SECRET: string;
  /** 环境标识 */
  API_ENV: string;
  /** 设备在线判定阈值（秒） */
  DEVICE_ONLINE_THRESHOLD_SEC: string;
  /** 是否允许 CORS 任意来源（测试环境 true） */
  CORS_ORIGIN?: string;
  /** 仅本地调试用：为 true 时 forgot-password 在响应中回显重置令牌（生产必须关闭） */
  ALLOW_RESET_TOKEN_RESPONSE?: string;
}

/** 统一响应信封，与 PHP Response 类保持一致 */
export interface ApiResponse<T = unknown> {
  success: boolean;
  message: string;
  data?: T;
  error_code?: string;
  timestamp: number;
}

/** 分页结果 */
export interface Paginated<T> {
  items: T[];
  total: number;
  page: number;
  page_size: number;
  total_pages: number;
}

/** 登录用户上下文 */
export interface AuthUser {
  id: number;
  username: string;
  is_admin: boolean;
  email?: string | null;
}

/** 请求上下文 */
export interface RequestContext {
  req: Request;
  env: Env;
  url: URL;
  params: Record<string, string>;
  query: URLSearchParams;
  user?: AuthUser;
  body?: Record<string, unknown>;
}

/** 路由处理器 */
export type Handler = (ctx: RequestContext) => Promise<Response> | Response;

/** 路由条目 */
export interface Route {
  method: string;
  /** 路径模板，支持 :param 占位符 */
  pattern: string;
  handler: Handler;
  /** 是否需要登录态（JWT 或 API Key） */
  auth?: 'none' | 'user' | 'admin' | 'device' | 'user_or_device';
}
