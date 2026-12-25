// 统一的菜单模板
const menuTemplate = `
<!-- Sidebar Menu -->
<nav class="mt-2">
    <ul class="nav nav-pills nav-sidebar flex-column" data-widget="treeview" role="menu" data-accordion="false">
        <!-- Add icons to the links using the .nav-icon class
             with font-awesome or any other icon font library -->
        <li class="nav-item">
            <a href="dashboard.html" class="nav-link">
                <i class="nav-icon fas fa-tachometer-alt"></i>
                <p>仪表盘</p>
            </a>
        </li>
        <li class="nav-item">
            <a href="devices.html" class="nav-link">
                <i class="nav-icon fas fa-microchip"></i>
                <p>设备管理</p>
            </a>
        </li>
        <li class="nav-item">
            <a href="messages.html" class="nav-link">
                <i class="nav-icon fas fa-envelope"></i>
                <p>消息管理</p>
            </a>
        </li>
        <li class="nav-item admin-only" style="display: none;">
            <a href="firmware.html" class="nav-link">
                <i class="nav-icon fas fa-download"></i>
                <p>固件管理</p>
            </a>
        </li>
        <li class="nav-item has-treeview">
            <a href="#" class="nav-link">
                <i class="nav-icon fas fa-sitemap"></i>
                <p>
                    设备分组
                    <i class="right fas fa-angle-left"></i>
                </p>
            </a>
            <ul class="nav nav-treeview">
                <li class="nav-item">
                    <a href="groups.html" class="nav-link">
                        <i class="far fa-circle nav-icon"></i>
                        <p>分组管理</p>
                    </a>
                </li>
                <li class="nav-item">
                    <a href="tags.html" class="nav-link">
                        <i class="far fa-circle nav-icon"></i>
                        <p>标签管理</p>
                    </a>
                </li>
            </ul>
        </li>
        <li class="nav-item">
            <a href="notifications.html" class="nav-link">
                <i class="nav-icon fas fa-bell"></i>
                <p>通知管理</p>
            </a>
        </li>
        <li class="nav-item">
            <a href="plugins.html" class="nav-link">
                <i class="nav-icon fas fa-puzzle-piece"></i>
                <p>插件管理</p>
            </a>
        </li>
        <!-- Admin only menu items -->
        <li class="nav-item has-treeview admin-only" style="display: none;">
            <a href="#" class="nav-link">
                <i class="nav-icon fas fa-user-shield"></i>
                <p>
                    管理员
                    <i class="right fas fa-angle-left"></i>
                </p>
            </a>
            <ul class="nav nav-treeview">
                <li class="nav-item">
                    <a href="users.html" class="nav-link">
                        <i class="far fa-circle nav-icon"></i>
                        <p>用户管理</p>
                    </a>
                </li>
                <li class="nav-item">
                    <a href="system.html" class="nav-link">
                        <i class="far fa-circle nav-icon"></i>
                        <p>系统设置</p>
                    </a>
                </li>
                <li class="nav-item">
                    <a href="logs.html" class="nav-link">
                        <i class="far fa-circle nav-icon"></i>
                        <p>系统日志</p>
                    </a>
                </li>
            </ul>
        </li>
    </ul>
</nav>
<!-- /.sidebar-menu -->
`;

// 初始化菜单
function initMenu(activePage) {
    // 替换侧边栏菜单
    const sidebarMenu = document.querySelector('.sidebar > nav');
    if (sidebarMenu) {
        sidebarMenu.innerHTML = menuTemplate;
    }

    // 移动端侧边栏开关：mobile-adaptation.css 依赖 .main-sidebar.open
    const pushmenuBtn = document.querySelector('[data-widget="pushmenu"]');
    const sidebarEl = document.querySelector('.main-sidebar');
    if (pushmenuBtn && sidebarEl && !pushmenuBtn.dataset.inkclockBound) {
        pushmenuBtn.dataset.inkclockBound = '1';
        pushmenuBtn.addEventListener('click', function (e) {
            if (window.matchMedia('(max-width: 768px)').matches) {
                e.preventDefault();
                e.stopPropagation();
                sidebarEl.classList.toggle('open');
            }
        });
        sidebarEl.addEventListener('click', function (e) {
            if (e.target.closest('a.nav-link')) {
                sidebarEl.classList.remove('open');
            }
        });
    }
    
    // 设置当前页面为活动状态
    if (activePage) {
        const activeLink = document.querySelector(`a[href="${activePage}"]`);
        if (activeLink) {
            // 移除所有活动状态
            document.querySelectorAll('.nav-link.active').forEach(link => {
                link.classList.remove('active');
            });
            
            // 设置当前链接为活动状态
            activeLink.classList.add('active');
            
            // 如果是子菜单，展开父菜单
            let parent = activeLink.closest('.nav-item.has-treeview');
            if (parent) {
                parent.classList.add('menu-open');
                parent.querySelector('.nav-link').classList.add('active');
            }
        }
    }
    
    // 检查登录状态并显示管理员菜单
    checkAdminMenu();
}

