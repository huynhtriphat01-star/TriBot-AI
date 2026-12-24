#ifndef WEATHER_H
#define WEATHER_H

#include <string>

// Looks up the forecast from Open-Meteo, which is free for personal use and needs no key.
// An empty city means the one used last. Returns JSON for the assistant to read out.
std::string GetWeather(const std::string& city);

#endif  // WEATHER_H
