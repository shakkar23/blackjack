#include "deck.hpp"
#include "static_vector.hpp"
#include "avx_eval.hpp"

#include <iostream>
#include <iomanip>
#include <algorithm>
#include <ranges>
#include <fstream>
#include <format>
#include <execution>
#include <print>
#include <thread>
#include <cassert>
#include <bitset>
#include <ranges>

constexpr int deck_size = 8;
constexpr std::size_t n_ranks = 13;
constexpr std::size_t n_suits = 4;

inline static bool is_valid_card(char card) {
    switch(card) {
        case 'a':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
        case '0':
            return true;
        default:
            return false;
    }
}

inline static size_t card_to_index(char card) {
    switch(card) {
        case 'a':
            return 0;
        case '2':
            return 1;
        case '3':
            return 2;
        case '4':
            return 3;
        case '5':
            return 4;
        case '6':
            return 5;
        case '7':
            return 6;
        case '8':
            return 7;
        case '9':
            return 8;
        case '0':
            return 9;
        case 'j':
            return 10;
        case 'q':
            return 11;
        case 'k':
            return 12;
        default:
            break;
    }
    throw std::runtime_error(std::string("bad card index") + card);
}

inline static size_t suit_to_index(char suit) {
    switch(suit) {
        case 's':
            return 0;
        case 'c':
            return 1;
        case 'h':
            return 2;
        case 'd':
            return 3;
        default:
            break;
    }
    throw std::runtime_error(std::string("suit no work") + suit);
}

inline static char index_to_card(size_t index) {
    static const char cards[] = {'a', '2', '3', '4', '5', '6', '7', '8', '9', '0', 'j', 'q', 'k'};
    
    if (index >= sizeof(cards)) {
        throw std::runtime_error("bad card index: " + std::to_string(index));
    }
    return cards[index];
}

inline static char index_to_suit(size_t index) {
    static const char suits[] = {'s', 'c', 'h', 'd'};
    
    if (index >= sizeof(suits)) {
        throw std::runtime_error("suit no work: " + std::to_string(index));
    }
    return suits[index];
}


inline static std::pair<int,bool> hand_value(const std::vector<uint8_t>&hand) {
    int total = 0;
    int num_aces = 0;

    for(auto card : hand) {
        if (card == 0)
        {
            num_aces++;
        } else
        {
            total += card_value(card);
        }
    }
    if (num_aces == 0) return {total, false};

    auto highAceTotal = total + 11 + num_aces - 1;
    auto lowAceTotal = total + num_aces;

    if (highAceTotal > 21) 
        return {lowAceTotal, true};

    return {highAceTotal, false};
}

enum class action {
    stand,
    hit,
    double_down,
    split,
};

const char* action_to_str(action a) {
    switch(a) {
        case action::stand:
            return "stand";
        case action::hit:
            return "hit";
        case action::double_down:
            return "double_down";
        case action::split:
            return "split";
    }
    throw std::runtime_error("bad action converted to str");
}

template<auto puller = pull_random>
inline static Rational dealer_rollout(deck cards, uint8_t dealer_card, int value) {
    const auto recurse = [](this auto& self, deck &cards, std::vector<uint8_t> &dealer_hand, int value) -> Rational {
        if(value > 21)
            return Rational(-1,1,true);
        auto [dealer_value, is_soft] = hand_value(dealer_hand);
        auto pulls = puller(cards, dealer_value);
        // auto pulls2 = pull_random2(cards, dealer_value);
        // if(std::ranges::mismatch(std::views::take(pulls2, pulls2.size()-1), pulls).in2 != (pulls.begin() + (pulls2.size()-1))) {
        //     std::cout << std::endl << std::endl << std::endl;
        //     for(auto&p:pulls) {
        //         std::cout << p.prob << " " << int(p.card) << std::endl;
        //     }
        //     std::cout << std::endl;
        //     for(auto&p:pulls2) {
        //         std::cout << p.prob << " " << int(p.card) << std::endl;
        //     }
        // }
        std::vector<Rational> EVs;
        for(auto pull : pulls) {
            if(pull.card == 100) {
                EVs.emplace_back(pull.prob);
                continue;
            }
            cards.cards[pull.card] -= 1;
            dealer_hand.push_back(pull.card);
            auto [dealer_hand_value,is_soft] = hand_value(dealer_hand);

            if (dealer_hand_value == 17 and is_soft) {
                EVs.emplace_back(pull.prob * self(cards, dealer_hand, value));
            } else if(dealer_hand_value >= 17 and dealer_hand_value <= 21) {
                if(dealer_hand_value > value) {
                    EVs.emplace_back(-pull.prob);
                } else if(dealer_hand_value == value) {
                    // apparently this is a loss?
                    EVs.emplace_back(-pull.prob);
                    // i used to do something normal
                    //EVs.emplace_back(0,1, true);
                } else {
                    EVs.emplace_back(pull.prob);
                }
            } else if(dealer_hand_value > 21) {
                EVs.emplace_back(pull.prob);
            } else {
                EVs.emplace_back(pull.prob * self(cards, dealer_hand, value));
            }
            cards.cards[pull.card] += 1;
            dealer_hand.resize(dealer_hand.size()-1);
        }
        return std::accumulate(EVs.begin(), EVs.end(), Rational(0,1,true));
    };

    auto dealer_hand = std::vector{dealer_card};
    auto ev = recurse(cards, dealer_hand, value);
    return ev;
}

