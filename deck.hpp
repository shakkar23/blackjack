#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <numeric>
#include <boost/rational.hpp>
#include <boost/multiprecision/cpp_int.hpp>
using BigInt = boost::multiprecision::cpp_int;
using Rational = boost::rational<BigInt>;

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
    for(auto i{0uz}; i < d.cards.size(); ++i) {
        auto card_count = d.cards[i];
        if(card_count == 0) {
            continue;
        }
        auto cards_copy = d.cards;
        cards_copy[i] -= 1;
        pull p = pull{
            .prob = Rational(card_count) / std::accumulate(d.cards.begin(), d.cards.end(), Rational(0)),
            .card = uint8_t(i)
        };

        pulls.push_back(p);
    }
    return pulls;
}