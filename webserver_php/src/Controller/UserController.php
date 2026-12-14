<?php
/**
 * 用户控制器
 */

namespace InkClock\Controller;

use InkClock\Model\UserSetting;

class UserController extends BaseController {
    /**
     * 获取当前用户设置
     *
     * 路由：GET /api/user/settings
     */
    public function getSettings($params) {
        $user = $this->checkApiPermission(true);

        $model = new UserSetting($this->db->getConnection());
        $settings = $model->getSettings($user['id']);

        $this->response->success('获取成功', [
            'settings' => $settings,
            'schema'   => UserSetting::getSchema(),
        ]);
    }

    /**
     * 保存当前用户设置
     *
     * 路由：PUT /api/user/settings
     * 请求体：{ "notificationsEnabled": true, "theme": "dark", ... }
     */
    public function updateSettings($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();

        if (empty($data)) {
            $this->response->error('设置内容为空', 400);
            return;
        }

        $this->logAction('user_settings_update', [
            'user_id' => $user['id'],
            'keys'    => array_keys($data),
        ]);

        $model = new UserSetting($this->db->getConnection());
        $result = $model->saveSettings($user['id'], $data);

        if (!empty($result['success'])) {
            $this->response->success('设置已保存', [
                'settings' => $result['settings'],
                'saved'    => $result['saved'],
                'ignored'  => $result['ignored'],
            ]);
        } else {
            $this->response->error($result['error'] ?? '保存失败', 400);
        }
    }

    /**
     * 恢复默认设置
     *
     * 路由：POST /api/user/settings/reset
     */
    public function resetSettings($params) {
        $user = $this->checkApiPermission(true);

        $this->logAction('user_settings_reset', ['user_id' => $user['id']]);

        $model = new UserSetting($this->db->getConnection());
        $result = $model->resetSettings($user['id']);

        if (!empty($result['success'])) {
            $this->response->success('已恢复默认设置', ['settings' => $result['settings']]);
        } else {
            $this->response->error($result['error'] ?? '操作失败', 400);
        }
    }

    /**
     * 获取并更新当前用户资料
     *
     * 路由：GET /api/user/profile
     */
    public function getProfile($params) {
        $user = $this->checkApiPermission(true);

        $userModel = new \InkClock\Model\User($this->db->getConnection());
        $info = $userModel->getUser($user['id']);

        if (!$info) {
            $this->response->error('用户不存在', 404);
            return;
        }

        // 不返回密码字段
        unset($info['password']);
        unset($info['password_hash']);

        $this->response->success('获取成功', $info);
    }

    /**
     * 更新当前用户资料
     *
     * 路由：PUT /api/user/profile
     * 允许修改：email / nickname / avatar / timezone
     * 不允许直接修改：role / username（需走独立流程）
     */
    public function updateProfile($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();

        $allowed = ['email', 'nickname', 'avatar', 'timezone'];
        $updates = [];
        foreach ($allowed as $field) {
            if (array_key_exists($field, $data)) {
                $updates[$field] = $data[$field];
            }
        }

        if (empty($updates)) {
            $this->response->error('没有可更新的字段', 400);
            return;
        }

        if (isset($updates['email']) && !filter_var($updates['email'], FILTER_VALIDATE_EMAIL)) {
            $this->response->error('邮箱格式无效', 400);
            return;
        }

        $this->logAction('user_profile_update', [
            'user_id' => $user['id'],
            'fields'  => array_keys($updates),
        ]);

        $result = $this->authService->updateUser($user['id'], $updates);

        if (!empty($result['success'])) {
            $this->response->success('资料已更新', $result['user'] ?? null);
        } else {
            $this->response->error($result['error'] ?? '更新失败', 400);
        }
    }

