#ifndef USER_STORE_H
#define USER_STORE_H

#include <string>

// Texts about the owner, such as taste and memories, in a flash partition of their own. The small
// system partition must keep room for the Wi-Fi settings. Main task only.
namespace user_store {

std::string Load(const char* key);
// Returns false when the text could not be stored. NVS skips the write when nothing changed.
bool Save(const char* key, const std::string& text);

}  // namespace user_store

#endif  // USER_STORE_H
