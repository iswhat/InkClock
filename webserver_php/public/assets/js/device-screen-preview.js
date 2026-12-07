/**
 * 墨水屏预览页共享脚本
 *
 * 用途：让 12 个 device-screen-*.html 预览页显示真实数据，
 *      而不是永远停留在写死的示例值上。
 *
 * 支持两种数据来源（优先级从高到低）：
 *   1. URL 查询参数，例如：
 *      device-screen-2.13inch.html?time=09:30&date=2026-12-25&week=星期五
 *        &lunar=农历冬月初七&temp=18&cond=多云&battery=42&notify=7
 *        &sensor_temp=21.5&sensor_hum=48&sensor_air=良
 *   2. 什么都不传时，自动使用当前真实时间与系统默认示例值。
 *
 * 设计取舍：
 *   - 保持单文件、零依赖，直接 <script src> 引入即可；
 *   - 用 textContent 而非 innerHTML 赋值，天然避免 XSS；
 *   - 找不到对应元素就静默跳过，不抛错，兼容两种布局（大小屏）。
 */
(function () {
  'use strict';

  var params = new URLSearchParams(window.location.search);

  function get(key, fallback) {
    var v = params.get(key);
    return (v === null || v === '') ? fallback : v;
  }

  // ---- 时间与日期 ----
  var now = new Date();

  var weekNames = ['星期日', '星期一', '星期二', '星期三', '星期四', '星期五', '星期六'];

  function pad(n) {
    return n < 10 ? '0' + n : String(n);
  }

  var timeText = get('time', pad(now.getHours()) + ':' + pad(now.getMinutes()));
  var dateText = get('date',
    now.getFullYear() + '-' + pad(now.getMonth() + 1) + '-' + pad(now.getDate()));
  var weekText = get('week', weekNames[now.getDay()]);
  var lunarText = get('lunar', '农历示例');

  // ---- 天气 ----
  var tempText = get('temp', '23°C');
  var condText = get('cond', '☀️');

  // ---- 状态栏 ----
  var batteryText = get('battery', '75%');
  var notifyText = get('notify', '3');

  // ---- 传感器 ----
  var sensorTemp = get('sensor_temp', '25.5°');
  var sensorHum = get('sensor_hum', '60%');
  var sensorAir = get('sensor_air', '优');

  /**
   * 安全写入：元素不存在时静默跳过
   */
  function setText(selector, text) {
    var el = document.querySelector(selector);
    if (el) {
      el.textContent = text;
    }
  }

  function ready(fn) {
    if (document.readyState === 'loading') {
      document.addEventListener('DOMContentLoaded', fn);
    } else {
      fn();
    }
  }

  ready(function () {
    // 时间
    setText('.time-display', timeText);

    // 日期区（小屏两行：公历 + 农历）
    var dateRows = document.querySelectorAll('.date-section .date-row');
    if (dateRows.length > 0) {
      dateRows[0].textContent = dateText + ' ' + weekText;
    }
    if (dateRows.length > 1) {
      dateRows[1].textContent = lunarText;
    }
    // 大屏布局里可能用单个日期节点
    setText('.date-section', dateRows.length > 0 ? '' : (dateText + ' ' + weekText));

    // 天气
    setText('.weather-temp', tempText + ' ' + condText);

    // 状态栏：电量百分比与通知数
    var batterySpan = document.querySelector('.status-bar span:not(.notify)');
    if (batterySpan) {
      batterySpan.textContent = batteryText;
    }
    // 通知数（emoji 后面的数字）
    var statusSpans = document.querySelectorAll('.status-bar > span');
    for (var i = 0; i < statusSpans.length; i++) {
      var t = statusSpans[i].textContent || '';
      if (t.indexOf('🔔') !== -1) {
        statusSpans[i].textContent = '🔔 ' + notifyText;
      }
    }

    // 传感器三项
    var sensorItems = document.querySelectorAll('.sensor-section span');
    if (sensorItems.length >= 1) sensorItems[0].textContent = '🌡️' + sensorTemp;
    if (sensorItems.length >= 2) sensorItems[1].textContent = '💧' + sensorHum;
    if (sensorItems.length >= 3) sensorItems[2].textContent = '🌿' + sensorAir;

    // 电池电量条宽度
    var level = document.querySelector('.battery-level');
    if (level) {
      var pct = parseInt(batteryText.replace(/[^\d]/g, ''), 10);
      if (!isNaN(pct) && pct >= 0 && pct <= 100) {
        level.style.width = pct + '%';
        // 低于 20% 转为红色提示
        level.style.background = pct < 20 ? '#e53935' : '#4caf50';
      }
    }
  });
})();