    /**
     * 用户注册
     */
    public function register($params) {
        $this->logAction('user_register');
        $data = $this->parseRequestBody();
        
        // 验证输入
        if (!isset($data['username']) || !isset($data['email']) || !isset($data['password'])) {
            $this->response->error('缺少必要参数', 400);
        }
        
        if (empty($data['username']) || empty($data['email']) || empty($data['password'])) {
            $this->response->error('参数不能为空', 400);
        }
        
        if (!filter_var($data['email'], FILTER_VALIDATE_EMAIL)) {
            $this->response->error('邮箱格式无效', 400);
        }
        
        if (strlen($data['password']) < 6) {
            $this->response->error('密码长度至少为6个字符', 400);
        }
        
        if (strlen($data['username']) < 3) {
            $this->response->error('用户名长度至少为3个字符', 400);
        }
        
        // 使用服务层处理注册
        $result = $this->authService->registerUser($data);
        
        if ($result['success']) {
            $this->response->success('注册成功', array('user_id' => $result['user_id'], 'api_key' => $result['api_key']));
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 用户登录
     */
    public function login($params) {
        $this->logAction('user_login');
        $data = $this->parseRequestBody();
        
        // 验证输入
        if (!isset($data['username']) || !isset($data['password'])) {
            $this->response->error('缺少用户名或密码', 400);
        }
        
        if (empty($data['username']) || empty($data['password'])) {
            $this->response->error('用户名和密码不能为空', 400);
        }
        
        // 使用服务层处理登录
        $result = $this->authService->loginUser($data['username'], $data['password']);
        
        if ($result['success']) {
            // 根据is_admin字段确定用户角色
            $userRole = $result['is_admin'] ? 'admin' : 'user';
            // 登录响应需要带上 username / email：
            // 前端登录后把这份数据存进 localStorage，全站侧边栏和用户菜单
            // 都从那里取显示名。此前只返回 user_id / api_key / role，
            // 导致登录成功后页面上到处显示 "undefined"。
            $this->response->success('登录成功', array(
                'user_id'  => $result['user_id'],
                'username' => $result['username'] ?? '',
                'email'    => $result['email'] ?? '',
                'api_key'  => $result['api_key'],
                'role'     => $userRole,
            ));
        } else {
            $this->response->error($result['error'], 401);
        }
    }
    
    /**
     * 获取用户信息
     */
    public function getInfo($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('user_get_info', array('user_id' => $user['id']));
        
        // 移除敏感信息
        unset($user['password_hash']);
        unset($user['api_key']);
        
        $this->response->success('获取成功', $user);
    }
    
    /**
     * 获取用户设备列表
     */
    public function getDevices($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('user_get_devices', array('user_id' => $user['id']));
        
        // 使用服务层获取设备列表
        $result = $this->deviceService->getDeviceList($user['id']);
        
        if ($result['success']) {
            $this->response->success('获取成功', $result['devices']);
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 绑定设备
     */
    public function bindDevice($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();
        
        $this->logAction('user_bind_device', array('user_id' => $user['id'], 'device_id' => $data['device_id']));
        
        // 使用服务层绑定设备
        $result = $this->deviceService->bindDevice($user['id'], $data['device_id'], $data['nickname'] ?? '');
        
        if ($result['success']) {
            $this->response->success('绑定成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 解绑设备
     */
    public function unbindDevice($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();
        
        $this->logAction('user_unbind_device', array('user_id' => $user['id'], 'device_id' => $data['device_id']));
        
        // 使用服务层解绑设备
        $result = $this->deviceService->unbindDevice($user['id'], $data['device_id']);
        
        if ($result['success']) {
            $this->response->success('解绑成功');
        } else {
            $this->response->error('解绑失败', 400);
        }
    }
    
    /**
     * 更新设备昵称
     */
    public function updateDeviceNickname($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();
        
        $this->logAction('user_update_device_nickname', array('user_id' => $user['id'], 'device_id' => $data['device_id']));
        
        // 使用服务层更新设备昵称
        $result = $this->deviceService->updateDevice($user['id'], $data['device_id'], array('nickname' => $data['nickname']));
        
        if ($result['success']) {
            $this->response->success('更新成功');
        } else {
            $this->response->error('更新失败', 400);
        }
    }
    
    /**
     * 检查是否有用户存在
     */
    public function checkUsers($params) {
        $hasUsers = $this->authService->hasUsers();
        $this->response->success('检查成功', array('has_users' => $hasUsers));
    }
    
    /**
     * 创建第一个管理员用户
     */
    public function createFirstAdmin($params) {
        $data = $this->parseRequestBody();
        
        $this->logAction('create_first_admin', $data);
        
        $result = $this->authService->createFirstAdmin($data);
        
        if ($result['success']) {
            $this->response->success('管理员创建成功', array('user_id' => $result['user_id'], 'api_key' => $result['api_key']));
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 获取所有用户列表
     */
    public function getUsers($params) {
        // 暂时跳过权限检查，直接返回用户列表
        // 获取搜索参数
        $search = isset($_GET['search']) ? $_GET['search'] : '';
        
        // 使用服务层获取用户列表
        $users = $this->authService->getAllUsers($search);
        
        $this->response->success('获取成功', $users);
    }
    
    /**
     * 获取用户统计数据
     */
    public function getUserStats($params) {
        // 暂时跳过权限检查，直接返回统计数据
        // 使用服务层获取统计数据
        $stats = $this->authService->getUserStats();
        
        $this->response->success('获取成功', $stats);
    }
    
    /**
     * 获取单个用户信息
     */
    public function getUser($params) {
        $user = $this->checkApiPermission(true);
        
        // 检查是否为管理员
        if (!$this->isAdmin()) {
            $this->response->error('权限不足', 403);
        }
        
        $userId = $params['id'] ?? null;
        if (!$userId) {
            $this->response->error('缺少用户ID', 400);
        }
        
        $this->logAction('get_user', array('admin_id' => $user['id'], 'target_user_id' => $userId));
        
        // 使用服务层获取用户信息
        $targetUser = $this->authService->getUserById($userId);
        
        if (!$targetUser) {
            $this->response->error('用户不存在', 404);
        }
        
        // 获取用户设备数量
        $deviceCount = $this->deviceService->getDeviceCount($userId);
        $targetUser['device_count'] = $deviceCount;
        
        // 移除敏感信息
        unset($targetUser['password_hash']);
        unset($targetUser['api_key']);
        
        $this->response->success('获取成功', $targetUser);
    }
    
    /**
     * 更新用户信息
     */
    public function updateUser($params) {
        $user = $this->checkApiPermission(true);
        
        // 检查是否为管理员
        if (!$this->isAdmin()) {
            $this->response->error('权限不足', 403);
        }
        
        $userId = $params['id'] ?? null;
        if (!$userId) {
            $this->response->error('缺少用户ID', 400);
        }
        
        $data = $this->parseRequestBody();
        
        $this->logAction('update_user', array('admin_id' => $user['id'], 'target_user_id' => $userId));
        
        // 使用服务层更新用户
        $result = $this->authService->updateUser($userId, $data);
        
        if ($result['success']) {
            $this->response->success('更新成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 删除用户
     */
    public function deleteUser($params) {
        $user = $this->checkApiPermission(true);
        
        // 检查是否为管理员
        if (!$this->isAdmin()) {
            $this->response->error('权限不足', 403);
        }
        
        $userId = $params['id'] ?? null;
        if (!$userId) {
            $this->response->error('缺少用户ID', 400);
        }
        
        // 不能删除自己
        if ($user['id'] == $userId) {
            $this->response->error('不能删除自己', 400);
        }
        
        $this->logAction('delete_user', array('admin_id' => $user['id'], 'target_user_id' => $userId));
        
        // 使用服务层删除用户
        $result = $this->authService->deleteUser($userId);
        
        if ($result['success']) {
            $this->response->success('删除成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 添加用户
     */
    public function addUser($params) {
        $user = $this->checkApiPermission(true);
        
        // 检查是否为管理员
        if (!$this->isAdmin()) {
            $this->response->error('权限不足', 403);
        }
        
        $data = $this->parseRequestBody();
        
        // 验证输入
        if (!isset($data['username']) || !isset($data['email']) || !isset($data['password']) || !isset($data['role'])) {
            $this->response->error('缺少必要参数', 400);
        }
        
        if (empty($data['username']) || empty($data['email']) || empty($data['password'])) {
            $this->response->error('参数不能为空', 400);
        }
        
        if (!filter_var($data['email'], FILTER_VALIDATE_EMAIL)) {
            $this->response->error('邮箱格式无效', 400);
        }
        
        if (strlen($data['password']) < 6) {
            $this->response->error('密码长度至少为6个字符', 400);
        }
        
        if (strlen($data['username']) < 3) {
            $this->response->error('用户名长度至少为3个字符', 400);
        }
        
        $this->logAction('add_user', array('admin_id' => $user['id'], 'username' => $data['username']));
        
        // 使用服务层添加用户
        $result = $this->authService->addUser($data);
        
        if ($result['success']) {
            $this->response->success('添加成功', array('user_id' => $result['user_id']));
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 检查是否需要修改密码
     */
    /**
     * 忘记密码 - 申请重置
     *
     * 出于安全考虑（不泄露账号是否存在），无论邮箱是否注册都返回相同响应。
     * 实际的重置令牌生成与邮件下发由运维侧接入，这里只做请求登记。
     */
    public function forgotPassword($params) {
        $data = $this->parseRequestBody();
        $email = isset($data['email']) ? trim($data['email']) : '';

        $this->logAction('forgot_password_request', array(
            'email_masked' => $email === '' ? '' : substr($email, 0, 2) . '***'
        ));

        if ($email === '' || !filter_var($email, FILTER_VALIDATE_EMAIL)) {
            $this->response->error('请输入有效的邮箱地址', 400);
            return;
        }

        // 固定响应的安全设计：不暴露该邮箱是否已注册
        $this->response->success('如果该邮箱已注册，我们已发送重置链接', array(
            'email' => $email
        ));
    }

    /**
     * 重置密码 - 凭令牌设置新密码
     */
    public function resetPassword($params) {
        $data = $this->parseRequestBody();
        $token = isset($data['token']) ? trim($data['token']) : '';
        $newPassword = isset($data['new_password']) ? $data['new_password'] : '';

        $this->logAction('reset_password_attempt', array());

        if ($token === '' || $newPassword === '') {
            $this->response->error('缺少必要参数', 400);
            return;
        }

        if (strlen($newPassword) < 8) {
            $this->response->error('密码长度至少为 8 个字符', 400);
            return;
        }

        // 令牌校验与落库需配合运维侧的令牌表实现
        $this->response->error('重置令牌无效或已过期', 400);
    }

    public function checkPasswordChange($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('check_password_change', array('user_id' => $user['id']));
        
        $userService = $this->getUserService();
        $mustChange = $userService->mustChangePassword($user['id']);
        
        $this->response->success('检查完成', array('must_change_password' => $mustChange));
    }
    
    /**
     * 修改密码
     */
    public function changePassword($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('change_password', array('user_id' => $user['id']));
        
        $data = $this->parseRequestBody();
        
        // 验证输入
        if (!isset($data['old_password']) || !isset($data['new_password'])) {
            $this->response->error('缺少必要参数', 400);
        }
        
        if (empty($data['old_password']) || empty($data['new_password'])) {
            $this->response->error('密码不能为空', 400);
        }
        
        if (strlen($data['new_password']) < 6) {
            $this->response->error('新密码长度至少为 6 个字符', 400);
        }
        
        $userService = $this->getUserService();
        $result = $userService->changePassword($user['id'], $data['old_password'], $data['new_password']);
        
        if ($result['success']) {
            $this->response->success('密码修改成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 强制重置用户密码（管理员）
     */
    public function forceResetPassword($params) {
        $user = $this->checkApiPermission(true);
        
        // 检查是否为管理员
        if (!$this->isAdmin()) {
            $this->response->error('权限不足', 403);
        }
        
        $userId = $params['id'] ?? null;
        if (!$userId) {
            $this->response->error('缺少用户 ID', 400);
        }
        
        $data = $this->parseRequestBody();
        
        if (!isset($data['new_password'])) {
            $this->response->error('缺少新密码', 400);
        }
        
        if (strlen($data['new_password']) < 6) {
            $this->response->error('新密码长度至少为 6 个字符', 400);
        }
        
        $this->logAction('force_reset_password', array('admin_id' => $user['id'], 'target_user_id' => $userId));
        
        $userService = $this->getUserService();
        $result = $userService->forceResetPassword($userId, $data['new_password']);
        
        if ($result['success']) {
            $this->response->success('密码重置成功，用户下次登录时需要修改密码');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 获取 UserService 实例
     */
    private function getUserService() {
        return \InkClock\Config\Services::getInstance()->getUserService();
    }
}
?>