// 检查管理员菜单显示
function checkAdminMenu() {
    const userStr = localStorage.getItem('user');
    if (userStr) {
        const user = JSON.parse(userStr);
        if (user.role === 'admin') {
            document.querySelectorAll('.admin-only').forEach(item => {
                item.style.display = '';
            });
        }
    }
}

// 全局异常捕获机制
window.addEventListener('error', function(event) {
    console.error('全局错误:', event.error);
    // 可以在这里添加错误上报逻辑
});

// 全局未处理的 Promise 拒绝捕获
window.addEventListener('unhandledrejection', function(event) {
    console.error('未处理的 Promise 拒绝:', event.reason);
    // 可以在这里添加错误上报逻辑
});

// 加载状态管理
let loadingCount = 0;

// 显示加载指示器
function showLoading() {
    loadingCount++;
    if (loadingCount === 1) {
        // 创建加载指示器
        let loadingElement = document.getElementById('loading-indicator');
        if (!loadingElement) {
            loadingElement = document.createElement('div');
            loadingElement.id = 'loading-indicator';
            loadingElement.style.position = 'fixed';
            loadingElement.style.top = '0';
            loadingElement.style.left = '0';
            loadingElement.style.width = '100%';
            loadingElement.style.height = '100%';
            loadingElement.style.backgroundColor = 'rgba(255, 255, 255, 0.7)';
            loadingElement.style.display = 'flex';
            loadingElement.style.justifyContent = 'center';
            loadingElement.style.alignItems = 'center';
            loadingElement.style.zIndex = '9999';
            loadingElement.innerHTML = `
                <div style="background: white; padding: 20px; border-radius: 8px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); text-align: center;">
                    <div class="spinner-border text-primary" role="status">
                        <span class="sr-only">加载中...</span>
                    </div>
                    <p style="margin-top: 10px; font-size: 16px;">加载中...</p>
                </div>
            `;
            document.body.appendChild(loadingElement);
        } else {
            loadingElement.style.display = 'flex';
        }
    }
}

// 隐藏加载指示器
function hideLoading() {
    loadingCount--;
    if (loadingCount <= 0) {
        loadingCount = 0;
        const loadingElement = document.getElementById('loading-indicator');
        if (loadingElement) {
            loadingElement.style.display = 'none';
        }
    }
}

// 显示通知
function showNotification(message, type = 'info') {
    const notification = document.createElement('div');
    notification.className = `alert alert-${type} alert-dismissible fade show`;
    notification.role = 'alert';
    // 用 DOM 节点 + textContent 写入消息，避免把不可信文本拼进 innerHTML
    const icon = document.createElement('i');
    icon.className = `fas ${type === 'success' ? 'fa-check-circle' : type === 'error' ? 'fa-exclamation-circle' : 'fa-info-circle'}`;
    notification.appendChild(icon);
    notification.appendChild(document.createTextNode(' ' + String(message) + ' '));
    const closeBtn = document.createElement('button');
    closeBtn.type = 'button';
    closeBtn.className = 'close';
    closeBtn.setAttribute('data-dismiss', 'alert');
    closeBtn.setAttribute('aria-label', 'Close');
    const closeX = document.createElement('span');
    closeX.setAttribute('aria-hidden', 'true');
    closeX.textContent = '\u00d7';
    closeBtn.appendChild(closeX);
    notification.appendChild(closeBtn);
    notification.style.position = 'fixed';
    notification.style.top = '20px';
    notification.style.right = '20px';
    notification.style.zIndex = '9999';
    notification.style.minWidth = '300px';
    
    document.body.appendChild(notification);
    
    // 3秒后自动关闭
    setTimeout(() => {
        notification.classList.add('fade');
        setTimeout(() => {
            notification.remove();
        }, 500);
    }, 3000);
}

// 统一的 API 调用函数
async function apiCall(url, options = {}) {
    try {
        // 显示加载状态
        showLoading();
        
        const apiKey = localStorage.getItem('token');
        if (apiKey && !url.includes('api_key=')) {
            url += (url.includes('?') ? '&' : '?') + 'api_key=' + apiKey;
        }
        
        const defaultOptions = {
            headers: {
                'Content-Type': 'application/json'
            }
        };
        
        const mergedOptions = { ...defaultOptions, ...options };
        
        const response = await fetch(url, mergedOptions);
        
        if (!response.ok) {
            throw new Error(`HTTP 错误: ${response.status}`);
        }
        
        const data = await response.json();
        
        if (!data.success) {
            throw new Error(data.message || '操作失败');
        }
        
        return data;
    } catch (error) {
        console.error('API 调用错误:', error);
        // 检查是否是网络连接错误
        if (!navigator.onLine) {
            throw new Error('网络连接失败，请检查网络设置');
        } else if (error.message.includes('Failed to fetch') || error.message.includes('NetworkError')) {
            throw new Error('网络连接失败，请检查网络设置');
        }
        throw error;
    } finally {
        // 隐藏加载状态
        hideLoading();
    }
}

// 统一的错误处理函数
function handleError(error, defaultMessage = '操作失败') {
    const message = error.message || defaultMessage;
    showNotification(message, 'error');
}

// 统一的成功处理函数
function handleSuccess(message = '操作成功') {
    showNotification(message, 'success');
}
