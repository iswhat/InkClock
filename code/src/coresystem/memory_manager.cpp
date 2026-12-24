#include "memory_manager.h"
#include <vector>
#include <map>
#include <Arduino.h>

#if PLATFORM_ESP32
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// 定义互斥锁
static SemaphoreHandle_t memoryMutex = nullptr;

static void initMemoryMutex() {
  if (memoryMutex == nullptr) {
    memoryMutex = xSemaphoreCreateMutex();
  }
}

#define LOCK_MEMORY() \
  if (memoryMutex) { \
    xSemaphoreTake(memoryMutex, portMAX_DELAY); \
  }

#define UNLOCK_MEMORY() \
  if (memoryMutex) { \
    xSemaphoreGive(memoryMutex); \
  }

#else
// 其他平台不使用互斥锁
#define initMemoryMutex()
#define LOCK_MEMORY()
#define UNLOCK_MEMORY()
#endif

// 初始化单例实例
MemoryManager* MemoryManager::instance = nullptr;

// 获取单例实例（线程安全）
MemoryManager* MemoryManager::getInstance() {
  if (instance == nullptr) {
    LOCK_MEMORY();
    if (instance == nullptr) {
      instance = new MemoryManager();
    }
    UNLOCK_MEMORY();
  }
  return instance;
}

// 初始化
bool MemoryManager::init() {
  // 初始化互斥锁
  initMemoryMutex();
  return true;
}

// 创建内存池
void* MemoryManager::createMemoryPool(size_t blockSize, size_t blockCount) {
  MemoryPool pool;
  pool.blockSize = blockSize;
  pool.blockCount = blockCount;
  pool.freeBlocks = blockCount;
  
  // 分配内存池
  pool.pool = malloc(blockSize * blockCount);
  if (pool.pool == nullptr) {
    return nullptr;
  }
  
  // 初始化空闲块链表
  pool.freeList = (void**)malloc(sizeof(void*) * blockCount);
  if (pool.freeList == nullptr) {
    free(pool.pool);
    return nullptr;
  }
  
  // 填充空闲块链表
  for (size_t i = 0; i < blockCount; i++) {
    pool.freeList[i] = (uint8_t*)pool.pool + (i * blockSize);
  }
  
  memoryPools.push_back(pool);
  totalAllocatedMemory += blockSize * blockCount + sizeof(void*) * blockCount;
  if (totalAllocatedMemory > peakAllocatedMemory) {
    peakAllocatedMemory = totalAllocatedMemory;
  }
  
  return pool.pool;
}

// 从内存池分配内存
void* MemoryManager::allocateFromPool(void* poolPtr, size_t size, const char* file, int line) {
  LOCK_MEMORY();
  for (auto& pool : memoryPools) {
    if (pool.pool == poolPtr && size <= pool.blockSize && pool.freeBlocks > 0) {
      void* ptr = pool.freeList[--pool.freeBlocks];
      memset(ptr, 0, pool.blockSize);
      
      // 记录内存分配
      MemoryAllocation allocation;
      allocation.ptr = ptr;
      allocation.size = size;
      allocation.file = file;
      allocation.line = line;
      allocation.time = platformGetMillis();
      allocations.push_back(allocation);
      
      // 注意：这里不能调用 optimizeMemoryUsage() —— 当前已持有非递归锁，
      // 且优化流程会改动 memoryPools 导致迭代器失效。优化由外部低优先级任务触发。
      
      UNLOCK_MEMORY();
      return ptr;
    }
  }
  UNLOCK_MEMORY();
  return nullptr;
}



// 释放内存回内存池
void MemoryManager::freeToPool(void* poolPtr, void* ptr) {
  LOCK_MEMORY();
  for (auto& pool : memoryPools) {
    if (pool.pool == poolPtr) {
      // 检查 ptr 是否属于该内存池
      if (ptr >= pool.pool && ptr < (uint8_t*)pool.pool + (pool.blockSize * pool.blockCount)) {
        // 必须正好落在块起始地址上
        if (((uint8_t*)ptr - (uint8_t*)pool.pool) % pool.blockSize != 0) {
          UNLOCK_MEMORY();
          return;
        }
        // 重复释放检查
        for (size_t i = 0; i < pool.freeBlocks; i++) {
          if (pool.freeList[i] == ptr) {
            UNLOCK_MEMORY();
            return;
          }
        }
        // 空闲表已满（不应发生，防御性检查避免越界写）
        if (pool.freeBlocks >= pool.blockCount) {
          UNLOCK_MEMORY();
          return;
        }
        pool.freeList[pool.freeBlocks++] = ptr;
        
        // 移除内存分配记录
        for (auto it = allocations.begin(); it != allocations.end(); ++it) {
          if (it->ptr == ptr) {
            allocations.erase(it);
            break;
          }
        }
        
        UNLOCK_MEMORY();
        return;
      }
      break;
    }
  }
  UNLOCK_MEMORY();
}

