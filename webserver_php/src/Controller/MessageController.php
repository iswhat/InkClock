<?php
/**
 * 消息控制器
 */

namespace InkClock\Controller;

use InkClock\Model\Message;

class MessageController extends BaseController {
    /**
     * 发送消息
     */
    public function sendMessage($params) {
        $data = $this->parseRequestBody();

        // 区分来源：设备上报（无用户会话）与用户下发（有用户会话）
        $isDeviceReport = !(isset($_SESSION['user_id']) && !empty($_SESSION['user_id']));

        if ($isDeviceReport) {
            $this->handleDeviceReport($data);
            return;
        }

        $user = $this->checkApiPermission(true);
        $this->logAction('message_send', array('user_id' => $user['id']));
        
        // 验证必要参数
        $requiredFields = ['device_id', 'title', 'content'];
        $missingFields = [];
        foreach ($requiredFields as $field) {
            if (!isset($data[$field]) || empty(trim($data[$field]))) {
                $missingFields[] = $field;
            }
        }
        
        if (!empty($missingFields)) {
            $this->response->error('缺少必要参数', 400, 'MISSING_REQUIRED_PARAMS', [
                'required' => $requiredFields,
                'missing' => $missingFields,
                'provided' => array_keys($data)
            ]);
        }
        
        // 添加发送者信息
        $data['sender'] = 'user_' . $user['id'];
        $data['user_id'] = $user['id'];
        
        // 验证消息类型
        $validMessageTypes = ['text', 'image', 'notification'];
        if (isset($data['type']) && !in_array($data['type'], $validMessageTypes)) {
            $this->response->error('无效的消息类型', 400, 'INVALID_MESSAGE_TYPE', [
                'valid_types' => $validMessageTypes,
                'provided' => $data['type']
            ]);
        }
        
        // 使用服务层发送消息
        $result = $this->messageService->sendMessage($data);
        
        if ($result['success']) {
            $this->response->success('发送成功', [
                'message_id' => $result['message_id'] ?? null,
                'device_id' => $data['device_id']
            ]);
        } else {
            $errorCode = $result['error_code'] ?? 'MESSAGE_SEND_FAILED';
            $this->response->error($result['error'], 400, $errorCode, [
                'device_id' => $data['device_id'],
                'message_details' => [
                    'title' => substr($data['title'], 0, 50),
                    'type' => $data['type'] ?? 'text'
                ]
            ]);
        }
    }
    
    /**
     * 处理设备上报的消息
     *
     * 设备端字段：device_id / content / type（text|image|audio）
     * 与用户下发的差异：
     *  - 不需要 title，缺省由内容截断生成
     *  - 不需要用户会话，鉴权已由 ApiAuthMiddleware 完成
     *  - sender 标记为设备本身，便于审计来源
     */
    private function handleDeviceReport($data) {
        $deviceId = trim($data['device_id'] ?? '');
        $content  = $data['content'] ?? '';

        if ($deviceId === '' || trim($content) === '') {
            $this->response->error('缺少必要参数: device_id / content', 400);
            return;
        }

        // 归一化消息类型
        $type = $data['type'] ?? 'text';
        $typeMap = ['text' => 'text', 'image' => 'image', 'audio' => 'audio', 'notification' => 'notification'];
        if (!isset($typeMap[$type])) {
            $type = 'text';
        }

        // 标题缺省取内容前 30 字（多字节安全）
        $title = $data['title'] ?? '';
        if ($title === '') {
            $title = mb_substr(strip_tags($content), 0, 30);
            if ($title === '') {
                $title = '设备上报';
            }
        }

        $payload = [
            'device_id' => $deviceId,
            'title'     => $title,
            'content'   => $content,
            'type'      => $typeMap[$type],
            'sender'    => 'device:' . $deviceId,
        ];

        $this->logAction('device_message_report', array(
            'device_id' => $deviceId,
            'type'      => $payload['type'],
        ));

        $result = $this->messageService->sendMessage($payload);

        if (!empty($result['success'])) {
            $this->response->success('上报成功', [
                'message_id' => $result['message_id'] ?? null,
                'device_id'  => $deviceId,
            ]);
        } else {
            $this->response->error($result['error'] ?? '上报失败', 400);
        }
    }

    /**
     * 获取消息列表
     */
    public function getMessages($params) {
        $user = $this->checkApiPermission(true);
        $deviceId = $params['deviceId'];
        $this->logAction('message_get_list', array('user_id' => $user['id'], 'device_id' => $deviceId));
        
        $limit = isset($_GET['limit']) ? (int)$_GET['limit'] : 50;
        $offset = isset($_GET['offset']) ? (int)$_GET['offset'] : 0;
        $status = isset($_GET['status']) ? $_GET['status'] : null;
        
        $messageModel = new Message($this->db);
        $messages = $messageModel->getMessagesByDeviceId($deviceId, $limit, $offset, $status);
        
        $this->response->success('获取成功', $messages);
    }
    
