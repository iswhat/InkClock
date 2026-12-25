/**
 * InkClock 前端安全工具
 * 提供 HTML 转义函数，防止将 API 返回的用户数据直接拼入 innerHTML 造成 XSS。
 *
 * 用法：
 *   html += `<td>${esc(device.device_id)}</td>`;
 */
(function (global) {
  'use strict';

  var ESCAPE_MAP = {
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;',
    '`': '&#96;',
    '=': '&#61;',
    '/': '&#47;',
  };

  /**
   * 转义任意值，使其可安全插入 HTML 文本节点或属性值。
   * null / undefined 返回空字符串，避免渲染出 "null"。
   */
  function esc(value) {
    if (value === null || value === undefined) return '';
    return String(value).replace(/[&<>"'`=\/]/g, function (ch) {
      return ESCAPE_MAP[ch];
    });
  }

  /**
   * 仅允许 http/https/mailto 协议，用于 href/src 等 URL 属性。
   * 其他协议（javascript:、data: 等）返回空字符串。
   */
  function escUrl(url) {
    if (!url) return '';
    var s = String(url).trim();
    if (/^(https?:|mailto:|\/|\.\/|#)/i.test(s)) {
      return esc(s);
    }
    return '';
  }

  /**
   * 安全设置元素文本内容（优先使用 textContent，不存在时才回退）。
   */
  function setText(el, text) {
    if (!el) return;
    el.textContent = text === null || text === undefined ? '' : String(text);
  }

  global.InkSecurity = {
    esc: esc,
    escUrl: escUrl,
    setText: setText,
  };

  // 便捷别名
  global.esc = esc;

  /**
   * 把 URL 查询串里的 api_key 迁移到 Authorization: Bearer 头，
   * 避免密钥出现在访问日志、Referer 和浏览器历史中。
   * 兼容仍按旧写法拼 `?api_key=...` 的页面，无需逐个改写。
   */
  function installApiKeyHeaderMigration() {
    if (typeof global.fetch !== 'function' || global.fetch.__inkclockWrapped) return;
    var nativeFetch = global.fetch.bind(global);
    var wrapped = function (input, init) {
      try {
        var rawUrl = typeof input === 'string' ? input : (input && input.url) || '';
        if (rawUrl.indexOf('api_key=') !== -1) {
          var u = new URL(rawUrl, global.location.href);
          var key = u.searchParams.get('api_key');
          u.searchParams.delete('api_key');
          if (typeof input === 'string') {
            input = u.href;
          } else {
            input = new Request(u.href, input);
          }
          var opts = {};
          if (init) {
            for (var k in init) {
              if (Object.prototype.hasOwnProperty.call(init, k)) opts[k] = init[k];
            }
          }
          var headers = new Headers(opts.headers || (input && input.headers) || undefined);
          if (key && !headers.has('Authorization') && !headers.has('X-API-Key')) {
            headers.set('Authorization', 'Bearer ' + key);
          }
          opts.headers = headers;
          init = opts;
        }
      } catch (e) {
        // 解析失败时保持原请求
      }
      return nativeFetch(input, init);
    };
    wrapped.__inkclockWrapped = true;
    global.fetch = wrapped;
  }
  installApiKeyHeaderMigration();
})(window);
