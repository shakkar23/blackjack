#include "deck.hpp"

#include <iostream>
#include <iomanip>
#include <algorithm>
#include <ranges>
#include <fstream>
#include <format>
#include <execution>
#include <print>
#include <thread>

constexpr int deck_size = 8;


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
    }
    throw std::runtime_error("bad card index");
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

int main() try {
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
    return 0;
} catch(std::exception&err) {
    std::cout << err.what() << std::endl;
    return 0;
}

int mains() {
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
        return 1;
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
    
    return 0;
}
int maintest() {
    auto cards = deck({4,4,3,4,4,4,4,4,4,14});
    std::vector<uint8_t> hand = {9, 9};
    auto [hv,is] = hand_value(hand);
    Rational stand_payoff = dealer_rollout(cards, 2, hv);
    Rational stand_payoff2 = dealer_rollout<pull_random2>(cards, 2, hv);
    stand_payoff.reduce();
    stand_payoff2.reduce();
    if(stand_payoff != stand_payoff2)
        throw std::runtime_error("payoff1 wasnt the same for payoff2, wtf");
    return 0;
}