    /**
     * 获取消息详情
     */
    public function getMessage($params) {
        $user = $this->checkApiPermission(true);
        $messageId = $params['id'];
        $this->logAction('message_get_detail', array('user_id' => $user['id'], 'message_id' => $messageId));
        
        $messageModel = new Message($this->db);
        $message = $messageModel->getMessageById($messageId);
        
        if ($message) {
            $this->response->success('获取成功', $message);
        } else {
            $this->response->error('消息不存在', 404);
        }
    }
    
    /**
     * 更新消息状态
     */
    public function updateMessageStatus($params) {
        $user = $this->checkApiPermission(true);
        $messageId = $params['id'];
        $this->logAction('message_update_status', array('user_id' => $user['id'], 'message_id' => $messageId));
        
        $data = $this->parseRequestBody();
        
        // 使用服务层更新消息状态
        $result = $this->messageService->updateMessageStatus($messageId, $data['status']);
        
        if ($result['success']) {
            $this->response->success('更新成功');
        } else {
            $this->response->error('更新失败', 400);
        }
    }
    
    /**
     * 删除消息
     */
    public function deleteMessage($params) {
        $user = $this->checkApiPermission(true);
        $messageId = $params['id'];
        $this->logAction('message_delete', array('user_id' => $user['id'], 'message_id' => $messageId));
        
        $messageModel = new Message($this->db);
        $result = $messageModel->deleteMessage($messageId);
        
        if ($result['success']) {
            $this->response->success('删除成功');
        } else {
            $this->response->error('删除失败', 400);
        }
    }
    
    /**
     * 同步消息
     */
    public function syncMessages($params) {
        $deviceId = $params['deviceId'];
        $this->logAction('message_sync', array('device_id' => $deviceId));
        
        $data = $this->parseRequestBody();
        $syncedMessageIds = $data['synced_message_ids'] ?? [];
        
        $messageModel = new Message($this->db);
        $result = $messageModel->syncMessages($deviceId, $syncedMessageIds);
        
        if ($result['success']) {
            $this->response->success('同步成功', array(
                'pending_messages' => $result['pending_messages'],
                'synced_count' => $result['synced_count']
            ));
        } else {
            $this->response->error($result['error'], 400);
        }
    }
    
    /**
     * 获取指定设备的未读消息
     * 路由：GET /api/message/{deviceId}/unread
     *
     * 该接口同时服务于 Web 前端与设备固件轮询，因此不强制要求用户会话，
     * 由 ApiAuthMiddleware 统一完成 API Key 校验。
     */
    public function getUnreadMessages($params) {
        $deviceId = isset($params['deviceId']) ? $params['deviceId'] : '';

        if ($deviceId === '') {
            $this->response->error('缺少设备 ID', 400);
            return;
        }

        $this->logAction('message_get_unread', array('device_id' => $deviceId));

        $messageModel = new Message($this->db);
        $messages = $messageModel->getUnreadMessages($deviceId);

        $this->response->success('获取成功', $messages);
    }

    /**
     * 将指定设备的消息标记为已读
     * 路由：PUT /api/message/{deviceId}/read
     */
    public function markAsRead($params) {
        $deviceId = isset($params['deviceId']) ? $params['deviceId'] : '';

        if ($deviceId === '') {
            $this->response->error('缺少设备 ID', 400);
            return;
        }

        $data = $this->parseRequestBody();
        $messageIds = isset($data['message_ids']) ? $data['message_ids'] : array();

        $this->logAction('message_mark_read', array(
            'device_id' => $deviceId,
            'count' => is_array($messageIds) ? count($messageIds) : 0
        ));

        $messageModel = new Message($this->db);

        if (is_array($messageIds) && !empty($messageIds)) {
            $ok = 0;
            foreach ($messageIds as $mid) {
                $result = $messageModel->markAsRead($mid);
                if (!empty($result['success']) || $result === true) {
                    $ok++;
                }
            }
            $this->response->success('已标记为已读', array('updated' => $ok));
        } else {
            // 未指定具体消息时，标记该设备全部未读为已读
            $result = $messageModel->markAllAsRead($deviceId);
            $this->response->success('全部标记为已读', $result);
        }
    }

    /**
     * 获取待同步消息
     */
    public function getPendingMessages($params) {
        $deviceId = $params['deviceId'];
        $this->logAction('message_get_pending', array('device_id' => $deviceId));
        
        $limit = isset($_GET['limit']) ? (int)$_GET['limit'] : 50;
        
        $messageModel = new Message($this->db);
        $messages = $messageModel->getPendingSyncMessages($deviceId, $limit);
        
        $this->response->success('获取成功', $messages);
    }
}
?>