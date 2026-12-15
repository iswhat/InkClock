/**
 * 内嵌 HTML 资源
 *
 * 从 web_server.cpp 拆出。原文件 3190 行里有 1517 行是页面文本（47.6%），
 * 与 HTTP 路由、鉴权、业务逻辑混在一处，改一个按钮样式要翻三千行。
 *
 * 这些页面与 webserver_php/public/ 下的 Web 前端职责重叠：设备自己
 * 起的配置页只用于"没连上外网时改 WiFi/看状态"这种应急场景。若要统一
 * 维护，后续可考虑改为从 SPIFFS 加载，届时只需替换本文件的数据来源，
 * web_server.cpp 的逻辑无需改动。
 */

#include "web_server.h"


const char* WebServerManager::login_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>登录 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <main>
            <section class="login-section">
                <h2>用户登录</h2>
                <form action="/login" method="post">
                    <div class="form-group">
                        <label for="username">用户名:</label>
                        <input type="text" id="username" name="username" required>
                    </div>
                    <div class="form-group">
                        <label for="password">密码:</label>
                        <input type="password" id="password" name="password" required>
                    </div>
                    <div class="form-group">
                        <button type="submit">登录</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
</body>
</html>)=====";

const char* WebServerManager::index_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
                <li><a href="/logout">退出登录</a></li>
            </ul>
        </nav>
        <main>
            <section class="status-section">
                <h2>设备状态</h2>
                <div class="status-item">
                    <span class="label">IP地址:</span>
                    <span class="value" id="ip-address">加载中...</span>
                </div>
                <div class="status-item">
                    <span class="label">MAC地址:</span>
                    <span class="value" id="mac-address">加载中...</span>
                </div>
                <div class="status-item">
                    <span class="label">当前时间:</span>
                    <span class="value" id="current-time">加载中...</span>
                </div>
                <div class="status-item">
                    <span class="label">系统状态:</span>
                    <span class="value" id="system-status">加载中...</span>
                </div>
            </section>
            <section class="quick-actions">
                <h2>快速操作</h2>
                <button onclick="refreshDisplay()">刷新显示</button>
                <button onclick="factoryReset()">恢复出厂设置</button>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载设备状态
        function loadStatus() {
            fetch('/api/status')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('ip-address').textContent = data.ip_address;
                    document.getElementById('mac-address').textContent = data.mac_address;
                    document.getElementById('current-time').textContent = data.time;
                    document.getElementById('system-status').textContent = data.status;
                });
        }
        
        // 刷新显示
        function refreshDisplay() {
            fetch('/api/refresh')
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                });
        }
        
        // 恢复出厂设置
        function factoryReset() {
            if (confirm('确定要恢复出厂设置吗？')) {
                fetch('/factory_reset')
                    .then(() => {
                        alert('恢复出厂设置成功，设备将重启');
                    });
            }
        }
        
        // 页面加载完成后加载状态
        window.onload = loadStatus;
    </script>
</body>
</html>)=====";

