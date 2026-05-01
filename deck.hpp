#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <numeric>
#include "bigint.hpp"
#include "rational/rational.h"
using BigInt = bigint::bigint<bigint::BitWidth{128}, bigint::Signedness::Signed>;
using BiggerInt = bigint::bigint<bigint::BitWidth{256}, bigint::Signedness::Signed>;
using Rational = RationalT<BigInt, BiggerInt>;

struct deck {
    std::array<uint8_t, 10> cards;
    inline explicit deck(int num_decks) {
        cards = {
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4),
            static_cast<uint8_t>(num_decks * 4 * 4),
        };

    }
    inline explicit deck(std::array<uint8_t, 10> cards):cards(cards) {}

};
struct pull {
    Rational prob;
    uint8_t card;
};

inline std::vector<pull> pull_random(deck d) {
    std::vector<pull> pulls;
    const auto acc=[](deck cards){
        Rational ac;
        for(auto&card:cards.cards) {
            ac = Rational(ac) + Rational((int)card);
        }
        return ac;
    };
    for(auto i{0uz}; i < d.cards.size(); ++i) {
        auto card_count = d.cards[i];
        if(card_count == 0) {
            continue;
        }
        auto cards_copy = d.cards;
        cards_copy[i] -= 1;
        pull p = pull{
            .prob = Rational((int)card_count) / acc(d),
            .card = uint8_t(i)
        };

        pulls.push_back(p);
    }
    return pulls;
}