inline static std::pair<Rational, action> expecti_max(std::vector<uint8_t> &hand, uint8_t dealer_card, deck cards) {
    const auto [current_hand_value, is_soft] = hand_value(hand);
    Rational stand_payoff = dealer_rollout(cards, dealer_card, current_hand_value);
    // Rational stand_payoff2 = dealer_rollout<pull_random2>(cards, dealer_card, current_hand_value);
    stand_payoff.reduce();
    // stand_payoff2.reduce();
    // if(stand_payoff != stand_payoff2)
    //     throw std::runtime_error("payoff1 wasnt the same for payoff2, wtf");
    // apparently in this version if you have a natural blackjack you get paid no matter what, weird
    if(hand.size() == 2) {
        if(hand[0] == 0 and hand[1] == 9)
            return {Rational(1,1,true), action::stand};
    }

    // hit action
    Rational hit_payoff(0,1, true);
    auto pulls = pull_random(cards, current_hand_value);
    for(auto pull : pulls) {
        cards.cards[pull.card] -= 1;
        hand.push_back(pull.card);
        auto [h_hand_value, h_is_soft] = hand_value(hand);
        if(h_hand_value > 21) {
            hit_payoff += -pull.prob;
        } else {
            hit_payoff += pull.prob * expecti_max(hand, dealer_card, cards).first;
        }
        
        hand.resize(hand.size()-1);
        cards.cards[pull.card] += 1;
    }

    // double down action
    Rational double_down_payoff(-100,1, true);
    if(hand.size() == 2) {
        double_down_payoff = Rational(0,1, true);
        for(auto pull : pulls) {
            cards.cards[pull.card] -= 1;
            hand.push_back(pull.card);
            auto [dd_hand_value, dd_is_soft] = hand_value(hand);
            if(dd_hand_value > 21) {
                double_down_payoff -= pull.prob;
            } else {
                double_down_payoff += pull.prob * dealer_rollout(cards, dealer_card, dd_hand_value);
            }
            hand.resize(hand.size() - 1);
            cards.cards[pull.card] += 1;
        }
        double_down_payoff *= Rational(2,1, true);
    }

    // split if possible
    // if(hand.size() == 2 and hand[0] == hand[1]) {
    //     std::vector<uint8_t> left_hand  = {hand[0]};
    //     std::vector<uint8_t> right_hand = {hand[1]};
    //     Rational payoff1 = expecti_max(left_hand, dealer_card, cards);
    //     Rational payoff2 = expecti_max(right_hand, dealer_card, cards);
    // }
    stand_payoff.reduce();
    hit_payoff.reduce();
    double_down_payoff.reduce();
    constexpr std::array actions = {action::stand, action::hit, action::double_down};
    const std::array payoffs = {stand_payoff,hit_payoff,double_down_payoff};
    const auto payoff_ptr = std::ranges::min_element(payoffs, std::ranges::greater{});
    const auto payoff_index = std::ranges::distance(payoffs.begin(), payoff_ptr);

    // std::cout << stand_payoff << " " << hit_payoff << " " << double_down_payoff << std::endl;

    return std::make_pair(payoffs[payoff_index], actions[payoff_index]);
}

