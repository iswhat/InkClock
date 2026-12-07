<?php
/**
 * 固件推送任务控制器
 */

namespace InkClock\Controller;

use InkClock\Model\FirmwarePushTask;

class FirmwarePushTaskController extends BaseController {
    /**
     * 获取固件推送任务列表
     */
    public function getTasks($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('firmware_push_task_get_list', array('user_id' => $user['id']));
        
        $limit = isset($_GET['limit']) ? (int)$_GET['limit'] : 50;
        $offset = isset($_GET['offset']) ? (int)$_GET['offset'] : 0;
        
        $pushTaskModel = new FirmwarePushTask($this->db);
        $tasks = $pushTaskModel->getPushTasks($user['id'], $limit, $offset);
        
        $this->response->success('获取成功', $tasks);
    }
    
    /**
     * 获取固件推送任务详情
     */
    public function getTask($params) {
        $user = $this->checkApiPermission(true);
        $taskId = $params['id'];
        $this->logAction('firmware_push_task_get_detail', array('user_id' => $user['id'], 'task_id' => $taskId));
        
        $pushTaskModel = new FirmwarePushTask($this->db);
        $task = $pushTaskModel->getPushTaskById($taskId, $user['id']);
        
        if ($task) {
            $this->response->success('获取成功', $task);
        } else {
            $this->response->error('任务不存在', 404);
        }
    }
    
    /**
     * 创建固件推送任务
     */
    public function createTask($params) {
        $user = $this->checkApiPermission(true);
        $this->logAction('firmware_push_task_create', array('user_id' => $user['id']));
        
        $data = $this->parseRequestBody();
        
        $pushTaskModel = new FirmwarePushTask($this->db);
        $result = $pushTaskModel->createPushTask(
            $data['firmware_id'],
            $data['target_type'],
            $data['target_ids'],
            $data['strategy'],
            $user['id'],
            $data['schedule_time'] ?? null,
            $data['description'] ?? ''
        );
        
        if ($result['success']) {
            $this->response->success('创建成功', array('task_id' => $result['task_id']));
        } else {
            $this->response->error('创建失败', 400);
        }
    }
    
    /**
     * 删除固件推送任务
     */
    public function deleteTask($params) {
        $user = $this->checkApiPermission(true);
        $taskId = $params['id'];
        $this->logAction('firmware_push_task_delete', array('user_id' => $user['id'], 'task_id' => $taskId));
        
        $pushTaskModel = new FirmwarePushTask($this->db);
        $result = $pushTaskModel->deleteTask($taskId, $user['id']);
        
        if ($result['success']) {
            $this->response->success('删除成功');
        } else {
            $this->response->error('删除失败', 400);
        }
    }

    /**
     * 更新固件推送任务状态
     * 路由：PUT /api/push_task/{id}
     */
    public function updatePushTaskStatus($params) {
        $user = $this->checkApiPermission(true);
        $taskId = $params['id'];
        $data = $this->parseRequestBody();

        if (!isset($data['status'])) {
            $this->response->error('缺少 status 参数', 400);
            return;
        }

        $this->logAction('firmware_push_task_update_status', array(
            'user_id' => $user['id'],
            'task_id' => $taskId,
            'status' => $data['status']
        ));

        $pushTaskModel = new FirmwarePushTask($this->db);
        $result = $pushTaskModel->updateTaskStatus($taskId, $data['status']);

        if (!empty($result['success'])) {
            $this->response->success('状态已更新');
        } else {
            $this->response->error('更新失败', 400);
        }
    }

    /**
     * 新增单条推送日志
     * 路由：POST /api/push_task/add_log
     */
    public function addPushLog($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();

        if (!isset($data['task_id']) || !isset($data['device_id'])) {
            $this->response->error('缺少 task_id 或 device_id', 400);
            return;
        }

        $pushTaskModel = new FirmwarePushTask($this->db);
        $result = $pushTaskModel->addPushLog(
            $data['task_id'],
            $data['device_id'],
            isset($data['status']) ? $data['status'] : 'unknown',
            isset($data['message']) ? $data['message'] : ''
        );

        if (!empty($result['success'])) {
            $this->response->success('日志已记录');
        } else {
            $this->response->error('记录失败', 400);
        }
    }

    /**
     * 批量新增推送日志
     * 路由：POST /api/push_task/batch_log
     */
    public function batchAddPushLogs($params) {
        $user = $this->checkApiPermission(true);
        $data = $this->parseRequestBody();

        if (!isset($data['logs']) || !is_array($data['logs'])) {
            $this->response->error('缺少 logs 数组', 400);
            return;
        }

        $pushTaskModel = new FirmwarePushTask($this->db);
        $successCount = 0;
        $failCount = 0;

        foreach ($data['logs'] as $log) {
            if (!isset($log['task_id']) || !isset($log['device_id'])) {
                $failCount++;
                continue;
            }
            $ok = $pushTaskModel->addPushLog(
                $log['task_id'],
                $log['device_id'],
                isset($log['status']) ? $log['status'] : 'unknown',
                isset($log['message']) ? $log['message'] : ''
            );
            if (!empty($ok['success'])) {
                $successCount++;
            } else {
                $failCount++;
            }
        }

        $this->response->success('批量记录完成', array(
            'success' => $successCount,
            'failed' => $failCount
        ));
    }

    // ---------- 路由别名的对应实现 ----------

    public function getPushTasks($params) {
        return $this->getTasks($params);
    }

    public function getPushTask($params) {
        return $this->getTask($params);
    }

    public function createPushTask($params) {
        return $this->createTask($params);
    }

    public function deletePushTask($params) {
        return $this->deleteTask($params);
    }
}
?>