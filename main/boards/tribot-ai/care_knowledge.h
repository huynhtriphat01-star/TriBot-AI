#ifndef CARE_KNOWLEDGE_H
#define CARE_KNOWLEDGE_H

#include <string>

namespace care {

// Short self-help advice in Vietnamese, written for this robot from the pages named in each card.
// Returns the card with its source, or says that there is none.
std::string Guidance(const std::string& topic);
std::string GuidanceTopics();  // "`stress`, `worry`, ..."
size_t GuidanceCount();

}  // namespace care

#endif  // CARE_KNOWLEDGE_H
