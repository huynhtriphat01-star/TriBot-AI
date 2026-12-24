#include "user_store.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

#define TAG "UserStore"

namespace {
constexpr char kPartition[] = "user";

nvs_handle_t Open() {
    static nvs_handle_t handle = 0;
    static bool tried = false;
    if (!tried) {
        tried = true;
        esp_err_t err = nvs_flash_init_partition(kPartition);
        if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            // Never formatted: this space used to belong to another partition.
            nvs_flash_erase_partition(kPartition);
            err = nvs_flash_init_partition(kPartition);
        }
        if (err == ESP_OK) {
            err = nvs_open_from_partition(kPartition, "user", NVS_READWRITE, &handle);
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Not available: %s", esp_err_to_name(err));
            handle = 0;
        }
    }
    return handle;
}
}  // namespace

namespace user_store {

std::string Load(const char* key) {
    const nvs_handle_t handle = Open();
    size_t length = 0;
    if (handle == 0 || nvs_get_str(handle, key, nullptr, &length) != ESP_OK || length == 0) {
        return "";
    }
    std::string text(length, '\0');
    if (nvs_get_str(handle, key, text.data(), &length) != ESP_OK) {
        return "";
    }
    text.resize(length - 1);
    return text;
}

bool Save(const char* key, const std::string& text) {
    const nvs_handle_t handle = Open();
    esp_err_t err = handle == 0 ? ESP_ERR_INVALID_STATE : nvs_set_str(handle, key, text.c_str());
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot save %s: %s", key, esp_err_to_name(err));
    }
    return err == ESP_OK;
}

}  // namespace user_store