const char* WebServerManager::settings_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>设置 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
            </ul>
        </nav>
        <main>
            <section class="settings-section">
                <h2>系统设置</h2>
                <form action="/update_settings" method="post">
                    <div class="form-group">
                        <label for="ntp_server">NTP服务器:</label>
                        <input type="text" id="ntp_server" name="ntp_server" value="pool.ntp.org">
                    </div>
                    <div class="form-group">
                        <label for="timezone">时区:</label>
                        <select id="timezone" name="timezone">
                            <option value="8">UTC+8 (中国)</option>
                            <option value="0">UTC+0 (格林威治)</option>
                            <option value="-5">UTC-5 (美国东部)</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <label for="update_interval">更新间隔 (分钟):</label>
                        <input type="number" id="update_interval" name="update_interval" value="15" min="1" max="60">
                    </div>
                    <div class="form-group">
                        <label for="display_mode">显示模式:</label>
                        <select id="display_mode" name="display_mode">
                            <option value="1">时钟模式</option>
                            <option value="2">日历模式</option>
                            <option value="3">天气模式</option>
                            <option value="4">混合模式</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <label for="low_power_mode">低功耗模式:</label>
                        <input type="checkbox" id="low_power_mode" name="low_power_mode">
                    </div>
                    <div class="form-group">
                        <label for="geo_location">地理位置:</label>
                        <input type="text" id="geo_location" name="geo_location" placeholder="城市名称">
                    </div>
                    
                    <div class="form-group">
                        <h3>功能模块</h3>
                    </div>
                    <div class="form-group">
                        <label for="enable_audio">音频功能:</label>
                        <input type="checkbox" id="enable_audio" name="enable_audio">
                    </div>
                    <div class="form-group">
                        <label for="enable_bluetooth">蓝牙功能:</label>
                        <input type="checkbox" id="enable_bluetooth" name="enable_bluetooth">
                    </div>
                    <div class="form-group">
                        <label for="enable_camera">摄像头功能:</label>
                        <input type="checkbox" id="enable_camera" name="enable_camera">
                    </div>
                    <div class="form-group">
                        <label for="enable_stock">股票功能:</label>
                        <input type="checkbox" id="enable_stock" name="enable_stock">
                    </div>
                    <div class="form-group">
                        <label for="enable_message">消息功能:</label>
                        <input type="checkbox" id="enable_message" name="enable_message">
                    </div>
                    <div class="form-group">
                        <label for="enable_font">字体功能:</label>
                        <input type="checkbox" id="enable_font" name="enable_font">
                    </div>
                    <div class="form-group">
                        <label for="enable_plugin">插件功能:</label>
                        <input type="checkbox" id="enable_plugin" name="enable_plugin">
                    </div>
                    <div class="form-group">
                        <label for="enable_webclient">Web客户端功能:</label>
                        <input type="checkbox" id="enable_webclient" name="enable_webclient">
                    </div>
                    <div class="form-group">
                        <label for="enable_scene">场景管理功能:</label>
                        <input type="checkbox" id="enable_scene" name="enable_scene">
                    </div>
                    <div class="form-group">
                        <label for="enable_ipv6">IPv6功能:</label>
                        <input type="checkbox" id="enable_ipv6" name="enable_ipv6">
                    </div>
                    <div class="form-group">
                        <label for="enable_firmware">固件更新功能:</label>
                        <input type="checkbox" id="enable_firmware" name="enable_firmware" checked>
                    </div>
                    <div class="form-group">
                        <label for="enable_touch">触摸功能:</label>
                        <input type="checkbox" id="enable_touch" name="enable_touch">
                    </div>
                    <div class="form-group">
                        <label for="enable_tf_card">TF卡功能:</label>
                        <input type="checkbox" id="enable_tf_card" name="enable_tf_card">
                    </div>
                    <div class="form-group">
                        <label for="enable_tf_card_management">TF卡管理功能:</label>
                        <input type="checkbox" id="enable_tf_card_management" name="enable_tf_card_management">
                    </div>
                    <div class="form-group">
                        <label for="enable_alarm_display">报警显示功能:</label>
                        <input type="checkbox" id="enable_alarm_display" name="enable_alarm_display">
                    </div>
                    
                    <div class="form-group">
                        <button type="submit">保存设置</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
</body>
</html>)=====";

const char* WebServerManager::plugin_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>插件管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
            </ul>
        </nav>
        <main>
            <section class="plugins-section">
                <h2>已安装插件</h2>
                <div class="plugin-list" id="plugin-list">
                    <!-- 插件列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>添加插件</h2>
                <form action="/add_plugin" method="post" enctype="multipart/form-data">
                    <div class="form-group">
                        <label for="plugin_file">选择插件文件:</label>
                        <input type="file" id="plugin_file" name="plugin_file" accept=".bin">
                    </div>
                    <div class="form-group">
                        <button type="submit">上传插件</button>
                    </div>
                </form>
                <a href="/plugin_list">浏览推荐插件</a>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载插件列表
        function loadPlugins() {
            fetch('/api/plugins')
                .then(response => response.json())
                .then(data => {
                    const pluginList = document.getElementById('plugin-list');
                    if (data.plugins && data.plugins.length > 0) {
                        pluginList.innerHTML = '';
                        data.plugins.forEach(plugin => {
                            const pluginItem = document.createElement('div');
                            pluginItem.className = 'plugin-item';
                            pluginItem.innerHTML = `
                                <h3>${plugin.name}</h3>
                                <p>版本: ${plugin.version}</p>
                                <p>描述: ${plugin.description}</p>
                                <p>状态: ${plugin.enabled ? '已启用' : '已禁用'}</p>
                                <button onclick="togglePlugin('${plugin.id}', ${!plugin.enabled})">
                                    ${plugin.enabled ? '禁用' : '启用'}
                                </button>
                                <button onclick="deletePlugin('${plugin.id}')">删除</button>
                            `;
                            pluginList.appendChild(pluginItem);
                        });
                    } else {
                        pluginList.innerHTML = '<p>暂无已安装插件</p>';
                    }
                });
        }
        
        // 切换插件状态
        function togglePlugin(id, enable) {
            fetch(`/api/plugin/${id}/${enable ? 'enable' : 'disable'}`)
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                    loadPlugins();
                });
        }
        
        // 删除插件
        function deletePlugin(id) {
            if (confirm('确定要删除该插件吗？')) {
                fetch(`/api/plugin/${id}/delete`)
                    .then(response => response.json())
                    .then(data => {
                        alert(data.message);
                        loadPlugins();
                    });
            }
        }
        
        // 页面加载完成后加载插件列表
        window.onload = loadPlugins;
    </script>
