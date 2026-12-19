#include "piece.h"
#include "test_support.h"

#include <array>
#include <cstddef>

namespace {

using blockfall::kPreviewCount;
using blockfall::test::counts;
using blockfall::PieceQueue;
using blockfall::PieceType;

constexpr std::array<PieceType, 7> kAllTypes = {
    PieceType::I, PieceType::O, PieceType::T, PieceType::J,
    PieceType::L, PieceType::S, PieceType::Z,
};

bool isFullBag(const std::array<PieceType, 7>& pieces) {
    std::array<bool, 7> seen{};
    for (PieceType type : pieces) {
        const std::size_t index = static_cast<std::size_t>(type);
        if (seen[index]) {
            return false;
        }
        seen[index] = true;
    }
    return true;
}

bool isValidType(PieceType type) {
    return static_cast<std::size_t>(type) < kAllTypes.size();
}

void test_fixed_seed_is_repeatable() {
    PieceQueue first(12345);
    PieceQueue second(12345);
    for (int i = 0; i < 100; ++i) {
        BF_TEST_EQ(first.takeNext(), second.takeNext());
        BF_TEST(first.preview() == second.preview());
    }
}

void test_every_bag_contains_each_piece_once() {
    PieceQueue queue(9876);
    for (int bag = 0; bag < 200; ++bag) {
        // Bags are appended whole, so consumed pieces stay aligned to bag boundaries.
        std::array<PieceType, 7> group{};
        for (PieceType& slot : group) {
            slot = queue.takeNext();
        }
        BF_TEST(isFullBag(group));
    }
}

void test_preview_starts_with_next_piece() {
    PieceQueue queue(2024);
    for (int i = 0; i < 100; ++i) {
        const auto previews = queue.preview();
        BF_TEST_EQ(queue.takeNext(), previews[0]);
    }
}

void test_preview_stays_full_and_matches_future_pieces() {
    PieceQueue queue(42);
    for (int round = 0; round < 40; ++round) {
        const auto previews = queue.preview();
        BF_TEST(previews.size() == static_cast<std::size_t>(kPreviewCount));
        for (PieceType type : previews) {
            BF_TEST(isValidType(type));
        }

        for (std::size_t i = 0; i < previews.size(); ++i) {
            BF_TEST_EQ(queue.takeNext(), previews[i]);

            const auto refreshed = queue.preview();
            BF_TEST(refreshed.size() == static_cast<std::size_t>(kPreviewCount));
            for (PieceType type : refreshed) {
                BF_TEST(isValidType(type));
            }
            for (std::size_t k = 0; k + i + 1 < previews.size(); ++k) {
                BF_TEST_EQ(refreshed[k], previews[i + 1 + k]);
            }
        }
    }
}

}  // namespace

int run_queue_tests() {
    counts().reset();

    test_fixed_seed_is_repeatable();
    test_every_bag_contains_each_piece_once();
    test_preview_starts_with_next_piece();
    test_preview_stays_full_and_matches_future_pieces();

    std::cout << "queue_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " passed\n";
    return counts().failed;
}
