#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <numeric>
#include <unordered_map>
#include "rational/rational.h"
// #include "bigint.hpp"
// using BigInt = bigint::bigint<bigint::BitWidth{128}, bigint::Signedness::Signed>;
// using BiggerInt = bigint::bigint<bigint::BitWidth{128+8*4}, bigint::Signedness::Signed>;
// using Rational = RationalT<BigInt, BiggerInt, BigInt::min(), BigInt::max()>;
#define WIDE_INTEGER_HAS_LIMB_TYPE_UINT64
#include <math/wide_integer/uintwide_t.h>
namespace bigint{
    using int128_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(128), uint64_t, void, true>;
    using uint128_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(128), uint64_t>;
    using int256_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(256), uint64_t, void, true>;
    using uint256_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(256), uint64_t>;
    using int512_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(512), uint64_t, void, true>;
    using uint512_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(512), uint64_t>;
    using int1024_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(1024), uint64_t, void, true>;
    using uint1024_t = ::math::wide_integer::uintwide_t<static_cast<size_t>(1024), uint64_t>;
};

using Rational = RationalT<
// int64_t,
// __int128
::bigint::int256_t,
::bigint::int512_t
>;

using FastRational = RationalT<
int64_t,
__int128
>;

using FatRational = RationalT<
::bigint::int512_t,
::bigint::int1024_t
>;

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
    inline uint64_t to_int() const {
        uint64_t a{};
        for(auto card:cards) {
            a*=16;
            a+=card;
        }
        return a;
    }
};

struct pull {
    Rational prob;
    uint8_t card;
    inline bool operator==(const pull&other) const {
        return prob == other.prob and card == other.card;
    }
};

inline static int card_value(uint8_t card) {
    return card+1;
}


// thread_local std::unordered_map<uint64_t, std::vector<pull>> pull_random_m;
inline std::vector<pull> pull_random1(const deck d, int death_value) {
    std::vector<pull> pulls;
    pulls.reserve(13);
    // Rational death_acc(0,1,true);
    // bool possible_to_kill = false;
    const auto acc=[](const deck cards){
        int ac = std::accumulate(cards.cards.begin(), cards.cards.end(), 0);
        return ac;
    };
    int accd = acc(d);
    
    for(auto i{0uz}; i < d.cards.size(); ++i) {
        auto card_count = d.cards[i];
        if(card_count == 0) {
            continue;
        }
        int card_counti = (int)card_count;
        int g = std::gcd(accd, card_counti);

        // if(card_value(i) > death_value) {
        //     possible_to_kill = true;
        //     death_acc += Rational(card_counti/g, accd/g, true);
        // } else {
            pulls.emplace_back(Rational(card_counti/g, accd/g, true), uint8_t(i));
        // }
    }
    // if were possible to kill just accumulate everything into the 10 card so we die once instead of simulating death a bunch of times
    // if(possible_to_kill)
    //     pulls.emplace_back(death_acc, 9);
    return pulls;
}
inline std::vector<pull> pull_random2(const deck d, int hand_v) {
    std::vector<pull> pulls;
    pulls.reserve(13);

    Rational death_acc(0,1,true);
    bool possible_to_kill = false;

    const auto acc = [](const deck cards) {
        int ac = std::accumulate(cards.cards.begin(), cards.cards.end(), 0);
        return ac;
    };
    int accd = acc(d);
    
    for(auto i{0uz}; i < d.cards.size(); ++i) {
        auto card_count = d.cards[i];
        if(card_count == 0) {
            continue;
        }
        int card_counti = (int)card_count;
        int g = std::gcd(accd, card_counti);

        if(hand_v+card_value(i) > 21) {
            possible_to_kill = true;
            death_acc += Rational(card_counti/g, accd/g, true);
        } else {
            pulls.emplace_back(Rational(card_counti/g, accd/g, true), uint8_t(i));
        }
    }
    // if were possible to kill just accumulate everything into the 10 card so we die once instead of simulating death a bunch of times
    if(possible_to_kill)
        pulls.emplace_back(death_acc, 100);
    return pulls;
}

inline auto pull_random(const deck d, int death_value) {
    return pull_random2(d, death_value);
}

// inline std::vector<pull> pull_random(deck d) {
//     auto dint = d.to_int();
//     if(pull_random_m.contains(dint))
//         return pull_random_m.at(dint);
    
//     auto ret = pull_random_impl(d);
//     pull_random_m[dint] = ret;
//     return ret;
// }