</body>
</html>)=====";

const char* WebServerManager::plugin_list_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>推荐插件 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
            </ul>
        </nav>
        <main>
            <section class="plugin-list-section">
                <h2>推荐插件</h2>
                <div class="plugin-grid">
                    <div class="plugin-card">
                        <h3>天气插件</h3>
                        <p>显示实时天气和天气预报</p>
                        <p>版本: 1.0.0</p>
                        <button>安装</button>
                    </div>
                    <div class="plugin-card">
                        <h3>股票插件</h3>
                        <p>显示股票市场数据</p>
                        <p>版本: 1.0.0</p>
                        <button>安装</button>
                    </div>
                    <div class="plugin-card">
                        <h3>消息推送插件</h3>
                        <p>接收和显示消息通知</p>
                        <p>版本: 1.0.0</p>
                        <button>安装</button>
                    </div>
                    <div class="plugin-card">
                        <h3>智能家居插件</h3>
                        <p>控制智能家居设备</p>
                        <p>版本: 1.0.0</p>
                        <button>安装</button>
                    </div>
                </div>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
</body>
</html>)=====";

const char* WebServerManager::fonts_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>字体管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
            </ul>
        </nav>
        <main>
            <section class="fonts-section">
                <h2>已安装字体</h2>
                <div class="font-list" id="font-list">
                    <!-- 字体列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>上传字体</h2>
                <form action="/upload_font" method="post" enctype="multipart/form-data">
                    <div class="form-group">
                        <label for="font_file">选择字体文件:</label>
                        <input type="file" id="font_file" name="font_file" accept=".ttf,.otf">
                    </div>
                    <div class="form-group">
                        <button type="submit">上传字体</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载字体列表
        function loadFonts() {
            fetch('/api/fonts')
                .then(response => response.json())
                .then(data => {
                    const fontList = document.getElementById('font-list');
                    if (data.fonts && data.fonts.length > 0) {
                        fontList.innerHTML = '';
                        data.fonts.forEach(font => {
                            const fontItem = document.createElement('div');
                            fontItem.className = 'font-item';
                            fontItem.innerHTML = `
                                <h3>${font.name}</h3>
                                <p>大小: ${font.size}KB</p>
                                <button onclick="setDefaultFont('${font.id}')">设为默认</button>
                                <button onclick="deleteFont('${font.id}')">删除</button>
                            `;
                            fontList.appendChild(fontItem);
                        });
                    } else {
                        fontList.innerHTML = '<p>暂无已安装字体</p>';
                    }
                });
        }
        
        // 设置默认字体
        function setDefaultFont(id) {
            fetch(`/api/font/${id}/setdefault`)
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                });
        }
        
        // 删除字体
        function deleteFont(id) {
            if (confirm('确定要删除该字体吗？')) {
                fetch(`/api/font/${id}/delete`)
                    .then(response => response.json())
                    .then(data => {
                        alert(data.message);
                        loadFonts();
                    });
            }
        }
        
        // 页面加载完成后加载字体列表
        window.onload = loadFonts;
    </script>
</body>
</html>)=====";

