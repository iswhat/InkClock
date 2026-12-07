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
})(window);