void blackjack_solver() try {
    std::vector<std::vector<action>> global_actions;
    std::vector<std::vector<Rational>> global_EVs;
    std::vector<std::vector<Rational>> global_probs;
    std::vector<std::vector<std::array<uint8_t,3>>> global_vcards;

    deck global_cards(deck_size);
    const auto hand0_pulls = pull_random(global_cards, 0);

    global_EVs.resize(hand0_pulls.size());
    global_probs.resize(hand0_pulls.size());
    global_vcards.resize(hand0_pulls.size());
    global_actions.resize(hand0_pulls.size());
    
    std::vector<std::size_t> idicies;
    for(auto i : std::views::iota(0uz, hand0_pulls.size())) {
        idicies.push_back(i);
    }
    std::vector<std::jthread> workers;
    std::cout << "computing..." << std::endl;
    for(size_t i :idicies) {
        workers.push_back(std::jthread([&](size_t i) {
            deck cards(deck_size);
            std::vector<Rational> EVs;
            std::vector<action> actions;
            std::vector<Rational> probs;
            std::vector<std::array<uint8_t,3>> vcards;
            const pull& pull0 = hand0_pulls[i];
            cards.cards[pull0.card] -= 1;  
            const auto hand1_pulls = pull_random(cards, 0);

            for(const auto& pull1 : hand1_pulls) {
                cards.cards[pull1.card] -= 1;
                const auto dealer_pulls = pull_random(cards, 0);
                for(const auto& dealer_pull : dealer_pulls) {
                    cards.cards[dealer_pull.card] -= 1;
                    auto hand = std::vector<uint8_t>{pull0.card, pull1.card};
                    
                    const auto ev = expecti_max(hand, dealer_pull.card, cards);
                    EVs.push_back(ev.first);
                    actions.push_back(ev.second);
                    probs.push_back(pull0.prob * pull1.prob * dealer_pull.prob);
                    vcards.push_back({pull0.card, pull1.card, dealer_pull.card});

                    
                    cards.cards[dealer_pull.card] += 1;
                }
                cards.cards[pull1.card] += 1;
            }
            cards.cards[pull0.card] += 1;
            global_EVs[i] = std::move(EVs);
            global_probs[i] = std::move(probs);
            global_vcards[i] = vcards;
            global_actions[i] = actions;

            std::cout << "finished " << i << std::endl;
        },i));
    }
    for(auto& worker:workers) 
        worker.join();
    std::ofstream out("8deck.txt");
    for(const auto&[evs, probs,vcards, actions] : std::ranges::views::zip(global_EVs, global_probs,global_vcards, global_actions)) {
        for(const auto&[ev, prob,cards, action] : std::ranges::views::zip(evs, probs,vcards, actions)) {
            ev.reduce();
            out << int(cards[0]) << " " << int(cards[1]) << " " << int(cards[2]) << " " << " " << action_to_str(action) << " " << ev << " " << prob << std::endl;
        }
    }
    return;
} catch(std::exception&err) {
    std::cout << err.what() << std::endl;
    return;
}

void blackjack_hand_solve() {
    std::cout << "how many cards do you have?" << std::endl;
    int num_our_cards;
    std::cin >> num_our_cards;

    std::cout << "how many other cards are there?" << std::endl;
    int num_other_cards;
    std::cin >> num_other_cards;

    std::cout << "output what cards you have in the format: c c c ..." << std::endl;
    std::cout << "options: {a,2,3,4,5,6,7,8,9,0} where 0 is for ten" << std::endl;

    char dealer_card;

    std::vector<char> our_cards;
    for(int i = 0; i < num_our_cards; ++i) {
        char card;
        std::cin >> card; std::cin.ignore();
        our_cards.push_back(card);
    }
    std::cout << "output what other cards are on the table in the format: c c c ..." << std::endl;
    std::vector<char> other_cards;
    for(int i = 0; i < num_other_cards; ++i) {
        char card;
        std::cin >> card; std::cin.ignore();
        other_cards.push_back(card);
    }

    std::cout << "what is the dealer card?" << std::endl;
    std::cin >> dealer_card; std::cin.ignore();
    bool valid = true;
    for(auto card : our_cards) {
        valid &= is_valid_card(card);
    }
    for(auto card : other_cards) {
        valid &= is_valid_card(card);
    }
    if(valid and not is_valid_card(dealer_card)) {
        std::cout << "your cards are not valid!" << std::endl;
        return;
    }
    
    deck cards(deck_size);
    auto hand = std::vector<uint8_t>{};

    for(auto card : our_cards) {
        auto index = card_to_index(card);
        cards.cards[index] -= 1;
        hand.push_back(index);
    }
    for(auto card : other_cards) {
        auto index = card_to_index(card);
        cards.cards[index] -= 1;
    }

    auto dealeri = card_to_index(dealer_card);

    cards.cards[dealeri] -= 1;

    // auto ev = dealer_rollout(cards, dealeri, hand_value(hand));
    // std::cout << ev << std::endl;
    
    auto ev = expecti_max(hand, dealeri, cards);
    ev.first.reduce();
    std::cout << action_to_str(ev.second) << " " << ev.first << " " << ev.first.toDouble() <<  " %" << std::endl;
    
    return;
}