const char* WebServerManager::tfcard_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>TF卡管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
            </ul>
        </nav>
        <main>
            <section class="tfcard-section">
                <h2>TF卡状态</h2>
                <div class="tfcard-status" id="tfcard-status">
                    <!-- TF卡状态将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>文件管理</h2>
                <div class="file-list" id="file-list">
                    <!-- 文件列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载TF卡状态
        function loadTFCardStatus() {
            fetch('/api/tfcard/status')
                .then(response => response.json())
                .then(data => {
                    const tfcardStatus = document.getElementById('tfcard-status');
                    if (data.exists) {
                        tfcardStatus.innerHTML = `
                            <div class="status-item">
                                <span class="label">状态:</span>
                                <span class="value">已挂载</span>
                            </div>
                            <div class="status-item">
                                <span class="label">总容量:</span>
                                <span class="value">${data.total_space}MB</span>
                            </div>
                            <div class="status-item">
                                <span class="label">可用容量:</span>
                                <span class="value">${data.free_space}MB</span>
                            </div>
                        `;
                    } else {
                        tfcardStatus.innerHTML = '<p>未检测到TF卡</p>';
                    }
                });
        }
        
        // 加载文件列表
        function loadFileList() {
            fetch('/api/tfcard/files')
                .then(response => response.json())
                .then(data => {
                    const fileList = document.getElementById('file-list');
                    if (data.files && data.files.length > 0) {
                        fileList.innerHTML = '';
                        data.files.forEach(file => {
                            const fileItem = document.createElement('div');
                            fileItem.className = 'file-item';
                            fileItem.innerHTML = `
                                <span>${file.name}</span>
                                <span>${file.size}KB</span>
                                <button onclick="deleteFile('${file.name}')">删除</button>
                            `;
                            fileList.appendChild(fileItem);
                        });
                    } else {
                        fileList.innerHTML = '<p>TF卡为空</p>';
                    }
                });
        }
        
        // 删除文件
        function deleteFile(filename) {
            if (confirm(`确定要删除文件 ${filename} 吗？`)) {
                fetch(`/api/tfcard/delete?file=${filename}`)
                    .then(response => response.json())
                    .then(data => {
                        alert(data.message);
                        loadFileList();
                    });
            }
        }
        
        // 页面加载完成后加载状态
        window.onload = function() {
            loadTFCardStatus();
            loadFileList();
        };
    </script>
</body>
</html>)=====";

const char* WebServerManager::stocks_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>股票管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/messages">消息管理</a></li>
                <li><a href="/stocks">股票管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
                <li><a href="/logout">退出登录</a></li>
            </ul>
        </nav>
        <main>
            <section class="stocks-section">
                <h2>股票管理</h2>
                <div class="stock-list" id="stock-list">
                    <!-- 股票列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>添加股票</h2>
                <form onsubmit="addStock(event)">
                    <div class="form-group">
                        <label for="stock-code">股票代码:</label>
                        <input type="text" id="stock-code" name="stock-code" required>
                    </div>
                    <div class="form-group">
                        <label for="stock-market">市场:</label>
                        <select id="stock-market" name="stock-market">
                            <option value="sh">上海</option>
                            <option value="sz">深圳</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <button type="submit">添加股票</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载股票列表
        function loadStocks() {
            fetch('/api/stock/list')
                .then(response => response.json())
                .then(data => {
                    const stockList = document.getElementById('stock-list');
                    if (data.stocks && data.stocks.length > 0) {
                        stockList.innerHTML = '';
                        data.stocks.forEach((stock, index) => {
                            const stockItem = document.createElement('div');
                            stockItem.className = 'stock-item';
                            stockItem.innerHTML = `
                                <h3>${stock.name} (${stock.code})</h3>
                                <div class="stock-info">
                                    <span class="price ${stock.change >= 0 ? 'up' : 'down'}">${stock.price.toFixed(2)}</span>
                                    <span class="change ${stock.change >= 0 ? 'up' : 'down'}">${stock.change >= 0 ? '+' : ''}${stock.change.toFixed(2)} (${stock.changePercent.toFixed(2)}%)</span>
                                </div>
                                <div class="stock-details">
                                    <span>开盘: ${stock.open.toFixed(2)}</span>
                                    <span>最高: ${stock.high.toFixed(2)}</span>
                                    <span>最低: ${stock.low.toFixed(2)}</span>
                                    <span>成交量: ${stock.volume}</span>
                                </div>
                                <div class="stock-chart">
                                    <canvas id="chart-${index}"></canvas>
                                </div>
                                <div class="stock-actions">
                                    <button onclick="deleteStock(${index})">删除</button>
                                </div>
                            `;
                            stockList.appendChild(stockItem);
                            
                            // 绘制股票走势图
                            if (stock.chartData && stock.chartData.length > 0) {
                                setTimeout(() => {
                                    drawStockChart(index, stock.chartData);
                                }, 100);
                            }
                        });
                    } else {
                        stockList.innerHTML = '<p>暂无股票</p>';
                    }
                });
        }
        
        // 绘制股票走势图
        function drawStockChart(index, chartData) {
            const canvas = document.getElementById(`chart-${index}`);
            if (!canvas) return;
            
            const ctx = canvas.getContext('2d');
            const prices = chartData.map(point => point.price);
            const times = chartData.map(point => point.time);
            
            new Chart(ctx, {
                type: 'line',
                data: {
                    labels: times,
                    datasets: [{
                        label: '价格',
                        data: prices,
                        borderColor: '#333',
                        backgroundColor: 'rgba(0, 123, 255, 0.1)',
                        borderWidth: 1,
                        tension: 0.1
                    }]
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    plugins: {
                        legend: {
                            display: false
                        }
                    },
                    scales: {
                        y: {
                            beginAtZero: false
                        }
                    }
                }
            });
        }
        
        // 添加股票
        function addStock(event) {
            event.preventDefault();
            const code = document.getElementById('stock-code').value;
            const market = document.getElementById('stock-market').value;
            
            fetch('/api/stock/add?code=' + encodeURIComponent(code) + '&market=' + market)
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                    if (data.success) {
                        loadStocks();
                        document.getElementById('stock-code').value = '';
                    }
                });
        }
        
        // 删除股票
        function deleteStock(index) {
            if (confirm('确定要删除该股票吗？')) {
                fetch('/api/stock/delete?index=' + index)
                    .then(response => response.json())
                    .then(data => {
                        alert(data.message);
                        if (data.success) {
                            loadStocks();
                        }
                    });
            }
        }
        
        // 页面加载完成后加载股票列表
        window.onload = loadStocks;
    </script>
