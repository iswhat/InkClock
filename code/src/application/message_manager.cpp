#include "message_manager.h"
#if PLATFORM_ESP32
#include "../coresystem/arduino_compat_fs.h"
#elif PLATFORM_ESP8266
#include <FS.h>
#include <LittleFS.h>
#define SPIFFS LittleFS
#endif
#include <ArduinoJson.h>
#include "application/time_manager.h"
#include "coresystem/event_bus.h"
#include "coresystem/dependency_injection.h"

// 外部全局对象
extern TimeManager timeManager;

MessageManager::MessageManager() {
  // 初始化消息数组
  for (int i = 0; i < MAX_MESSAGES; i++) {
    messages[i].id = "";
    messages[i].content = "";
    messages[i].sender = "";
    messages[i].receiver = "";
    messages[i].timestamp = "";
    messages[i].priority = MESSAGE_PRIORITY_NORMAL;
    messages[i].category = MESSAGE_CATEGORY_GENERAL;
    messages[i].read = false;
    messages[i].archived = false;
    messages[i].valid = false;
  }
  
  // 初始化消息计数
  messageCount = 0;
  nextId = 1;
  
  // 初始化更新标志
  lastUpdate = 0;
  dataUpdated = false;
}

MessageManager::~MessageManager() {
  // 清理资源，保存消息
  saveMessages();
}

