<?php
/**
 * 用户设置模型
 *
 * 采用 KV 结构存储用户偏好，支持任意扩展的设置项。
 * 底层使用 SQLite3 原生接口（与项目其它 Model 保持一致）。
 */

namespace InkClock\Model;

class UserSetting {
    private $db;

    /**
     * 设置项默认值表
     *
     * 集中定义默认值的好处：
     *   - 新用户未设置时行为可预期
     *   - 前端只需渲染，不必各自硬编码默认值
     */
    private static $defaults = [
        'notificationsEnabled' => 'true',
        'emailNotifications'   => 'true',
        'smsNotifications'     => 'false',
        'soundNotifications'   => 'true',
        'theme'                => 'default',
        'fontSize'             => 'medium',
        'sidebarCollapsed'     => 'false',
        'twoFactorAuth'        => 'false',
        'loginProtection'      => 'true',
    ];

    public function __construct($db) {
        $this->db = $db;
    }

    /**
     * 获取用户的全部设置（已合并默认值）
     */
    public function getSettings($userId) {
        $settings = self::$defaults;

        try {
            $stmt = $this->db->prepare(
                "SELECT setting_key, setting_value FROM user_settings WHERE user_id = :user_id"
            );
            $stmt->bindValue(':user_id', (int) $userId, SQLITE3_INTEGER);
            $result = $stmt->execute();

            while ($row = $result->fetchArray(SQLITE3_ASSOC)) {
                $settings[$row['setting_key']] = $row['setting_value'];
            }
            $stmt->close();
        } catch (\Exception $e) {
            // 读取失败时退回默认值，不让设置页整体不可用
            $settings = self::$defaults;
        }

        return $this->castOut($settings);
    }

    /**
     * 批量保存设置
     *
     * 只接受默认值表中已声明的键，避免客户端塞入任意数据。
     */
    public function saveSettings($userId, $settings) {
        if (!is_array($settings)) {
            return ['success' => false, 'error' => '设置必须是对象'];
        }

        $saved = 0;
        $ignored = [];

        try {
            $this->db->exec('BEGIN');

            foreach ($settings as $key => $value) {
                if (!array_key_exists($key, self::$defaults)) {
                    $ignored[] = $key;
                    continue;
                }

                $normalized = $this->castIn($value);

                // SQLite3 支持 UPSERT（3.24+），与 ON CONFLICT 语法一致
                $stmt = $this->db->prepare(
                    "INSERT INTO user_settings (user_id, setting_key, setting_value, updated_at)
                     VALUES (:user_id, :key, :value, datetime('now'))
                     ON CONFLICT(user_id, setting_key)
                     DO UPDATE SET setting_value = excluded.setting_value,
                                   updated_at = excluded.updated_at"
                );
                $stmt->bindValue(':user_id', (int) $userId, SQLITE3_INTEGER);
                $stmt->bindValue(':key', $key, SQLITE3_TEXT);
                $stmt->bindValue(':value', $normalized, SQLITE3_TEXT);
                $stmt->execute();
                $stmt->close();
                $saved++;
            }

            $this->db->exec('COMMIT');

            return [
                'success'  => true,
                'saved'    => $saved,
                'ignored'  => $ignored,
                'settings' => $this->getSettings($userId),
            ];
        } catch (\Exception $e) {
            $this->db->exec('ROLLBACK');
            return ['success' => false, 'error' => $e->getMessage()];
        }
    }

    /**
     * 恢复默认设置
     */
    public function resetSettings($userId) {
        try {
            $stmt = $this->db->prepare("DELETE FROM user_settings WHERE user_id = :user_id");
            $stmt->bindValue(':user_id', (int) $userId, SQLITE3_INTEGER);
            $stmt->execute();
            $stmt->close();

            return ['success' => true, 'settings' => $this->castOut(self::$defaults)];
        } catch (\Exception $e) {
            return ['success' => false, 'error' => $e->getMessage()];
        }
    }

    /**
     * 返回当前支持的设置项及其默认值（供前端渲染）
     */
    public static function getSchema() {
        return self::$defaults;
    }

    /**
     * 存储前统一转为字符串
     */
    private function castIn($value) {
        if (is_bool($value)) {
            return $value ? 'true' : 'false';
        }
        if ($value === null) {
            return '';
        }
        if (is_array($value) || is_object($value)) {
            return json_encode($value, JSON_UNESCAPED_UNICODE);
        }
        return (string) $value;
    }

    /**
     * 输出时按默认值类型恢复
     */
    private function castOut($settings) {
        $out = [];
        foreach ($settings as $key => $value) {
            $default = isset(self::$defaults[$key]) ? self::$defaults[$key] : '';

            if ($default === 'true' || $default === 'false') {
                $out[$key] = ($value === 'true' || $value === '1' || $value === true);
            } else {
                $out[$key] = $value;
            }
        }
        return $out;
    }
}