struct full_deck {
    full_deck() {
        for(auto& el : deck)
            el.fill(1);
    }
    std::array<std::array<uint8_t, 13>, 4> deck;
    struct index {
        uint8_t suit:4;
        uint8_t rank:4;
        constexpr bool operator==(const index&other)const {
            return suit == other.suit and rank == other.rank;
        }
    };
    constexpr uint8_t& operator[](index i) {
        return deck.at(i.suit).at(i.rank);
    }
    constexpr uint8_t operator[](index i) const {
        return deck.at(i.suit).at(i.rank);
    }
    constexpr inline auto indices() const {
        std::array<index, 13*4> idxs;
        uint8_t i = 0;
        for(uint8_t s = 0; s < 4; ++s) {
            for(uint8_t r = 0; r < 13; ++r) {
                idxs[i] = index{.suit=s, .rank=r};
                i++;
            }
        }
        return idxs;
    }

    struct pull {
        static_vector<full_deck::index, 5> cards;
    };
    constexpr inline std::vector<pull> pull_random(int cards_to_pull) const {
        std::vector<full_deck::index> available;
        auto choose = [](std::uint64_t n, std::uint64_t k)-> std::uint64_t {
            if (k > n) 
                return 0;
                if(n==47 and k == 1)
                    return 47;
                if(n==47 and k == 2)
                    return 1'081;
                if(n==47 and k == 3)
                    return 16'215;
                if(n==47 and k == 4)
                    return 178'365;
                if(n==47 and k == 5)
                    return 2'598'960;

            if (k > n - k) k = n - k;

            std::uint64_t result = 1;

            for (std::uint64_t i = 1; i <= k; ++i) {
                result = (result * (n - k + i)) / i;
            }

            return result;
        };

        // Flatten deck into a list of actual cards present
        for (uint8_t suit = 0; suit < n_suits; ++suit) {
            for (uint8_t rank = 0; rank < n_ranks; ++rank) {
                for (uint8_t count = 0; count < deck[suit][rank]; ++count) {
                    available.push_back({suit, rank});
                }
            }
        }

        const std::size_t total_cards = available.size();

        if (cards_to_pull > total_cards) {
            return {};
        }
        const std::uint64_t total_combinations =
            choose(total_cards, cards_to_pull);

        std::vector<pull> result;
        result.reserve(total_combinations);
        std::vector<full_deck::index> current;
        current.reserve(5);
        
        auto recurse =
            [&](auto&& self,
                std::size_t start,
                std::size_t remaining) -> void {

            if (remaining == 0) {
                static_vector<full_deck::index, 5> static_current;
                for(auto&c : current) {
                    static_current.emplace_back(c);
                }

                result.emplace_back(pull{
                    static_current
                });
                return;
            }

            for (std::size_t i = start; i <= available.size() - remaining; ++i) {

                current.push_back(available[i]);

                self(self, i + 1, remaining - 1);

                current.pop_back();
            }
        };

        recurse(recurse, 0, cards_to_pull);

        return result;
    }
};

using hand_t = static_vector<full_deck::index, 5>;
enum class PokerHand { HighCard, Pair, TwoPair, ThreeOfAKind, Straight, Flush, FullHouse, FourOfAKind, StraightFlush, RoyalFlush };


