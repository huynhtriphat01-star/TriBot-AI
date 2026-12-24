#ifndef RESOURCE_MONITOR_H
#define RESOURCE_MONITOR_H

#include <string>

// Measures what the firmware uses: load of each core and task since the previous call, memory, and
// the stack each task never touched. JSON. Call it from one task only.
std::string DescribeResources();

#endif  // RESOURCE_MONITOR_H