</body>
</html>)=====";

const char* WebServerManager::messages_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>消息管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/messages">消息管理</a></li>
                <li><a href="/tfcard">TF卡管理</a></li>
                <li><a href="/logout">退出登录</a></li>
            </ul>
        </nav>
        <main>
            <section class="messages-section">
                <h2>消息管理</h2>
                <div class="message-list" id="message-list">
                    <!-- 消息列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>发送消息</h2>
                <form onsubmit="sendMessage(event)">
                    <div class="form-group">
                        <label for="sender">发送者:</label>
                        <input type="text" id="sender" name="sender" required>
                    </div>
                    <div class="form-group">
                        <label for="content">内容:</label>
                        <textarea id="content" name="content" required></textarea>
                    </div>
                    <div class="form-group">
                        <label for="priority">优先级:</label>
                        <select id="priority" name="priority">
                            <option value="0">低</option>
                            <option value="1" selected>普通</option>
                            <option value="2">高</option>
                            <option value="3">紧急</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <label for="category">类别:</label>
                        <select id="category" name="category">
                            <option value="0" selected>通用</option>
                            <option value="1">天气</option>
                            <option value="2">股票</option>
                            <option value="3">传感器</option>
                            <option value="4">系统</option>
                            <option value="5">通知</option>
                            <option value="6">报警</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <button type="submit">发送消息</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载消息列表
        function loadMessages() {
            fetch('/api/message/get')
                .then(response => response.json())
                .then(data => {
                    const messageList = document.getElementById('message-list');
                    if (data.messages && data.messages.length > 0) {
                        messageList.innerHTML = '';
                        data.messages.forEach(message => {
                            const messageItem = document.createElement('div');
                            messageItem.className = 'message-item ' + (message.read ? 'read' : 'unread');
                            messageItem.innerHTML = `
                                <h3>${message.sender}</h3>
                                <p>${message.content}</p>
                                <div class="message-meta">
                                    <span>时间: ${new Date(parseInt(message.timestamp)).toLocaleString()}</span>
                                    <span>优先级: ${getPriorityText(message.priority)}</span>
                                    <span>类别: ${getCategoryText(message.category)}</span>
                                    <span>状态: ${message.read ? '已读' : '未读'}</span>
                                </div>
                                <div class="message-actions">
                                    ${!message.read ? '<button onclick="markAsRead(\'' + message.id + '\')">标记为已读</button>' : ''}
                                    <button onclick="deleteMessage(\'' + message.id + '\')">删除</button>
                                </div>
                            `;
                            messageList.appendChild(messageItem);
                        });
                    } else {
                        messageList.innerHTML = '<p>暂无消息</p>';
                    }
                });
        }
        
        // 发送消息
        function sendMessage(event) {
            event.preventDefault();
            const sender = document.getElementById('sender').value;
            const content = document.getElementById('content').value;
            const priority = document.getElementById('priority').value;
            const category = document.getElementById('category').value;
            
            fetch('/api/push?sender=' + encodeURIComponent(sender) + '&content=' + encodeURIComponent(content) + '&priority=' + priority + '&category=' + category)
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                    if (data.success) {
                        loadMessages();
                        document.getElementById('sender').value = '';
                        document.getElementById('content').value = '';
                    }
                });
        }
        
        // 标记消息为已读
        function markAsRead(id) {
            fetch('/api/message/mark-read?id=' + id)
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                    if (data.success) {
                        loadMessages();
                    }
                });
        }
        
        // 删除消息
        function deleteMessage(id) {
            if (confirm('确定要删除该消息吗？')) {
                fetch('/api/message/delete?id=' + id)
                    .then(response => response.json())
                    .then(data => {
                        alert(data.message);
                        if (data.success) {
                            loadMessages();
                        }
                    });
            }
        }
        
        // 获取优先级文本
        function getPriorityText(priority) {
            const priorities = ['低', '普通', '高', '紧急'];
            return priorities[priority] || '普通';
        }
        
        // 获取类别文本
        function getCategoryText(category) {
            const categories = ['通用', '天气', '股票', '传感器', '系统', '通知', '报警'];
            return categories[category] || '通用';
        }
        
        // 页面加载完成后加载消息列表
        window.onload = loadMessages;
    </script>