inline PokerHand evaluate_poker_hand_2(const hand_t& hand) {
    if (hand.size() != 5) return PokerHand::HighCard;

    uint8_t rank_counts[n_ranks]{}; 
    uint8_t suit_counts[n_suits]{};
    std::bitset<13> rank_mask{};
    std::bitset<4> suit_mask{};

    for (const auto& card : hand) {
        rank_mask[card.rank] = true;
        suit_mask[card.suit] = true;
        rank_counts[card.rank]++;
        suit_counts[card.suit]++;
    }

    bool is_flush = suit_mask.count() == 1;
    bool is_straight = (rank_mask.to_ulong() >> std::countr_zero(rank_mask.to_ulong()) == 0b11111) | (rank_mask.to_ulong() == 0b1111000000001);

    if (is_straight && is_flush) {
        return (rank_counts[0] && rank_counts[12]) ? PokerHand::RoyalFlush : PokerHand::StraightFlush;
    }

    int8_t pairs = 0;
    bool three_of_a_kind = false;
    bool four_of_a_kind = false;

    for (std::size_t i = 0; i < n_ranks; ++i) {
        if (rank_counts[i] == 2) pairs++;
        else if (rank_counts[i] == 3) three_of_a_kind = true;
        else if (rank_counts[i] == 4) four_of_a_kind = true;
    }

    if (four_of_a_kind) return PokerHand::FourOfAKind;
    if (three_of_a_kind && pairs == 1) return PokerHand::FullHouse;
    if (is_flush) return PokerHand::Flush;
    if (is_straight) return PokerHand::Straight;
    if (three_of_a_kind) return PokerHand::ThreeOfAKind;
    if (pairs == 2) return PokerHand::TwoPair;
    if (pairs == 1) return PokerHand::Pair;

    return PokerHand::HighCard;
}

inline PokerHand evaluate_poker_hand_1(hand_t& hand) {
    if (hand.size() < 5) return PokerHand::HighCard;

    // Rank constants based on Ace-low (Ace = 0, 2 = 1, ..., 10 = 9, Jack = 10, Queen = 11, King = 12)
    constexpr int ACE_RANK   = 0;
    constexpr int NINE_RANK  = 9;
    constexpr int JACK_RANK  = 10;
    constexpr int KING_RANK  = 12;

    std::ranges::sort(hand, [](const full_deck::index& a, const full_deck::index& b) {
        return std::tie(a.rank, a.suit) < std::tie(b.rank, b.suit);
    });

    bool is_flush = true;
    for (size_t i = 1; i < 5; ++i) {
        if (hand[i].suit != hand[0].suit) {
            is_flush = false;
            break;
        }
    }

    bool is_straight = false;
    if (hand[4].rank - hand[0].rank == 4 && 
        hand[1].rank != hand[0].rank && hand[2].rank != hand[1].rank && 
        hand[3].rank != hand[2].rank) {
        is_straight = true;
    }
    else if (hand[0].rank == ACE_RANK  && hand[1].rank == NINE_RANK && 
             hand[2].rank == JACK_RANK && hand[3].rank == 11        && hand[4].rank == KING_RANK) {
        is_straight = true;
    }

    if (is_straight && is_flush) {
        return (hand[4].rank == KING_RANK && hand[0].rank == ACE_RANK) ? PokerHand::RoyalFlush : PokerHand::StraightFlush;
    }

    // 4. Check matching card patterns using sorted positions
    // Four of a kind (AAAAB or BAAAA)
    if ((hand[0].rank == hand[3].rank) || (hand[1].rank == hand[4].rank)) {
        return PokerHand::FourOfAKind;
    }
    
    // Full House (AAABB or BBBAA)
    if ((hand[0].rank == hand[2].rank && hand[3].rank == hand[4].rank) ||
        (hand[0].rank == hand[1].rank && hand[2].rank == hand[4].rank)) {
        return PokerHand::FullHouse;
    }

    if (is_flush) return PokerHand::Flush;
    if (is_straight) return PokerHand::Straight;

    // Three of a kind (AAABC, bAAAc, bcAAA)
    if ((hand[0].rank == hand[2].rank) || (hand[1].rank == hand[3].rank) || (hand[2].rank == hand[4].rank)) {
        return PokerHand::ThreeOfAKind;
    }

    // Track pairs safely within bounds of the 5-card static_vector
    int pair_count = 0;
    bool has_jack_or_better_pair = false;
    
    for (size_t i = 0; i < 4; ++i) {
        if (hand[i].rank == hand[i+1].rank) {
            // Jacks or higher (J=10, Q=11, K=12). 
            // Note: If Ace (0) counts as "Jacks or Better" in your rules, add `|| hand[i].rank == ACE_RANK`
            if (hand[i].rank >= JACK_RANK || hand[i].rank == ACE_RANK) { 
                has_jack_or_better_pair = true;
            }

            pair_count++;
            i++; // Skip next card to avoid double counting triplets/quads incorrectly
        }
    }

    if (pair_count == 2) return PokerHand::TwoPair;
    if (pair_count == 1 && has_jack_or_better_pair) return PokerHand::Pair;

    return PokerHand::HighCard;
}

