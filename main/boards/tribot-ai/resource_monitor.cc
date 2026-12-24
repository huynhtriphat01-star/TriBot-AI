#include "resource_monitor.h"

#include <esp_heap_caps.h>
#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <algorithm>
#include <map>
#include <vector>

#include "cjson_utils.h"

namespace {
void AddHeap(cJSON* root, const char* name, uint32_t caps) {
    cJSON* item = cJSON_AddObjectToObject(root, name);
    cJSON_AddNumberToObject(item, "total", heap_caps_get_total_size(caps));
    cJSON_AddNumberToObject(item, "free", heap_caps_get_free_size(caps));
    cJSON_AddNumberToObject(item, "least_free", heap_caps_get_minimum_free_size(caps));
    cJSON_AddNumberToObject(item, "largest_block", heap_caps_get_largest_free_block(caps));
}
}  // namespace

std::string DescribeResources() {
    static std::map<UBaseType_t, uint32_t> before;  // Run time by task number
    static uint32_t before_total = 0;

    std::vector<TaskStatus_t> tasks(uxTaskGetNumberOfTasks() + 4);
    uint32_t total = 0;
    tasks.resize(uxTaskGetSystemState(tasks.data(), tasks.size(), &total));
    const uint32_t elapsed = std::max<uint32_t>(total - before_total, 1);

    CJsonUniquePtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "window_ms", elapsed / 1000);
    std::map<UBaseType_t, uint32_t> now;
    std::vector<std::pair<uint32_t, const TaskStatus_t*>> busy;
    for (const auto& task : tasks) {
        now[task.xTaskNumber] = task.ulRunTimeCounter;
        const uint32_t used = task.ulRunTimeCounter - before[task.xTaskNumber];
        const std::string name = task.pcTaskName;
        if (name == "IDLE0" || name == "IDLE1") {
            const double load = 100.0 - std::min(100.0, 100.0 * used / elapsed);
            cJSON_AddNumberToObject(root.get(), name == "IDLE0" ? "core0_percent" : "core1_percent",
                                    static_cast<int>(load * 10) / 10.0);
        } else {
            busy.emplace_back(used, &task);
        }
    }
    std::sort(busy.begin(), busy.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    cJSON* top = cJSON_AddObjectToObject(root.get(), "tasks_percent");
    for (size_t i = 0; i < busy.size() && i < 8; i++) {
        cJSON_AddNumberToObject(top, busy[i].second->pcTaskName,
                                static_cast<int>(1000.0 * busy[i].first / elapsed) / 10.0);
    }
    cJSON* stacks = cJSON_AddObjectToObject(root.get(), "stack_bytes_never_used");
    for (const auto& task : tasks) {
        cJSON_AddNumberToObject(stacks, task.pcTaskName, task.usStackHighWaterMark);
    }
    AddHeap(root.get(), "sram", MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    AddHeap(root.get(), "dma", MALLOC_CAP_DMA);
    AddHeap(root.get(), "psram", MALLOC_CAP_SPIRAM);
    before = std::move(now);
    before_total = total;
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root.get()));
    return text ? text.get() : "{}";
}
