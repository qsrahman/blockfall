#include "persistence.h"

#include <algorithm>
#include <cctype>
#include <charconv>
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

// Writes *out only when the whole value is an integer >= minValue.
bool parseIntAtLeast(const std::string& value, int minValue, int* out) {
    int parsed = 0;
    const char* end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, parsed);
    if (result.ec != std::errc{} || result.ptr != end || parsed < minValue) {
        return false;
    }
    *out = parsed;
    return true;
}

std::filesystem::path envPath(const char* name) {
    const char* value = std::getenv(name);
    return (value != nullptr && value[0] != '\0') ? std::filesystem::path(value)
                                                  : std::filesystem::path{};
}

std::filesystem::path appDataDirFromHome(const std::filesystem::path& home) {
#if defined(_WIN32)
    const std::filesystem::path appData = envPath("APPDATA");
    if (!appData.empty()) {
        return appData / "Blockfall";
    }
    return home.empty() ? home : home / "AppData" / "Roaming" / "Blockfall";
#elif defined(__APPLE__)
    return home.empty() ? home : home / "Library" / "Application Support" / "Blockfall";
#else
    const std::filesystem::path xdg = envPath("XDG_DATA_HOME");
    if (!xdg.empty()) {
        return xdg / "blockfall";
    }
    return home.empty() ? home : home / ".local" / "share" / "blockfall";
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
#if defined(_WIN32)
    std::filesystem::path home = envPath("USERPROFILE");
    if (home.empty()) {
        home = envPath("HOME");
    }
    return defaultSavePathForHome(home);
#else
    return defaultSavePathForHome(envPath("HOME"));
#endif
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
            parseIntAtLeast(value, 1, &data.version);
        } else if (key == "marathon_best_score") {
            parseIntAtLeast(value, 0, &data.marathonBestScore);
        } else if (key == "sprint_best_time_ms") {
            parseIntAtLeast(value, 0, &data.sprintBestTimeMs);
        } else if (key == "sprint_has_best") {
            parseBool(value, &data.sprintHasBestTime);
        } else if (key == "sound_enabled") {
            parseBool(value, &data.soundEnabled);
        } else if (key == "music_enabled") {
            parseBool(value, &data.musicEnabled);
        }
        // Unknown keys are ignored for forward compatibility.
    }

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

    // rename() atomically replaces an existing target on POSIX and Windows.
    std::filesystem::rename(tempPath, path, ec);
    if (ec) {
        std::filesystem::remove(tempPath, ec);
        return false;
    }
    return true;
}

}  // namespace blockfall