inline long long video_poker_hand_to_score(PokerHand poker_hand) {
    long long score{};
    switch (poker_hand) {
        case PokerHand::HighCard:
            score = -1;
            break;
        case PokerHand::Pair:
            score = 0;
            break;
        case PokerHand::TwoPair:
            score = 1;
            break;
        case PokerHand::ThreeOfAKind:
            score = 2;
            break;
        case PokerHand::Straight:
            score = 3;
            break;
        case PokerHand::Flush:
            score = 4;
            break;
        case PokerHand::FullHouse:
            score = 7;
            break;
        case PokerHand::FourOfAKind:
            score = 24;
            break;
        case PokerHand::StraightFlush:
            score = 39;
            break;
        case PokerHand::RoyalFlush:
            score = 249;
            break;
        default:
            throw std::runtime_error("s");
    }
    return score;
}

inline long long video_poker_payout(const hand_t &hand) {
    long long score{};
    if(hand.size() == 5) {
        auto copy{hand};
        PokerHand hand_result = evaluate_poker_hand_2(copy);
        score = video_poker_hand_to_score(hand_result);
    } else {
        throw std::runtime_error("the thing was wrong");
    }
    return score;
}

inline Rational video_poker_pulls(hand_t &hand, full_deck &cards) {
    long long acc_payoffs{}; 
    if(hand.size() != 5) {
        auto prev_size = hand.size();
        auto pulls = cards.pull_random(5-prev_size);
        thread_local static std::vector<HandBatch> batches;
        batches.clear();
        HandBatch batch;
        size_t hands{};
        for(size_t i{}; i < hand.size(); ++i) {
            for(size_t o{}; o < 8; ++o) {
                batch.ranks[i][o] = (PokerRank)((size_t)1 << (hand[i].rank*4));
                batch.suits[i][o] = (PokerSuit)(1 << hand[i].suit);
            }
        }
        auto pull_size = pulls[0].cards.size();
        for(const auto&pull: pulls | std::views::chunk(8)) {
            for(size_t pull_i{}; pull_i < pull_size; ++pull_i) {
                for(size_t hand_i{}; hand_i < pull.size(); ++hand_i) {
                    batch.ranks[pull_i + prev_size][hand_i] = PokerRank((size_t)1 << (pull[hand_i].cards[pull_i].rank*4));
                    batch.suits[pull_i + prev_size][hand_i] = PokerSuit(1 << (pull[hand_i].cards[pull_i].suit));
                }
            }
            batches.push_back(batch);
            hands+=pull.size();
        }
        acc_payoffs += evaluate_batches(
            hands,
            batches.data()
        );
        return Rational(acc_payoffs,pulls.size(),true);
    } else {
        return Rational(video_poker_payout(hand), 1, true);
    }
}