</body>
</html>)=====";

const char* WebServerManager::wifi_config_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>WiFi配置 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <main>
            <section class="settings-section">
                <h2>WiFi配置</h2>
                <form action="/update_wifi_config" method="post">
                    <div class="form-group">
                        <label for="ssid">WiFi SSID:</label>
                        <input type="text" id="ssid" name="ssid" required>
                    </div>
                    <div class="form-group">
                        <label for="password">WiFi密码:</label>
                        <input type="password" id="password" name="password" required>
                    </div>
                    <div class="form-group">
                        <button type="submit">保存配置</button>
                    </div>
                </form>
                <div class="status-section">
                    <h3>WiFi状态</h3>
                    <div id="wifi-status">加载中...</div>
                </div>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载WiFi状态
        function loadWiFiStatus() {
            fetch('/api/wifi/status')
                .then(response => response.json())
                .then(data => {
                    const statusDiv = document.getElementById('wifi-status');
                    if (data.connected) {
                        statusDiv.innerHTML = `
                            <div class="status-item">
                                <span class="label">状态:</span>
                                <span class="value">已连接</span>
                            </div>
                            <div class="status-item">
                                <span class="label">SSID:</span>
                                <span class="value">${data.ssid}</span>
                            </div>
                            <div class="status-item">
                                <span class="label">IP地址:</span>
                                <span class="value">${data.ip_address}</span>
                            </div>
                        `;
                    } else {
                        statusDiv.innerHTML = `
                            <div class="status-item">
                                <span class="label">状态:</span>
                                <span class="value">未连接</span>
                            </div>
                            <div class="status-item">
                                <span class="label">模式:</span>
                                <span class="value">${data.mode}</span>
                            </div>
                        `;
                    }
                });
        }
        
        // 页面加载完成后加载状态
        window.onload = loadWiFiStatus;
    </script>
</body>
</html>)=====";

const char* WebServerManager::style_css = R"=====(/* 全局样式 */
* {
    box-sizing: border-box;
    margin: 0;
    padding: 0;
}

body {
    font-family: Arial, sans-serif;
    line-height: 1.6;
    color: #333;
    background-color: #f4f4f4;
}

.container {
    max-width: 1200px;
    margin: 0 auto;
    padding: 20px;
}

/* 头部样式 */
header {
    background-color: #333;
    color: #fff;
    padding: 20px;
    text-align: center;
    margin-bottom: 20px;
    border-radius: 5px;
}

