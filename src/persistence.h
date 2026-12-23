#pragma once

#include <filesystem>
#include <iosfwd>
#include <string>

namespace blockfall {

struct SaveData {
    int version = 1;
    int marathonBestScore = 0;
    int sprintBestTimeMs = 0;
    bool sprintHasBestTime = false;
    bool soundEnabled = true;
    bool musicEnabled = true;
};

std::filesystem::path defaultSavePath();
std::filesystem::path defaultSavePathForHome(const std::filesystem::path& home);

std::string serializeSaveData(const SaveData& data);
SaveData parseSaveData(std::istream& input);
SaveData parseSaveData(const std::string& text);

SaveData loadSaveData(const std::filesystem::path& path);
bool saveSaveData(const std::filesystem::path& path, const SaveData& data);

}  // namespace blockfall