inline auto video_poker_best_response(hand_t&hand, full_deck cards) {
    std::bitset<5> best_discard_set{};
    Rational best_ev;
    for(uint8_t decision_i = 0; decision_i <= 0b11111; ++decision_i) {
        std::bitset<5> discard_set{decision_i};
        // std::cout << discard_set << std::endl;
        
        auto copy{hand};
        size_t num_discarded = 0;

        for(int j = 4; j >= 0; --j) {
            if(discard_set[4-j]) {
                std::swap(copy[j], copy[copy.size()-1-num_discarded]);
                num_discarded++;
            }
        }
        for(size_t i = 0; i < num_discarded; ++i)
            copy.pop_back();

        auto sub_ev = video_poker_pulls(copy, cards);
        // std::cout << discard_set << " " << sub_ev << std::endl;
        if(decision_i == 0) {
            best_ev = sub_ev;
            // std::cout << best_discard_set << " " << best_ev << std::endl;
        } else if (sub_ev > best_ev) {
            best_discard_set = discard_set;
            best_ev = sub_ev;
            // std::cout << best_discard_set << " " << best_ev << std::endl;
        }
    }
    return std::make_pair(best_ev, best_discard_set);
}

inline void video_poker_hand_solver() {
    std::cout << "whats your hand, please use this format: ah 2s 2p 3c 4s" << std::endl;
    
    std::string c1, c2, c3, c4, c5;
    std::cin >> c1 >> c2 >> c3 >> c4 >> c5;
    char h1_rank;
    char h1_suit;
    char h2_rank;
    char h2_suit;
    char h3_rank;
    char h3_suit;
    char h4_rank;
    char h4_suit;
    char h5_rank;
    char h5_suit;
    h1_rank = c1[0];
    h1_suit = c1[1];

    h2_rank = c2[0];
    h2_suit = c2[1];

    h3_rank = c3[0];
    h3_suit = c3[1];

    h4_rank = c4[0];
    h4_suit = c4[1];

    h5_rank = c5[0];
    h5_suit = c5[1];

    hand_t hand;
    hand.emplace_back(full_deck::index{
        .suit = (uint8_t)suit_to_index(h1_suit), 
        .rank=(uint8_t)card_to_index(h1_rank)
    });
    hand.emplace_back(full_deck::index{
        .suit = (uint8_t)suit_to_index(h2_suit), 
        .rank=(uint8_t)card_to_index(h2_rank)
    });
    hand.emplace_back(full_deck::index{
        .suit = (uint8_t)suit_to_index(h3_suit), 
        .rank=(uint8_t)card_to_index(h3_rank)
    });
    hand.emplace_back(full_deck::index{
        .suit = (uint8_t)suit_to_index(h4_suit), 
        .rank=(uint8_t)card_to_index(h4_rank)
    });
    hand.emplace_back(full_deck::index{
        .suit = (uint8_t)suit_to_index(h5_suit), 
        .rank=(uint8_t)card_to_index(h5_rank)
    });
    // std::cout << (int)hand[0].suit << "," << (int)hand[0].rank << " ";
    // std::cout << (int)hand[1].suit << "," << (int)hand[1].rank << " ";
    // std::cout << (int)hand[2].suit << "," << (int)hand[2].rank << " ";
    // std::cout << (int)hand[3].suit << "," << (int)hand[3].rank << " ";
    // std::cout << (int)hand[4].suit << "," << (int)hand[4].rank << std::endl;
    full_deck cards;

    for(auto&card:hand)
        cards[card] -= 1;


    // gemini gave me this prob for any given hand (orderless)
    std::cout << "started calc'ing, short for calculator" << std::endl;
    auto [best_ev, best_discard_set] = video_poker_best_response(hand, cards);

    std::cout << "best action: " << best_discard_set << "\tEV: " << best_ev << std::endl;
}