// 销毁内存池
void MemoryManager::destroyMemoryPool(void* poolPtr) {
  for (auto it = memoryPools.begin(); it != memoryPools.end(); ++it) {
    if (it->pool == poolPtr) {
      totalAllocatedMemory -= it->blockSize * it->blockCount + sizeof(void*) * it->blockCount;
      free(it->freeList);
      free(it->pool);
      memoryPools.erase(it);
      return;
    }
  }
}

// 获取内存池使用情况
void MemoryManager::getMemoryPoolInfo(void* poolPtr, size_t& totalBlocks, size_t& freeBlocks, size_t& usedBlocks) {
  for (auto& pool : memoryPools) {
    if (pool.pool == poolPtr) {
      totalBlocks = pool.blockCount;
      freeBlocks = pool.freeBlocks;
      usedBlocks = pool.blockCount - pool.freeBlocks;
      return;
    }
  }
  totalBlocks = 0;
  freeBlocks = 0;
  usedBlocks = 0;
}

// 获取内存池使用情况（兼容旧接口）
void MemoryManager::getMemoryPoolInfo(void* poolPtr, size_t& totalBlocks, size_t& freeBlocks) {
  size_t usedBlocks;
  getMemoryPoolInfo(poolPtr, totalBlocks, freeBlocks, usedBlocks);
}

// 执行内存清理
void MemoryManager::cleanupMemory() {
  // 检查并清理内存泄漏
  checkMemoryLeaks();
  
  // 更新内存使用统计
  updateMemoryStats();
}

// 检查内存泄漏
void MemoryManager::checkMemoryLeaks() {
  size_t currentHeap = platformGetFreeHeap();
  static size_t previousHeap = 0;
  static int leakCounter = 0;
  static unsigned long lastCheckTime = 0;
  
  unsigned long currentTime = platformGetMillis();
  if (lastCheckTime == 0) {
    previousHeap = currentHeap;
    lastCheckTime = currentTime;
    return;
  }
  
  if (currentTime - lastCheckTime < 5000) {
    return;
  }
  lastCheckTime = currentTime;
  
  if (currentHeap < previousHeap) {
    size_t heapLoss = previousHeap - currentHeap;
    if (heapLoss > 512) {
      leakCounter++;
      if (leakCounter >= 5) {
        Serial.printf("[MemoryManager] Memory leak detected! Lost %zu bytes over %d checks. Free heap: %zu\n", 
                      heapLoss * leakCounter, leakCounter, currentHeap);
        leakCounter = 0;
      }
    }
  } else {
    leakCounter = 0;
  }
  
  previousHeap = currentHeap;
  lastMemoryUpdate = currentTime;
}

// 更新内存统计信息
void MemoryManager::updateMemoryStats() {
  lastMemoryUpdate = platformGetMillis();
  
  // 可以在这里添加更详细的内存统计
}

// 获取内存使用统计
void MemoryManager::getMemoryStats(size_t& totalMemory, size_t& usedMemory, size_t& peakMemory, size_t& freeMemory) {
  size_t freeHeap = platformGetFreeHeap();
  // 根据平台类型获取合理的总RAM大小估计
  size_t totalHeap = 0;
  PlatformType platform = getPlatformType();
  switch(platform) {
    case PlatformType::PLATFORM_ESP32:
      totalHeap = 512 * 1024; // ESP32有512KB RAM
      break;
    case PlatformType::PLATFORM_ESP8266:
      totalHeap = 80 * 1024; // ESP8266有80KB RAM
      break;
    case PlatformType::PLATFORM_NRF52:
      totalHeap = 64 * 1024; // nRF52有64KB RAM
      break;
    case PlatformType::PLATFORM_STM32:
      totalHeap = 20 * 1024; // 假设STM32有20KB RAM
      break;
    case PlatformType::PLATFORM_RP2040:
      totalHeap = 264 * 1024; // RP2040有264KB RAM
      break;
    default:
      totalHeap = 100 * 1024; // 默认值
  }
  
  totalMemory = totalHeap;
  usedMemory = totalHeap - freeHeap + totalAllocatedMemory;
  peakMemory = peakAllocatedMemory;
  freeMemory = freeHeap;
}

// 获取内存使用统计（兼容旧接口）
void MemoryManager::getMemoryStats(size_t& totalMemory, size_t& usedMemory, size_t& peakMemory) {
  size_t freeMemory;
  getMemoryStats(totalMemory, usedMemory, peakMemory, freeMemory);
}

