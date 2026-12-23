#include "persistence.h"
#include "test_support.h"

#include <iostream>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

using blockfall::SaveData;
using blockfall::test::counts;

void test_default_path_for_home_platform_shape() {
    const std::filesystem::path p = blockfall::defaultSavePathForHome("/tmp/home");
#if defined(_WIN32)
    // Windows depends on APPDATA env; skip strict shape in this environment-agnostic test.
    (void)p;
#else
    BF_TEST(!p.empty());
    BF_TEST(p.filename() == "save.cfg");
#if defined(__APPLE__)
    BF_TEST(p == std::filesystem::path("/tmp/home/Library/Application Support/Blockfall/save.cfg"));
#else
    // Linux path may depend on XDG_DATA_HOME; when unset helper uses ~/.local/share/blockfall.
    const char* xdg = std::getenv("XDG_DATA_HOME");
    if (xdg == nullptr || xdg[0] == '\0') {
        BF_TEST(p == std::filesystem::path("/tmp/home/.local/share/blockfall/save.cfg"));
    }
#endif
#endif
}

void test_parse_valid_data() {
    const SaveData data = blockfall::parseSaveData(
        "version=1\n"
        "marathon_best_score=12345\n"
        "sprint_has_best=true\n"
        "sprint_best_time_ms=98765\n"
        "sound_enabled=false\n"
        "music_enabled=false\n");
    BF_TEST_EQ(data.version, 1);
    BF_TEST_EQ(data.marathonBestScore, 12345);
    BF_TEST(data.sprintHasBestTime);
    BF_TEST_EQ(data.sprintBestTimeMs, 98765);
    BF_TEST_EQ(data.soundEnabled, false);
    BF_TEST_EQ(data.musicEnabled, false);
}

void test_parse_missing_or_malformed_uses_defaults() {
    const SaveData data = blockfall::parseSaveData("version=banana\nmarathon_best_score=-5\nsound_enabled=maybe\n");
    BF_TEST_EQ(data.version, 1);
    BF_TEST_EQ(data.marathonBestScore, 0);
    BF_TEST_EQ(data.sprintBestTimeMs, 0);
    BF_TEST_EQ(data.sprintHasBestTime, false);
    BF_TEST_EQ(data.soundEnabled, true);
    BF_TEST_EQ(data.musicEnabled, true);
}

void test_parse_ignores_unknown_keys_and_comments() {
    const SaveData data = blockfall::parseSaveData(
        "# comment\n"
        "version=2\n"
        "unknown=hello\n"
        "sound_enabled=0\n");
    BF_TEST_EQ(data.version, 2);
    BF_TEST_EQ(data.soundEnabled, false);
    BF_TEST_EQ(data.marathonBestScore, 0);
}

void test_serialize_round_trip() {
    SaveData in{};
    in.version = 1;
    in.marathonBestScore = 42;
    in.sprintHasBestTime = true;
    in.sprintBestTimeMs = 6543;
    in.soundEnabled = false;
    in.musicEnabled = false;
    const std::string text = blockfall::serializeSaveData(in);
    const SaveData out = blockfall::parseSaveData(text);
    BF_TEST_EQ(out.version, 1);
    BF_TEST_EQ(out.marathonBestScore, 42);
    BF_TEST(out.sprintHasBestTime);
    BF_TEST_EQ(out.sprintBestTimeMs, 6543);
    BF_TEST_EQ(out.soundEnabled, false);
    BF_TEST_EQ(out.musicEnabled, false);
}

void test_load_missing_returns_defaults() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "blockfall-missing-save-does-not-exist.cfg";
    std::error_code ec;
    std::filesystem::remove(path, ec);
    const SaveData data = blockfall::loadSaveData(path);
    BF_TEST_EQ(data.marathonBestScore, 0);
    BF_TEST_EQ(data.sprintBestTimeMs, 0);
    BF_TEST_EQ(data.sprintHasBestTime, false);
    BF_TEST_EQ(data.soundEnabled, true);
    BF_TEST_EQ(data.musicEnabled, true);
}

void test_save_then_load_round_trip() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "blockfall-tests";
    const std::filesystem::path path = dir / "save.cfg";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);

    SaveData in{};
    in.marathonBestScore = 9001;
    in.sprintHasBestTime = true;
    in.sprintBestTimeMs = 123456;
    in.soundEnabled = false;
    in.musicEnabled = false;
    BF_TEST(blockfall::saveSaveData(path, in));
    BF_TEST(std::filesystem::exists(path, ec));

    const SaveData out = blockfall::loadSaveData(path);
    BF_TEST_EQ(out.marathonBestScore, 9001);
    BF_TEST(out.sprintHasBestTime);
    BF_TEST_EQ(out.sprintBestTimeMs, 123456);
    BF_TEST_EQ(out.soundEnabled, false);
    BF_TEST_EQ(out.musicEnabled, false);

    std::filesystem::remove_all(dir, ec);
}

void test_malformed_file_loads_as_defaults_safely() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "blockfall-tests-malformed";
    const std::filesystem::path path = dir / "save.cfg";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    {
        std::ofstream out(path);
        out << "not a valid format\n===\nmarathon_best_score = nope\n";
    }

    const SaveData data = blockfall::loadSaveData(path);
    BF_TEST_EQ(data.marathonBestScore, 0);
    BF_TEST_EQ(data.soundEnabled, true);
    BF_TEST_EQ(data.musicEnabled, true);
    BF_TEST_EQ(data.sprintHasBestTime, false);

    std::filesystem::remove_all(dir, ec);
}

void test_save_overwrites_and_leaves_no_temp_file() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "blockfall-tests-overwrite";
    const std::filesystem::path path = dir / "save.cfg";
    std::filesystem::path tempPath = path;
    tempPath += ".tmp";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);

    SaveData first{};
    first.marathonBestScore = 10;
    first.soundEnabled = false;
    BF_TEST(blockfall::saveSaveData(path, first));

    SaveData second{};
    second.marathonBestScore = 20;
    second.soundEnabled = true;
    BF_TEST(blockfall::saveSaveData(path, second));
    BF_TEST(std::filesystem::exists(path, ec));
    BF_TEST(!std::filesystem::exists(tempPath, ec));

    const SaveData out = blockfall::loadSaveData(path);
    BF_TEST_EQ(out.marathonBestScore, 20);
    BF_TEST_EQ(out.soundEnabled, true);

    std::filesystem::remove_all(dir, ec);
}

void test_empty_save_path_is_noop() {
    BF_TEST(!blockfall::saveSaveData(std::filesystem::path{}, SaveData{}));
    const SaveData data = blockfall::loadSaveData(std::filesystem::path{});
    BF_TEST_EQ(data.marathonBestScore, 0);
    BF_TEST_EQ(data.soundEnabled, true);
}

}  // namespace

int runPersistenceTests() {
    counts().reset();

    test_default_path_for_home_platform_shape();
    test_parse_valid_data();
    test_parse_missing_or_malformed_uses_defaults();
    test_parse_ignores_unknown_keys_and_comments();
    test_serialize_round_trip();
    test_load_missing_returns_defaults();
    test_save_then_load_round_trip();
    test_malformed_file_loads_as_defaults_safely();
    test_save_overwrites_and_leaves_no_temp_file();
    test_empty_save_path_is_noop();

    std::cout << "persistence_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