inline void video_poker_solver() {
    Rational total_ev;
    
    for(size_t i = 0; i < n_ranks*n_suits; ++i) {
        for(size_t ii = i + 1; ii < n_ranks*n_suits; ++ii) {
            for(size_t iii = ii + 1; iii < n_ranks*n_suits; ++iii) {
                for(size_t iv = iii + 1; iv < n_ranks*n_suits; ++iv) {
                    for(size_t v = iv + 1; v < n_ranks*n_suits; ++v) {
                        auto before = std::chrono::system_clock::now();
                        hand_t hand;
                        hand.emplace_back(full_deck::index{     .suit=(uint8_t)(i/n_ranks),.rank=(uint8_t)(i%n_ranks)    }); 
                        hand.emplace_back(full_deck::index{    .suit=(uint8_t)(ii/n_ranks),.rank=(uint8_t)(ii%n_ranks)   }); 
                        hand.emplace_back(full_deck::index{   .suit=(uint8_t)(iii/n_ranks),.rank=(uint8_t)(iii%n_ranks)  }); 
                        hand.emplace_back(full_deck::index{    .suit=(uint8_t)(iv/n_ranks),.rank=(uint8_t)(iv%n_ranks)   }); 
                        hand.emplace_back(full_deck::index{     .suit=(uint8_t)(v/n_ranks),.rank=(uint8_t)(v%n_ranks)    });
                        full_deck cards;

                        for(auto&card:hand) {
                            cards[card] -= 1;
                        }
                        auto [best_ev, best_discard_set] = video_poker_best_response(hand, cards);
                        
                        best_ev.reduce();
                        
                        auto after = std::chrono::system_clock::now();
                        best_ev.reduce();
                        std::cout << best_discard_set << " " << best_ev << " time taken: " << std::chrono::duration<double, std::milli>(after - before).count() << std::endl;
                        best_ev.m_denominator *= 2'598'960;
                        total_ev += best_ev;
                    }
                    std::cout << "3" << std::endl;
                }
                std::cout << "2" << std::endl;
            }
            std::cout << "1" << std::endl;
        }
        std::cout << "0" << std::endl;
    }
    total_ev.reduce();
    std::cout << "yay" << std::endl;
    std::cout << total_ev << std::endl;
}

inline void video_poker_solver_parallel() {
    Rational total_ev;
    using payload_t = std::pair<std::array<size_t, 8>,Rational>;
    // extra size_t's for getting rid of false sharing im a genius
    std::vector<payload_t> work;
    for(size_t i = 0; i < n_ranks*n_suits; ++i) {
        for(size_t ii = i + 1; ii < n_ranks*n_suits; ++ii) {
            for(size_t iii = ii + 1; iii < n_ranks*n_suits; ++iii) {
                for(size_t iv = iii + 1; iv < n_ranks*n_suits; ++iv) {
                    for(size_t v = iv + 1; v < n_ranks*n_suits; ++v) {
                        work.push_back({{i,ii,iii,iv,v,0,0,0}, Rational(0,1,true)});
                    }
                }
            }
        }
    }

    auto fn = []( payload_t &Is_Rational) static {
        auto &[Is, EV] = Is_Rational;
        hand_t hand;
        hand.emplace_back(full_deck::index{.suit=(uint8_t)(Is[0]/n_ranks),.rank=(uint8_t)(Is[0]%n_ranks)}); 
        hand.emplace_back(full_deck::index{.suit=(uint8_t)(Is[1]/n_ranks),.rank=(uint8_t)(Is[1]%n_ranks)}); 
        hand.emplace_back(full_deck::index{.suit=(uint8_t)(Is[2]/n_ranks),.rank=(uint8_t)(Is[2]%n_ranks)}); 
        hand.emplace_back(full_deck::index{.suit=(uint8_t)(Is[3]/n_ranks),.rank=(uint8_t)(Is[3]%n_ranks)}); 
        hand.emplace_back(full_deck::index{.suit=(uint8_t)(Is[4]/n_ranks),.rank=(uint8_t)(Is[4]%n_ranks)});

        full_deck cards;

        for(auto&card:hand)
            cards[card] -= 1;



        auto [best_ev, best_discard_set] = video_poker_best_response(hand, cards);
        
        best_ev.m_denominator *= 2'598'960;
        EV = best_ev;
    };

    std::vector<std::jthread> threads;
    size_t n_threads = std::thread::hardware_concurrency();
    for(size_t i = 0; i < n_threads; ++i) {
        auto payload_step = work.size()/n_threads;
        auto payload_size = payload_step;

        if(i == n_threads - 1)
            payload_size = work.size() - i*payload_step;

        std::span<payload_t> payload(work.data()+i*(payload_step), payload_size);
        threads.push_back(std::jthread([payload, fn]() {
            for(auto& el:payload){
                fn(el);
            }
        }));
    }
    for(size_t i = 0; i < n_threads; ++i) {
        threads[i].join();
    }
    std::ofstream output_file("finished_data");
    for(auto& el : work) {
        output_file << el.second << std::endl;
    }
}

int main() {
    video_poker_solver_parallel();
    // video_poker_solver();
    // video_poker_hand_solver();
}