// 获取内存池数量
size_t MemoryManager::getMemoryPoolCount() {
  return memoryPools.size();
}

// 清理所有内存池
void MemoryManager::clearAllMemoryPools() {
  for (auto& pool : memoryPools) {
    free(pool.freeList);
    free(pool.pool);
  }
  memoryPools.clear();
  totalAllocatedMemory = 0;
  peakAllocatedMemory = 0;
}

// 直接分配内存
void* MemoryManager::allocate(size_t size, const char* file, int line) {
  void* ptr = malloc(size);
  if (ptr) {
    LOCK_MEMORY();
    totalAllocatedMemory += size;
    if (totalAllocatedMemory > peakAllocatedMemory) {
      peakAllocatedMemory = totalAllocatedMemory;
    }
    
    // 记录内存分配
    MemoryAllocation allocation;
    allocation.ptr = ptr;
    allocation.size = size;
    allocation.file = file;
    allocation.line = line;
    allocation.time = platformGetMillis();
    allocations.push_back(allocation);
    UNLOCK_MEMORY();
  }
  return ptr;
}

// 直接分配内存（兼容旧接口）
void* MemoryManager::allocate(size_t size) {
  return allocate(size, nullptr, 0);
}

// 直接释放内存
void MemoryManager::free(void* ptr) {
  if (!ptr) return;
  LOCK_MEMORY();
  bool isPoolPointer = false;
  for (auto& pool : memoryPools) {
    if (ptr >= pool.pool && ptr < (uint8_t*)pool.pool + (pool.blockSize * pool.blockCount)) {
      isPoolPointer = true;
      size_t offset = (size_t)((uint8_t*)ptr - (uint8_t*)pool.pool);
      if (offset % pool.blockSize == 0 && pool.freeBlocks < pool.blockCount) {
        bool dup = false;
        for (size_t i = 0; i < pool.freeBlocks; i++) {
          if (pool.freeList[i] == ptr) { dup = true; break; }
        }
        if (!dup) {
          pool.freeList[pool.freeBlocks++] = ptr;
          for (auto it = allocations.begin(); it != allocations.end(); ++it) {
            if (it->ptr == ptr) {
              totalAllocatedMemory -= it->size;
              allocations.erase(it);
              break;
            }
          }
        }
      }
      break;
    }
  }
  if (!isPoolPointer) {
    // 移除内存分配记录
    for (auto it = allocations.begin(); it != allocations.end(); ++it) {
      if (it->ptr == ptr) {
        totalAllocatedMemory -= it->size;
        allocations.erase(it);
        break;
      }
    }
  }
  UNLOCK_MEMORY();
  // 池内指针只还回所属池，绝不对其调用 ::free
  if (!isPoolPointer) {
    ::free(ptr);
  }
}

// 获取当前空闲内存
size_t MemoryManager::getFreeMemory() {
  return platformGetFreeHeap();
}

// 合并相似的内存池
void MemoryManager::mergeSimilarPools() {
  // 按块大小分组内存池
  std::map<size_t, std::vector<size_t>> poolsByBlockSize;
  for (size_t i = 0; i < memoryPools.size(); ++i) {
    poolsByBlockSize[memoryPools[i].blockSize].push_back(i);
  }
  
  // 合并相同块大小的内存池
  for (auto& entry : poolsByBlockSize) {
    if (entry.second.size() > 1) {
      // 计算总块数
      size_t totalBlocks = 0;
      size_t totalFreeBlocks = 0;
      for (size_t index : entry.second) {
        totalBlocks += memoryPools[index].blockCount;
        totalFreeBlocks += memoryPools[index].freeBlocks;
      }
      
      // 只有当空闲块比例较高时才合并
      if (totalFreeBlocks > totalBlocks * 0.5) {
        // 创建新的合并内存池
        void* newPool = createMemoryPool(entry.first, totalBlocks);
        if (newPool) {
          // 销毁旧内存池
          std::vector<size_t> poolsToRemove = entry.second;
          // 按索引从大到小排序，避免删除时影响其他索引
          std::sort(poolsToRemove.begin(), poolsToRemove.end(), std::greater<size_t>());
          for (size_t index : poolsToRemove) {
            if (index < memoryPools.size()) {
              auto& oldPool = memoryPools[index];
              totalAllocatedMemory -= oldPool.blockSize * oldPool.blockCount + sizeof(void*) * oldPool.blockCount;
              free(oldPool.freeList);
              free(oldPool.pool);
              memoryPools.erase(memoryPools.begin() + index);
            }
          }
          Serial.printf("[MemoryManager] Merged %zu memory pools with block size %zu\n", entry.second.size(), entry.first);
        }
      }
    }
  }
}

