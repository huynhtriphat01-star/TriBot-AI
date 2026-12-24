#ifndef CARE_SAFETY_H
#define CARE_SAFETY_H

#include <string>

namespace care {

// Whether a sentence speaks of suicide, self-harm or killing. Prefers a false alarm to a miss: the
// answer to an alarm is only a phone number on the screen. It is a list of phrases and not a
// diagnosis, and it will miss indirect wording.
bool SpeaksOfDanger(const std::string& speech);

// Health matters that are stored only after the owner agreed.
bool IsHealthMatter(const std::string& text);

// Whether a sentence sounds sad, tired or stressed. Only used to keep jokes off the screen for a
// while; it is a list of words and says nothing about how the speaker really is.
bool SoundsLow(const std::string& speech);

enum class Request { kNone, kBreathing, kGrounding, kStop };
// Plain requests for a guided exercise. Questions about one are left to the assistant.
Request ParseRequest(const std::string& speech);

// Vietnamese services, checked on 2026-12-24. See docs/tricare/SAFETY.md before changing them.
extern const char kHelpScreen[];
extern const char kHelpSpoken[];

}  // namespace care

#endif  // CARE_SAFETY_H
