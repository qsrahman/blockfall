#include "persistence.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

namespace blockfall {
namespace {

std::string trim(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])) != 0) {
        ++start;
    }
    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return value.substr(start, end - start);
}

bool parseBool(const std::string& value, bool* out) {
    if (value == "true" || value == "1" || value == "yes" || value == "on") {
        *out = true;
        return true;
    }
    if (value == "false" || value == "0" || value == "no" || value == "off") {
        *out = false;
        return true;
    }
    return false;
}

bool parseInt(const std::string& value, int* out) {
    if (value.empty()) return false;
    std::size_t index = 0;
    int sign = 1;
    if (value[index] == '-') {
        sign = -1;
        ++index;
        if (index >= value.size()) return false;
    }
    int result = 0;
    for (; index < value.size(); ++index) {
        const char c = value[index];
        if (c < '0' || c > '9') return false;
        const int digit = c - '0';
        if (result > (2147483647 - digit) / 10) return false;
        result = result * 10 + digit;
    }
    *out = sign * result;
    return true;
}

std::filesystem::path appDataDirFromHome(const std::filesystem::path& home) {
#if defined(_WIN32)
    (void)home;
    const char* appData = std::getenv("APPDATA");
    if (appData != nullptr && appData[0] != '\0') {
        return std::filesystem::path(appData) / "Blockfall";
    }
    if (!home.empty()) {
        return home / "AppData" / "Roaming" / "Blockfall";
    }
    return {};
#elif defined(__APPLE__)
    if (!home.empty()) {
        return home / "Library" / "Application Support" / "Blockfall";
    }
    return {};
#else
    const char* xdg = std::getenv("XDG_DATA_HOME");
    if (xdg != nullptr && xdg[0] != '\0') {
        return std::filesystem::path(xdg) / "blockfall";
    }
    if (!home.empty()) {
        return home / ".local" / "share" / "blockfall";
    }
    return {};
#endif
}

}  // namespace

std::filesystem::path defaultSavePathForHome(const std::filesystem::path& home) {
    const std::filesystem::path dir = appDataDirFromHome(home);
    if (dir.empty()) {
        return {};
    }
    return dir / "save.cfg";
}

std::filesystem::path defaultSavePath() {
    const char* home = std::getenv("HOME");
#if defined(_WIN32)
    const char* userProfile = std::getenv("USERPROFILE");
    const std::filesystem::path homePath =
        (userProfile != nullptr && userProfile[0] != '\0')
            ? std::filesystem::path(userProfile)
            : (home != nullptr ? std::filesystem::path(home) : std::filesystem::path{});
#else
    const std::filesystem::path homePath =
        (home != nullptr && home[0] != '\0') ? std::filesystem::path(home) : std::filesystem::path{};
#endif
    return defaultSavePathForHome(homePath);
}

std::string serializeSaveData(const SaveData& data) {
    std::ostringstream out;
    out << "version=" << std::max(1, data.version) << "\n";
    out << "marathon_best_score=" << std::max(0, data.marathonBestScore) << "\n";
    out << "sprint_has_best=" << (data.sprintHasBestTime ? "true" : "false") << "\n";
    out << "sprint_best_time_ms=" << std::max(0, data.sprintBestTimeMs) << "\n";
    out << "sound_enabled=" << (data.soundEnabled ? "true" : "false") << "\n";
    out << "music_enabled=" << (data.musicEnabled ? "true" : "false") << "\n";
    return out.str();
}

SaveData parseSaveData(std::istream& input) {
    SaveData data{};
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = trim(trimmed.substr(0, eq));
        const std::string value = trim(trimmed.substr(eq + 1));

        if (key == "version") {
            int parsed = 0;
            if (parseInt(value, &parsed) && parsed >= 1) {
                data.version = parsed;
            }
            // Unknown/invalid version: keep defaults-safe data; caller still gets a valid object.
            continue;
        }
        if (key == "marathon_best_score") {
            int parsed = 0;
            if (parseInt(value, &parsed) && parsed >= 0) {
                data.marathonBestScore = parsed;
            }
            continue;
        }
        if (key == "sprint_best_time_ms") {
            int parsed = 0;
            if (parseInt(value, &parsed) && parsed >= 0) {
                data.sprintBestTimeMs = parsed;
            }
            continue;
        }
        if (key == "sprint_has_best") {
            bool parsed = false;
            if (parseBool(value, &parsed)) {
                data.sprintHasBestTime = parsed;
            }
            continue;
        }
        if (key == "sound_enabled") {
            bool parsed = true;
            if (parseBool(value, &parsed)) {
                data.soundEnabled = parsed;
            }
            continue;
        }
        if (key == "music_enabled") {
            bool parsed = true;
            if (parseBool(value, &parsed)) {
                data.musicEnabled = parsed;
            }
            continue;
        }
        // Unknown keys are ignored for forward compatibility.
    }

    // Normalize inconsistent combinations.
    if (!data.sprintHasBestTime) {
        data.sprintBestTimeMs = std::max(0, data.sprintBestTimeMs);
    } else if (data.sprintBestTimeMs < 0) {
        data.sprintHasBestTime = false;
        data.sprintBestTimeMs = 0;
    }
    if (data.marathonBestScore < 0) data.marathonBestScore = 0;
    if (data.version < 1) data.version = 1;
    return data;
}

SaveData parseSaveData(const std::string& text) {
    std::istringstream input(text);
    return parseSaveData(input);
}

SaveData loadSaveData(const std::filesystem::path& path) {
    SaveData defaults{};
    if (path.empty()) {
        return defaults;
    }
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        return defaults;
    }
    std::ifstream input(path);
    if (!input.is_open()) {
        return defaults;
    }
    return parseSaveData(input);
}

bool saveSaveData(const std::filesystem::path& path, const SaveData& data) {
    if (path.empty()) {
        return false;
    }

    std::error_code ec;
    const std::filesystem::path dir = path.parent_path();
    if (!dir.empty()) {
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            return false;
        }
    }

    std::filesystem::path tempPath = path;
    tempPath += ".tmp";
    {
        std::ofstream output(tempPath, std::ios::trunc);
        if (!output.is_open()) {
            return false;
        }
        output << serializeSaveData(data);
        output.flush();
        if (!output.good()) {
            output.close();
            std::filesystem::remove(tempPath, ec);
            return false;
        }
    }

    std::filesystem::rename(tempPath, path, ec);
    if (!ec) {
        return true;
    }

    // rename() may fail across filesystems or when target exists on some platforms.
    std::filesystem::remove(path, ec);
    ec.clear();
    std::filesystem::rename(tempPath, path, ec);
    if (!ec) {
        return true;
    }

    std::filesystem::remove(tempPath, ec);
    return false;
}

}  // namespace blockfall