header h1 {
    margin-bottom: 10px;
}

/* 导航样式 */
nav {
    background-color: #444;
    margin-bottom: 20px;
    border-radius: 5px;
}

nav ul {
    list-style: none;
    display: flex;
    flex-wrap: wrap;
}

nav ul li {
    flex: 1;
    text-align: center;
}

nav ul li a {
    display: block;
    padding: 15px;
    color: #fff;
    text-decoration: none;
    transition: background-color 0.3s;
}

nav ul li a:hover {
    background-color: #555;
}

/* 主内容样式 */
main {
    background-color: #fff;
    padding: 20px;
    border-radius: 5px;
    box-shadow: 0 2px 5px rgba(0,0,0,0.1);
}

section {
    margin-bottom: 30px;
}

section h2 {
    margin-bottom: 20px;
    color: #333;
    border-bottom: 2px solid #333;
    padding-bottom: 10px;
}

/* 状态项目样式 */
.status-item {
    display: flex;
    justify-content: space-between;
    margin-bottom: 10px;
    padding: 10px;
    background-color: #f9f9f9;
    border-radius: 3px;
}

.status-item .label {
    font-weight: bold;
}

/* 表单样式 */
.form-group {
    margin-bottom: 15px;
}

.form-group label {
    display: block;
    margin-bottom: 5px;
    font-weight: bold;
}

.form-group input[type="text"],
.form-group input[type="number"],
.form-group select {
    width: 100%;
    padding: 8px;
    border: 1px solid #ddd;
    border-radius: 3px;
}

.form-group button {
    padding: 10px 20px;
    background-color: #333;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.form-group button:hover {
    background-color: #555;
}

/* 快速操作按钮 */
.quick-actions {
    display: flex;
    gap: 10px;
    margin-top: 20px;
}

.quick-actions button {
    padding: 10px 20px;
    background-color: #333;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.quick-actions button:hover {
    background-color: #555;
}

/* 插件列表样式 */
.plugin-list {
    margin-top: 20px;
}

.plugin-item {
    background-color: #f9f9f9;
    padding: 15px;
    margin-bottom: 10px;
    border-radius: 3px;
    border-left: 4px solid #333;
}

.plugin-item h3 {
    margin-bottom: 10px;
}

.plugin-item button {
    margin-right: 10px;
    padding: 5px 10px;
    background-color: #333;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.plugin-item button:hover {
    background-color: #555;
}

/* 插件网格样式 */
.plugin-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(250px, 1fr));
    gap: 20px;
    margin-top: 20px;
}

.plugin-card {
    background-color: #f9f9f9;
    padding: 20px;
    border-radius: 5px;
    text-align: center;
    box-shadow: 0 2px 5px rgba(0,0,0,0.1);
}

.plugin-card h3 {
    margin-bottom: 10px;
}

.plugin-card button {
    margin-top: 15px;
    padding: 8px 15px;
    background-color: #333;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.plugin-card button:hover {
    background-color: #555;
}

/* 字体列表样式 */
.font-list {
    margin-top: 20px;
}

.font-item {
    background-color: #f9f9f9;
    padding: 15px;
    margin-bottom: 10px;
    border-radius: 3px;
    border-left: 4px solid #333;
}

.font-item h3 {
    margin-bottom: 10px;
}

.font-item button {
    margin-right: 10px;
    padding: 5px 10px;
    background-color: #333;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.font-item button:hover {
    background-color: #555;
}

/* 文件列表样式 */
.file-list {
    margin-top: 20px;
}

.file-item {
    display: flex;
    justify-content: space-between;
    align-items: center;
    background-color: #f9f9f9;
    padding: 10px;
    margin-bottom: 5px;
    border-radius: 3px;
}

.file-item button {
    padding: 5px 10px;
    background-color: #d9534f;
    color: #fff;
    border: none;
    border-radius: 3px;
    cursor: pointer;
    transition: background-color 0.3s;
}

.file-item button:hover {
    background-color: #c9302c;
}

/* 底部样式 */
footer {
    background-color: #333;
    color: #fff;
    text-align: center;
    padding: 15px;
    margin-top: 20px;
    border-radius: 5px;
}

/* 响应式设计 */
@media (max-width: 768px) {
    nav ul {
        flex-direction: column;
    }
    
    nav ul li {
        text-align: left;
    }
    
    .quick-actions {
        flex-direction: column;
    }
    
    .plugin-grid {
        grid-template-columns: 1fr;
    }
}
)=====";