// 分割过大的内存池
void MemoryManager::splitLargePools() {
  for (auto it = memoryPools.begin(); it != memoryPools.end();) {
    if (it->blockCount > 100 && it->freeBlocks > it->blockCount * 0.8) {
      // 分割为两个较小的内存池
      size_t newBlockCount = it->blockCount / 2;
      void* newPool = createMemoryPool(it->blockSize, newBlockCount);
      if (newPool) {
        it->blockCount -= newBlockCount;
        it->freeBlocks -= newBlockCount;
      }
    }
    ++it;
  }
}

// 检查内存使用预警
void MemoryManager::checkMemoryWarning() {
  size_t totalMemory, usedMemory, peakMemory, freeMemory;
  getMemoryStats(totalMemory, usedMemory, peakMemory, freeMemory);
  
  size_t usagePercentage = (usedMemory * 100) / totalMemory;
  if (usagePercentage >= memoryWarningThreshold) {
    Serial.printf("[MemoryManager] Memory warning: %zu%% usage\n", usagePercentage);
    // 只告警，不再回调 optimizeMemoryUsage()（否则与 optimizeMemoryUsage 互相递归）
  }
}

// 打印内存分配详情
void MemoryManager::printMemoryAllocations() {
  Serial.println("[MemoryManager] Memory allocations:");
  for (const auto& allocation : allocations) {
    Serial.printf("  Address: %p, Size: %zu bytes, File: %s, Line: %d, Time: %lu\n", 
                 allocation.ptr, allocation.size, 
                 allocation.file ? allocation.file : "unknown", 
                 allocation.line, allocation.time);
  }
  Serial.printf("[MemoryManager] Total allocations: %zu\n", allocations.size());
}

// 执行内存碎片整理
void MemoryManager::defragmentMemory() {
  #ifdef ARDUINO
    #if defined(ESP32)
      // ESP32 内存碎片整理
      // 尝试分配和释放不同大小的内存块来整理碎片
      for (size_t size = 4096; size >= 512; size /= 2) {
        void* temp = malloc(size);
        if (temp) {
          free(temp);
          break; // 成功分配后停止
        }
      }
    #elif defined(ESP8266)
      // ESP8266 内存碎片整理
      // 尝试分配和释放大内存块来整理碎片
      for (size_t size = 4096; size >= 512; size /= 2) {
        void* temp = malloc(size);
        if (temp) {
          free(temp);
          break; // 成功分配后停止
        }
      }
    #endif
  #endif
  
  // 注意：这里只做本层工作，不再回调 optimizeMemoryUsage()
  // （optimizeMemoryUsage -> defragmentMemory 单向调用，避免无限递归）
  
  // 打印内存碎片整理结果
  size_t totalMemory, usedMemory, peakMemory, freeMemory;
  getMemoryStats(totalMemory, usedMemory, peakMemory, freeMemory);
  Serial.printf("[MemoryManager] Memory defragmentation completed. Free memory: %zu bytes\n", freeMemory);
}

// 优化内存使用
void MemoryManager::optimizeMemoryUsage() {
  // 清理未使用的内存池
  for (auto it = memoryPools.begin(); it != memoryPools.end();) {
    if (it->freeBlocks == it->blockCount) {
      // 所有块都空闲，可以销毁该内存池
      totalAllocatedMemory -= it->blockSize * it->blockCount + sizeof(void*) * it->blockCount;
      free(it->freeList);
      free(it->pool);
      it = memoryPools.erase(it);
    } else {
      ++it;
    }
  }
  
  // 合并相似的内存池
  mergeSimilarPools();
  
  // 分割过大的内存池
  splitLargePools();
  
  // 执行内存碎片整理
  defragmentMemory();
  
  // 检查内存使用预警
  checkMemoryWarning();
  
  // 更新内存统计
  updateMemoryStats();
  
  // 打印内存优化结果
  size_t totalMemory, usedMemory, peakMemory, freeMemory;
  getMemoryStats(totalMemory, usedMemory, peakMemory, freeMemory);
  Serial.printf("[MemoryManager] Memory optimization completed. Free: %zu bytes, Used: %zu bytes, Peak: %zu bytes\n", 
               freeMemory, usedMemory, peakMemory);
}

// 设置内存警告阈值
void MemoryManager::setMemoryWarningThreshold(size_t threshold) {
  if (threshold >= 0 && threshold <= 100) {
    memoryWarningThreshold = threshold;
  }
}

