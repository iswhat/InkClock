<?php
/**
 * 设备分组控制器
 */

namespace InkClock\Controller;

use InkClock\Model\DeviceGroup;

class DeviceGroupController extends BaseController {
    /**
     * 获取设备分组列表
     */
    public function getGroups() {
        $user = $this->checkApiPermission(true);
        $this->logAction('device_group_get_list', array('user_id' => $user['id']));
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $groups = $deviceGroupModel->getGroupsByUserId($user['id']);
        
        $this->response->success('获取成功', $groups);
    }
    
    /**
     * 创建设备分组
     */
    public function createGroup() {
        $user = $this->checkApiPermission(true);
        $this->logAction('device_group_create', array('user_id' => $user['id']));
        
        $data = $this->parseRequestBody();
        
        $description = $data['description'] ?? '';
        $parentId = $data['parent_id'] ?? null;
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $result = $deviceGroupModel->createGroup($user['id'], $data['name'], $description, $parentId);
        
        if ($result['success']) {
            $this->response->success('创建成功', array('group_id' => $result['group_id']));
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 更新设备分组
     */
    public function updateGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = $params['id'];
        $this->logAction('device_group_update', array('user_id' => $user['id'], 'group_id' => $groupId));
        
        $data = $this->parseRequestBody();
        
        $description = $data['description'] ?? '';
        $parentId = $data['parent_id'] ?? null;
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $result = $deviceGroupModel->updateGroup($groupId, $user['id'], $data['name'], $description, $parentId);
        
        if ($result['success']) {
            $this->response->success('更新成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 删除设备分组
     */
    public function deleteGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = $params['id'];
        $this->logAction('device_group_delete', array('user_id' => $user['id'], 'group_id' => $groupId));
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $result = $deviceGroupModel->deleteGroup($groupId, $user['id']);
        
        if ($result['success']) {
            $this->response->success('删除成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 添加设备到分组
     */
    public function addDeviceToGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = $params['id'];
        $this->logAction('device_group_add_device', array('user_id' => $user['id'], 'group_id' => $groupId));
        
        $data = $this->parseRequestBody();
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $result = $deviceGroupModel->addDeviceToGroup($groupId, $data['device_id']);
        
        if ($result['success']) {
            $this->response->success('添加成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 从分组中移除设备
     */
    public function removeDeviceFromGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = $params['id'];
        $deviceId = $params['device_id'];
        $this->logAction('device_group_remove_device', array('user_id' => $user['id'], 'group_id' => $groupId, 'device_id' => $deviceId));
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $result = $deviceGroupModel->removeDeviceFromGroup($groupId, $deviceId);
        
        if ($result['success']) {
            $this->response->success('移除成功');
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 获取分组树结构
     */
    public function getGroupTree() {
        $user = $this->checkApiPermission(true);
        $this->logAction('device_group_get_tree', array('user_id' => $user['id']));
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $tree = $deviceGroupModel->getGroupTree($user['id']);
        
        $this->response->success('获取成功', $tree);
    }
    
    /**
     * 获取单个分组详情
     * 路由：GET /api/group/{id}
     */
    public function getGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = isset($params['id']) ? $params['id'] : null;

        if ($groupId === null) {
            $this->response->error('缺少分组 ID', 400);
            return;
        }

        $this->logAction('device_group_get_detail', array('user_id' => $user['id'], 'group_id' => $groupId));

        $deviceGroupModel = new DeviceGroup($this->db);
        $group = $deviceGroupModel->getGroupById($groupId, $user['id']);

        if ($group) {
            $group['device_count'] = $deviceGroupModel->getDeviceCountByGroupId($groupId);
            $this->response->success('获取成功', $group);
        } else {
            $this->response->error('分组不存在', 404);
        }
    }

    /**
     * 获取分组下的设备列表
     * 路由：GET /api/group/devices/{id}
     */
    public function getDevicesByGroup($params) {
        $user = $this->checkApiPermission(true);
        $groupId = isset($params['id']) ? $params['id'] : null;

        if ($groupId === null) {
            $this->response->error('缺少分组 ID', 400);
            return;
        }

        $this->logAction('device_group_get_devices', array('user_id' => $user['id'], 'group_id' => $groupId));

        $deviceGroupModel = new DeviceGroup($this->db);
        $devices = $deviceGroupModel->getDevicesByGroupId($groupId);

        $this->response->success('获取成功', $devices);
    }

    /**
     * 获取子分组列表
     */
    public function getChildGroups($params) {
        $user = $this->checkApiPermission(true);
        $groupId = $params['id'];
        $this->logAction('device_group_get_children', array('user_id' => $user['id'], 'group_id' => $groupId));
        
        $deviceGroupModel = new DeviceGroup($this->db);
        $children = $deviceGroupModel->getChildGroups($groupId, $user['id']);
        
        $this->response->success('获取成功', $children);
    }
}
?>