void MessageManager::init() {
  DEBUG_PRINTLN("初始化消息管理器...");
  
  // 初始化SPIFFS文件系统（如果未初始化）
  #if defined(ESP32)
  if (!SPIFFS.begin(false)) {
  #elif defined(ESP8266)
  if (!SPIFFS.begin()) {
  #endif
    DEBUG_PRINTLN("SPIFFS初始化失败");
    return;
  }

  // 定义文件操作常量
  #ifndef FILE_READ
    #define FILE_READ "r"
  #endif
  
  #ifndef FILE_WRITE
    #define FILE_WRITE "w"
  #endif
  
  // 加载保存的消息
  if (!loadMessages()) {
    DEBUG_PRINTLN("加载消息失败，将创建新的消息存储");
    saveMessages();
  }
  
  DEBUG_PRINTLN("消息管理器初始化完成");
  DEBUG_PRINT("当前消息数: ");
  DEBUG_PRINTLN(messageCount);
}

void MessageManager::update() {
  // 定期保存消息
  if (dataUpdated) {
    saveMessages();
    dataUpdated = false;
  }
  
  // 清理过期消息
  cleanExpiredMessages();
}

void MessageManager::loop() {
  // 定期更新消息
  static unsigned long lastUpdateCheck = 0;
  if (millis() - lastUpdateCheck > MESSAGE_UPDATE_INTERVAL) {
    lastUpdateCheck = millis();
    update();
  }
}

bool MessageManager::addMessage(String sender, String content, MessageType type, MessagePriority priority, MessageCategory category) {
  DEBUG_PRINTLN("添加新消息...");
  
  // 检查消息数组是否已满
  if (messageCount >= MAX_MESSAGES) {
    // 删除最旧的消息
    deleteMessage(messages[MAX_MESSAGES - 1].id);
  }
  
  // 获取当前时间
  unsigned long currentTime = millis();
  TimeManager* timeManager = DependencyInjectionContainer::getInstance()->getTimeManager();
  String timeStr = timeManager != nullptr ? timeManager->getTimeString() : String("");
  
  // 创建新消息
  MessageData newMessage;
  newMessage.id = String(nextId++);
  newMessage.sender = sender;
  newMessage.content = content;
  newMessage.receiver = "";
  newMessage.timestamp = String(currentTime);
  newMessage.priority = priority;
  newMessage.category = category;
  newMessage.read = false;
  newMessage.archived = false;
  newMessage.valid = true;
  
  // 将新消息添加到数组
  if (messageCount < MAX_MESSAGES) {
    messages[messageCount] = newMessage;
    messageCount++;
  } else {
    // 删除最旧的低优先级消息
    int oldestLowPriorityIndex = -1;
    int lowestPriority = MESSAGE_PRIORITY_HIGH;
    unsigned long oldestTime = millis();
    
    for (int i = 0; i < MAX_MESSAGES; i++) {
      if (messages[i].priority < lowestPriority || 
          (messages[i].priority == lowestPriority && 
           strtoul(messages[i].timestamp.c_str(), NULL, 10) < oldestTime)) {
        lowestPriority = messages[i].priority;
        oldestTime = strtoul(messages[i].timestamp.c_str(), NULL, 10);
        oldestLowPriorityIndex = i;
      }
    }
    
    if (oldestLowPriorityIndex != -1) {
      // 替换最旧的低优先级消息
      messages[oldestLowPriorityIndex] = newMessage;
    }
  }
  
  // 按优先级排序消息
  sortMessages();
  
  // 设置数据更新标志
  dataUpdated = true;

  {
    auto msgEvt = std::make_shared<MessageEventData>(newMessage.id, getUnreadMessageCount());
    EVENT_PUBLISH(EVENT_MESSAGE_RECEIVED, msgEvt);
  }

  DEBUG_PRINT("消息添加成功，ID: ");
  DEBUG_PRINTLN(newMessage.id);
  
  return true;
}

bool MessageManager::deleteMessage(String id) {
  DEBUG_PRINT("删除消息，ID: ");
  DEBUG_PRINTLN(id);
  
  // 查找消息索引
  int index = findMessageIndex(id);
  if (index == -1) {
    DEBUG_PRINTLN("消息不存在");
    return false;
  }
  
  // 删除消息
  for (int i = index; i < messageCount - 1; i++) {
    messages[i] = messages[i + 1];
  }
  
  // 清空最后一个消息
  messages[messageCount - 1].id = "";
  messages[messageCount - 1].content = "";
  messages[messageCount - 1].sender = "";
  messages[messageCount - 1].receiver = "";
  messages[messageCount - 1].timestamp = "";
  messages[messageCount - 1].priority = MESSAGE_PRIORITY_NORMAL;
  messages[messageCount - 1].category = MESSAGE_CATEGORY_GENERAL;
  messages[messageCount - 1].read = false;
  messages[messageCount - 1].archived = false;
  messages[messageCount - 1].valid = false;
  
  // 更新消息计数
  messageCount--;
  
  // 设置数据更新标志
  dataUpdated = true;
  
  DEBUG_PRINTLN("消息删除成功");
  
  return true;
}

bool MessageManager::markMessageAsRead(String id) {
  DEBUG_PRINT("标记消息为已读，ID: ");
  DEBUG_PRINTLN(id);
  
  // 查找消息索引
  int index = findMessageIndex(id);
  if (index == -1) {
    DEBUG_PRINTLN("消息不存在");
    return false;
  }
  
  // 更新消息状态
  messages[index].read = true;
  
  // 设置数据更新标志
  dataUpdated = true;

  {
    auto msgEvt = std::make_shared<MessageEventData>(id, getUnreadMessageCount());
    EVENT_PUBLISH(EVENT_MESSAGE_READ, msgEvt);
  }
  
  DEBUG_PRINTLN("消息标记为已读");
  
  return true;
}

bool MessageManager::hasNewMessage() {
  // 检查是否有未读消息
  for (int i = 0; i < messageCount; i++) {
    if (!messages[i].read && !messages[i].archived) {
      return true;
    }
  }
  return false;
}

MessageData MessageManager::getMessage(String id) {
  // 查找消息
  int index = findMessageIndex(id);
  if (index != -1) {
    return messages[index];
  }
  
  // 返回无效消息
  MessageData invalidMessage;
  invalidMessage.id = "";
  invalidMessage.content = "";
  invalidMessage.sender = "";
  invalidMessage.receiver = "";
  invalidMessage.timestamp = "";
  invalidMessage.priority = MESSAGE_PRIORITY_NORMAL;
  invalidMessage.category = MESSAGE_CATEGORY_GENERAL;
  invalidMessage.read = false;
  invalidMessage.archived = false;
  invalidMessage.valid = false;
  
  return invalidMessage;
}

MessageData MessageManager::getLatestMessage() {
  if (messageCount > 0) {
    // 优先返回优先级最高的未读消息
  int highestPriorityIndex = 0;
  int highestPriority = -1;
  
  for (int i = 0; i < messageCount; i++) {
    if (!messages[i].read && !messages[i].archived && messages[i].priority > highestPriority) {
      highestPriority = messages[i].priority;
      highestPriorityIndex = i;
    }
  }
    
    // 如果有未读消息，返回优先级最高的
    if (highestPriority >= 0) {
      return messages[highestPriorityIndex];
    }
    
    // 否则返回最新的消息
    return messages[0];
  }
  
  // 返回无效消息
  MessageData invalidMessage;
  invalidMessage.id = "";
  invalidMessage.content = "";
  invalidMessage.sender = "";
  invalidMessage.receiver = "";
  invalidMessage.timestamp = "";
  invalidMessage.priority = MESSAGE_PRIORITY_NORMAL;
  invalidMessage.category = MESSAGE_CATEGORY_GENERAL;
  invalidMessage.read = false;
  invalidMessage.archived = false;
  invalidMessage.valid = false;
  
  return invalidMessage;
}

int MessageManager::getMessageCount() {
  return messageCount;
}

int MessageManager::getUnreadMessageCount() {
  int count = 0;
  for (int i = 0; i < messageCount; i++) {
    if (!messages[i].read && !messages[i].archived) {
      count++;
    }
  }
  return count;
}

bool MessageManager::saveMessages() {
  DEBUG_PRINTLN("保存消息到文件...");
  
  // 创建JSON文档
  JsonDocument doc;
  
  // 添加消息数组
  JsonArray messageArray = doc.createNestedArray("messages");
  
  for (int i = 0; i < messageCount; i++) {
    JsonObject messageObj = messageArray.createNestedObject();
    messageObj["id"] = messages[i].id;
    messageObj["sender"] = messages[i].sender;
    messageObj["content"] = messages[i].content;
    messageObj["priority"] = messages[i].priority;
    messageObj["category"] = messages[i].category;
    messageObj["timestamp"] = messages[i].timestamp;
    messageObj["read"] = messages[i].read;
    messageObj["archived"] = messages[i].archived;
  }
  
  // 添加元数据
  doc["nextId"] = nextId;
  doc["messageCount"] = messageCount;
  
  // 打开文件
  File file = SPIFFS.open("/messages.json", FILE_WRITE);
  if (!file) {
    DEBUG_PRINTLN("无法打开消息文件进行写入");
    return false;
  }
  
  // 序列化JSON到文件
  if (serializeJson(doc, file) == 0) {
    DEBUG_PRINTLN("JSON序列化失败");
    file.close();
    return false;
  }
  
  // 关闭文件
  file.close();
  
  DEBUG_PRINTLN("消息保存成功");
  return true;
}

bool MessageManager::loadMessages() {
  DEBUG_PRINTLN("从文件加载消息...");
  
  // 检查文件是否存在
  if (!SPIFFS.exists("/messages.json")) {
    DEBUG_PRINTLN("消息文件不存在");
    return false;
  }
  
  // 打开文件
  File file = SPIFFS.open("/messages.json", FILE_READ);
  if (!file) {
    DEBUG_PRINTLN("无法打开消息文件进行读取");
    return false;
  }
  
  // 创建JSON文档
  JsonDocument doc;
  
  // 从文件反序列化JSON
  DeserializationError error = deserializeJson(doc, file);
  if (error) {
    DEBUG_PRINT("JSON反序列化失败: ");
    DEBUG_PRINTLN(error.c_str());
    file.close();
    return false;
  }
  
  // 关闭文件
  file.close();
  
  // 加载消息数组
  JsonArray messageArray = doc["messages"];
  
  for (JsonObject messageObj : messageArray) {
    // 检查消息数组是否已满
    if (messageCount >= MAX_MESSAGES) {
      break;
    }
    
    // 解析消息
    MessageData message;
    message.id = messageObj["id"].as<String>();
    message.sender = messageObj["sender"].as<String>();
    message.content = messageObj["content"].as<String>();
    message.priority = messageObj.containsKey("priority") ? (MessagePriority)messageObj["priority"] : MESSAGE_PRIORITY_NORMAL;
    message.category = messageObj.containsKey("category") ? (MessageCategory)messageObj["category"] : MESSAGE_CATEGORY_GENERAL;
    message.timestamp = messageObj.containsKey("timestamp") ? messageObj["timestamp"].as<String>() : String(millis());
    message.read = messageObj.containsKey("read") ? messageObj["read"].as<bool>() : false;
    message.archived = messageObj.containsKey("archived") ? messageObj["archived"].as<bool>() : false;
    message.valid = true;
    
    // 添加到消息数组
    messages[messageCount] = message;
    messageCount++;
  }
  
  // 加载元数据
  nextId = doc["nextId"];
  
  DEBUG_PRINT("消息加载成功，共加载 ");
  DEBUG_PRINT(messageCount);
  DEBUG_PRINTLN(" 条消息");
  
  return true;
}

void MessageManager::sortMessages() {
  // 按优先级和时间排序消息（优先级高的在前，同优先级按时间排序）
  for (int i = 0; i < messageCount - 1; i++) {
    for (int j = 0; j < messageCount - i - 1; j++) {
      // 首先比较优先级
      if (messages[j].priority < messages[j + 1].priority) {
        // 优先级高的排在前面
        MessageData temp = messages[j];
        messages[j] = messages[j + 1];
        messages[j + 1] = temp;
      } else if (messages[j].priority == messages[j + 1].priority) {
        // 优先级相同，比较时间戳（最新的在前）
        unsigned long time1 = strtoul(messages[j].timestamp.c_str(), NULL, 10);
        unsigned long time2 = strtoul(messages[j + 1].timestamp.c_str(), NULL, 10);
        if (time1 < time2) {
          MessageData temp = messages[j];
          messages[j] = messages[j + 1];
          messages[j + 1] = temp;
        }
      }
    }
  }
}

int MessageManager::findMessageIndex(String id) {
  // 查找消息索引
  for (int i = 0; i < messageCount; i++) {
    if (messages[i].id == id) {
      return i;
    }
  }
  return -1;
}

bool MessageManager::isValidMessageId(String id) {
  // 检查消息ID是否有效
  return findMessageIndex(id) != -1;
}

// 批量删除低优先级消息
int MessageManager::deleteLowPriorityMessages(int maxDelete) {
  DEBUG_PRINTLN("批量删除低优先级消息...");
  
  // 创建新的消息数组
  MessageData newMessages[MAX_MESSAGES];
  int newIndex = 0;
  int deletedCount = 0;
  
  // 按优先级和时间排序
  sortMessages();
  
  // 先保留高优先级消息，再保留部分低优先级消息
  for (int i = 0; i < messageCount; i++) {
    if (messages[i].priority >= MESSAGE_PRIORITY_NORMAL || deletedCount >= maxDelete) {
      newMessages[newIndex++] = messages[i];
    } else {
      deletedCount++;
    }
  }
  
  // 清空原消息数组
  for (int i = 0; i < messageCount; i++) {
    messages[i].id = "";
    messages[i].content = "";
    messages[i].sender = "";
    messages[i].receiver = "";
    messages[i].timestamp = "";
    messages[i].priority = MESSAGE_PRIORITY_NORMAL;
    messages[i].category = MESSAGE_CATEGORY_GENERAL;
    messages[i].read = false;
    messages[i].archived = false;
    messages[i].valid = false;
  }
  
  // 复制新消息数组到原数组
  for (int i = 0; i < newIndex; i++) {
    messages[i] = newMessages[i];
  }
  
  // 更新消息计数
  int oldCount = messageCount;
  messageCount = newIndex;
  
  // 设置数据更新标志
  if (deletedCount > 0) {
    dataUpdated = true;
    DEBUG_PRINT("已删除 " + String(deletedCount) + " 条低优先级消息");
  }
  
  return deletedCount;
}

// 获取按优先级排序的消息列表
MessageData* MessageManager::getMessagesByPriorityOrder(int& count) {
  static MessageData sortedMessages[MAX_MESSAGES];
  count = 0;
  
  // 复制消息到临时数组
  for (int i = 0; i < messageCount; i++) {
    sortedMessages[i] = messages[i];
    count++;
  }
  
  // 按优先级和时间排序
  for (int i = 0; i < count - 1; i++) {
    for (int j = 0; j < count - i - 1; j++) {
      if (sortedMessages[j].priority < sortedMessages[j + 1].priority) {
        MessageData temp = sortedMessages[j];
        sortedMessages[j] = sortedMessages[j + 1];
        sortedMessages[j + 1] = temp;
      } else if (sortedMessages[j].priority == sortedMessages[j + 1].priority) {
        unsigned long time1 = strtoul(sortedMessages[j].timestamp.c_str(), NULL, 10);
        unsigned long time2 = strtoul(sortedMessages[j + 1].timestamp.c_str(), NULL, 10);
        if (time1 < time2) {
          MessageData temp = sortedMessages[j];
          sortedMessages[j] = sortedMessages[j + 1];
          sortedMessages[j + 1] = temp;
        }
      }
    }
  }
  
  return count > 0 ? sortedMessages : nullptr;
}

// 根据分类获取消息
MessageData* MessageManager::getMessagesByCategory(MessageCategory category, int& count) {
  static MessageData filteredMessages[MAX_MESSAGES];
  count = 0;
  
  for (int i = 0; i < messageCount; i++) {
    if (messages[i].category == category) {
      filteredMessages[count++] = messages[i];
    }
  }
  
  return count > 0 ? filteredMessages : nullptr;
}

// 根据优先级获取消息
MessageData* MessageManager::getMessagesByPriority(MessagePriority priority, int& count) {
  static MessageData filteredMessages[MAX_MESSAGES];
  count = 0;
  
  for (int i = 0; i < messageCount; i++) {
    if (messages[i].priority == priority) {
      filteredMessages[count++] = messages[i];
    }
  }
  
  return count > 0 ? filteredMessages : nullptr;
}

// 根据状态获取消息
MessageData* MessageManager::getMessagesByStatus(MessageStatus status, int& count) {
  static MessageData filteredMessages[MAX_MESSAGES];
  count = 0;
  
  for (int i = 0; i < messageCount; i++) {
    bool isRead = messages[i].read;
    if ((status == MESSAGE_READ && isRead) || (status == MESSAGE_UNREAD && !isRead)) {
      filteredMessages[count++] = messages[i];
    }
  }
  
  return count > 0 ? filteredMessages : nullptr;
}

// 根据多个条件过滤消息
MessageData* MessageManager::filterMessages(MessageCategory category, MessagePriority priority, MessageStatus status, int& count) {
  static MessageData filteredMessages[MAX_MESSAGES];
  count = 0;
  
  for (int i = 0; i < messageCount; i++) {
    bool matchCategory = (category == MESSAGE_CATEGORY_GENERAL) || (messages[i].category == category);
    bool matchPriority = (priority == MESSAGE_PRIORITY_NORMAL) || (messages[i].priority == priority);
    bool matchStatus = (status == MESSAGE_UNREAD) || 
                      ((status == MESSAGE_READ && messages[i].read) || 
                       (status == MESSAGE_UNREAD && !messages[i].read));
    
    if (matchCategory && matchPriority && matchStatus) {
      filteredMessages[count++] = messages[i];
    }
  }
  
  return count > 0 ? filteredMessages : nullptr;
}

// 清理过期消息和低优先级消息
void MessageManager::cleanExpiredMessages() {
  DEBUG_PRINTLN("清理过期消息...");
  
  // 不同优先级消息的过期时间（毫秒）
  const unsigned long HIGH_PRIORITY_EXPIRY = 30 * 24 * 60 * 60 * 1000; // 30天
  const unsigned long NORMAL_PRIORITY_EXPIRY = 7 * 24 * 60 * 60 * 1000; // 7天
  const unsigned long LOW_PRIORITY_EXPIRY = 3 * 24 * 60 * 60 * 1000; // 3天
  
  // 获取当前时间
  unsigned long currentTime = millis();
  
  // 创建新的消息数组
  MessageData newMessages[MAX_MESSAGES];
  int newIndex = 0;
  
  // 复制未过期的消息，优先保留高优先级消息
  for (int i = 0; i < messageCount; i++) {
    // 尝试解析消息时间戳
    unsigned long messageTime = 0;
    if (messages[i].timestamp.length() > 0) {
      messageTime = strtoul(messages[i].timestamp.c_str(), NULL, 10);
    }
    
    // 根据优先级确定过期时间
    unsigned long expiryTime;
    switch (messages[i].priority) {
      case MESSAGE_PRIORITY_HIGH:
        expiryTime = HIGH_PRIORITY_EXPIRY;
        break;
      case MESSAGE_PRIORITY_NORMAL:
        expiryTime = NORMAL_PRIORITY_EXPIRY;
        break;
      case MESSAGE_PRIORITY_LOW:
        expiryTime = LOW_PRIORITY_EXPIRY;
        break;
      default:
        expiryTime = NORMAL_PRIORITY_EXPIRY;
    }
    
    // 检查消息是否未过期
    bool isExpired = false;
    if (messageTime > 0) {
      isExpired = (currentTime - messageTime) > expiryTime;
    }
    
    // 高优先级消息即使过期也保留
    if (!isExpired || messages[i].priority == MESSAGE_PRIORITY_HIGH) {
      newMessages[newIndex++] = messages[i];
    }
  }
  
  // 如果消息数量超过限制，进一步清理低优先级消息
  if (newIndex > MAX_MESSAGES) {
    // 按优先级排序新消息
    for (int i = 0; i < newIndex - 1; i++) {
      for (int j = 0; j < newIndex - i - 1; j++) {
        if (newMessages[j].priority < newMessages[j + 1].priority) {
          MessageData temp = newMessages[j];
          newMessages[j] = newMessages[j + 1];
          newMessages[j + 1] = temp;
        } else if (newMessages[j].priority == newMessages[j + 1].priority) {
          unsigned long time1 = strtoul(newMessages[j].timestamp.c_str(), NULL, 10);
          unsigned long time2 = strtoul(newMessages[j + 1].timestamp.c_str(), NULL, 10);
          if (time1 < time2) {
            MessageData temp = newMessages[j];
            newMessages[j] = newMessages[j + 1];
            newMessages[j + 1] = temp;
          }
        }
      }
    }
    
    // 只保留前MAX_MESSAGES条消息
    newIndex = MAX_MESSAGES;
  }
  
  // 清空原消息数组
  for (int i = 0; i < messageCount; i++) {
    messages[i].id = "";
    messages[i].content = "";
    messages[i].sender = "";
    messages[i].receiver = "";
    messages[i].timestamp = "";
    messages[i].priority = MESSAGE_PRIORITY_NORMAL;
    messages[i].category = MESSAGE_CATEGORY_GENERAL;
    messages[i].read = false;
    messages[i].archived = false;
    messages[i].valid = false;
  }
  
  // 复制新消息数组到原数组
  for (int i = 0; i < newIndex; i++) {
    messages[i] = newMessages[i];
  }
  
  // 更新消息计数
  int oldCount = messageCount;
  messageCount = newIndex;
  
  // 设置数据更新标志
  if (oldCount != messageCount) {
    dataUpdated = true;
    DEBUG_PRINT("已清理 " + String(oldCount - messageCount) + " 条消息");
  }
}