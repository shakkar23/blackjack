#pragma once
#include <cstdint>
#include <array>


// rank stored as bitmask, but with enough bits to also store counts!
enum PokerRank : std::uint64_t {
    ACE   = 0x0000000000001,
    TWO   = 0x0000000000010,
    THREE = 0x0000000000100,
    FOUR  = 0x0000000001000,
    FIVE  = 0x0000000010000,
    SIX   = 0x0000000100000,
    SEVEN = 0x0000001000000,
    EIGHT = 0x0000010000000,
    NINE  = 0x0000100000000,
    TEN   = 0x0001000000000,
    JACK  = 0x0010000000000,
    QUEEN = 0x0100000000000,
    KING  = 0x1000000000000
};

// suit stored as bitmask
enum PokerSuit : std::uint64_t {
    SPADES = 0b0001,
    HEARTS = 0b0010,
    CLUBS  = 0b0100,
    DIAMONDS = 0b1000
};

struct Card {
    PokerRank rank;
    PokerSuit suit;
};

struct HandBatch;

struct HandReference {
    HandBatch& batch;
    std::size_t idx;

    constexpr inline PokerRank& rank(const std::size_t card_idx) const;
    constexpr inline PokerSuit& suit(const std::size_t card_idx) const;

    constexpr inline const HandReference& operator=(const std::array<Card, 5>& cards) const;
};


constexpr inline const HandReference& HandReference::operator=(const std::array<Card, 5> &cards) const {
    for (std::size_t i = 0; i < 5; i++) {
        rank(i) = cards[i].rank;
        suit(i) = cards[i].suit;
    }

    return *this;
}
struct HandBatch {
    alignas(64) std::array<std::array<PokerRank, 8>, 5> ranks;
    alignas(64) std::array<std::array<PokerSuit, 8>, 5> suits;

    constexpr inline HandReference hand(const std::size_t idx) {
        return { *this, idx };
    }
};

constexpr inline PokerRank& HandReference::rank(const std::size_t card_idx) const {
    return batch.ranks[card_idx][idx];
}

constexpr inline PokerSuit& HandReference::suit(const std::size_t card_idx) const {
    return batch.suits[card_idx][idx];
}
std::int64_t evaluate_batches(
    const std::size_t num_hands,
    const HandBatch* batches
);