// 用户管理页（原为 handleUserManagement 内的局部 String）
// 定义（声明见下）
const char* user_management_html = R"=====(<!DOCTYPE html>
<html>
<head>
    <title>用户管理 - InkClock</title>
    <link rel="stylesheet" type="text/css" href="/style.css">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <div class="container">
        <header>
            <h1>InkClock</h1>
            <p>家用网络智能墨水屏万年历</p>
        </header>
        <nav>
            <ul>
                <li><a href="/">首页</a></li>
                <li><a href="/settings">设置</a></li>
                <li><a href="/plugins">插件管理</a></li>
                <li><a href="/fonts">字体管理</a></li>
                <li><a href="/users">用户管理</a></li>
                <li><a href="/logout">退出登录</a></li>
            </ul>
        </nav>
        <main>
            <section class="users-section">
                <h2>用户管理</h2>
                <div class="user-list" id="user-list">
                    <!-- 用户列表将通过JavaScript加载 -->
                    <p>加载中...</p>
                </div>
                <h2>添加用户</h2>
                <form onsubmit="addUser(event)">
                    <div class="form-group">
                        <label for="username">用户名:</label>
                        <input type="text" id="username" name="username" required>
                    </div>
                    <div class="form-group">
                        <label for="password">密码:</label>
                        <input type="password" id="password" name="password" required>
                    </div>
                    <div class="form-group">
                        <label for="role">角色:</label>
                        <select id="role" name="role">
                            <option value="0">管理员</option>
                            <option value="1">普通用户</option>
                            <option value="2">访客</option>
                        </select>
                    </div>
                    <div class="form-group">
                        <button type="submit">添加用户</button>
                    </div>
                </form>
            </section>
        </main>
        <footer>
            <p>&copy; 2025 InkClock</p>
        </footer>
    </div>
    <script>
        // 加载用户列表
        function loadUsers() {
            fetch('/api/users')
                .then(response => response.json())
                .then(data => {
                    const userList = document.getElementById('user-list');
                    if (data.users && data.users.length > 0) {
                        userList.innerHTML = '';
                        data.users.forEach(user => {
                            const userItem = document.createElement('div');
                            userItem.className = 'user-item';
                            userItem.innerHTML = `
                                <h3>${user.username}</h3>
                                <p>角色: ${getRoleText(user.role)}</p>
                                <p>状态: ${user.enabled ? '启用' : '禁用'}</p>
                                <button onclick="editUser('${user.username}')">编辑</button>
                                <button onclick="deleteUser('${user.username}')">删除</button>
                            `;
                            userList.appendChild(userItem);
                        });
                    } else {
                        userList.innerHTML = '<p>暂无用户</p>';
                    }
                });
        }
        
        // 添加用户
        function addUser(event) {
            event.preventDefault();
            const username = document.getElementById('username').value;
            const password = document.getElementById('password').value;
            const role = document.getElementById('role').value;
            
            fetch('/add_user', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/x-www-form-urlencoded'
                },
                body: `username=${encodeURIComponent(username)}&password=${encodeURIComponent(password)}&role=${role}`
            })
            .then(response => response.json())
            .then(data => {
                alert(data.message);
                if (data.success) {
                    loadUsers();
                    document.getElementById('username').value = '';
                    document.getElementById('password').value = '';
                }
            });
        }
        
        // 编辑用户
        function editUser(username) {
            // 这里可以实现编辑用户的逻辑
            alert('编辑用户功能开发中');
        }
        
        // 删除用户
        function deleteUser(username) {
            if (confirm('确定要删除用户 ' + username + ' 吗？')) {
                fetch('/delete_user', {
                    method: 'POST',
                    headers: {
                        'Content-Type': 'application/x-www-form-urlencoded'
                    },
                    body: `username=${encodeURIComponent(username)}`
                })
                .then(response => response.json())
                .then(data => {
                    alert(data.message);
                    if (data.success) {
                        loadUsers();
                    }
                });
            }
        }
        
        // 获取角色文本
        function getRoleText(role) {
            const roles = ['管理员', '普通用户', '访客'];
            return roles[role] || '未知';
        }
        
        // 页面加载完成后加载用户列表
        window.onload = loadUsers;
    </script>
</body>
</html>)=====";
