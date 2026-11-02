#pragma once

#include <string>

// Runtime BeatSaver playlist #1001998. An exact map hash is required;
// names/BSR keys aren't sufficient to grant a score-submission exemption.
namespace PlaylistWhitelist {
void StartOnce(void (*onChanged)());
bool ContainsLevelId(std::string const& levelId);
std::string Status();
}
