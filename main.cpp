#include "deck.hpp"

#include <iostream>
#include <iomanip>
#include <algorithm>
#include <ranges>
#include <fstream>
#include <format>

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

inline static int card_value(uint8_t card) {
    return card+1;
}

inline static int hand_value(const std::vector<uint8_t>&hand) {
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
    if (num_aces == 0) return total;

    auto highAceTotal = total + 11 + num_aces - 1;
    auto lowAceTotal = total + num_aces;

    if (highAceTotal > 21) 
        return lowAceTotal;

    return highAceTotal;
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

inline static Rational dealer_rollout(deck cards, uint8_t dealer_card, int value) {
    if(value > 21) 
        return Rational(-1,1);
    
    const auto recurse = [](this auto& self, deck &cards, std::vector<uint8_t> &dealer_hand, int value) -> Rational {
        auto pulls = pull_random(cards);

        std::vector<Rational> EVs;
        for(auto pull : pulls) {
            cards.cards[pull.card] -= 1;
            dealer_hand.push_back(pull.card);
            auto dealer_hand_value = hand_value(dealer_hand);

            if(dealer_hand_value >= 17) {
                if(dealer_hand_value > value and dealer_hand_value <= 21) {
                    EVs.push_back(-pull.prob);
                } else if(dealer_hand_value == value) {
                    EVs.push_back(Rational(0,1));
                } else {
                    EVs.push_back(pull.prob);
                }
            } else {
                auto ev = pull.prob * self(cards, dealer_hand, value);
                EVs.push_back(ev);
            }
            cards.cards[pull.card] += 1;
            dealer_hand.resize(dealer_hand.size()-1);
        }
        return std::accumulate(EVs.begin(), EVs.end(), Rational(0,1));
    };

    auto dealer_hand = std::vector{dealer_card};
    auto ev = recurse(cards, dealer_hand, value);
    return ev;
}

inline static std::pair<Rational, action> expecti_max(std::vector<uint8_t> &hand, uint8_t dealer_card, deck cards) {
    Rational stand_payoff = dealer_rollout(cards, dealer_card, hand_value(hand));
    if(hand.size() == 2) {
        if(hand[0] == 0 and hand[1] == 9)
            stand_payoff = stand_payoff * Rational(3,2);
    }

    // hit action
    Rational hit_payoff(0,1);
    auto pulls = pull_random(cards);
    for(auto pull : pulls) {
        cards.cards[pull.card] -= 1;
        hand.push_back(pull.card);
        
        if(hand_value(hand) > 21) {
            hit_payoff += -pull.prob;
        } else {
            hit_payoff += pull.prob * expecti_max(hand, dealer_card, cards).first;
        }
        
        hand.resize(hand.size()-1);
        cards.cards[pull.card] += 1;
    }

    // double down action
    Rational double_down_payoff(-100,1);
    if(hand.size() == 2){
        double_down_payoff = Rational(0,1);
        for(auto pull : pulls) {
            cards.cards[pull.card] -= 1;
            hand.push_back(pull.card);
            if(hand_value(hand) > 21) {
                double_down_payoff += -pull.prob;
            } else {
                double_down_payoff += pull.prob * dealer_rollout(cards, dealer_card, hand_value(hand));
            }
            hand.resize(hand.size()-1);
            cards.cards[pull.card] += 1;
        }
        double_down_payoff *= Rational(2,1);
    }

    // split if possible
    // if(hand.size() == 2 and hand[0] == hand[1]) {
    //     std::vector<uint8_t> left_hand  = {hand[0]};
    //     std::vector<uint8_t> right_hand = {hand[1]};
    //     Rational payoff1 = expecti_max(left_hand, dealer_card, cards);
    //     Rational payoff2 = expecti_max(right_hand, dealer_card, cards);
    // }

    auto biggest_ev = std::ranges::max({stand_payoff,hit_payoff,double_down_payoff});
    if(biggest_ev == stand_payoff) {
        return std::make_pair(biggest_ev, action::stand);
    } else if(biggest_ev == hit_payoff) {
        return std::make_pair(biggest_ev, action::hit);
    } else 
        return std::make_pair(biggest_ev, action::double_down);
}

int main() {
    // 550 loops
    std::vector<Rational> EVs;
    std::vector<Rational> probs;
    int loop_counter = 0;
    deck cards(1);
    const auto hand0_pulls = pull_random(cards);
    for(const auto& pull0 : hand0_pulls) {
        cards.cards[pull0.card] -= 1;  
        const auto hand1_pulls = pull_random(cards);

        for(const auto& pull1 : hand1_pulls) {
            cards.cards[pull1.card] -= 1;
            const auto dealer_pulls = pull_random(cards);
            for(const auto& dealer_pull : dealer_pulls) {
                cards.cards[dealer_pull.card] -= 1;
                auto hand = std::vector<uint8_t>{pull0.card, pull1.card};
                
                const auto ev = expecti_max(hand, dealer_pull.card, cards);
                EVs.push_back(ev.first);
                probs.push_back(pull0.prob * pull1.prob * dealer_pull.prob);

                std::cout << "finished " << loop_counter << std::endl;
                loop_counter++;
                cards.cards[dealer_pull.card] += 1;
            }
            cards.cards[pull1.card] += 1;
        }
        cards.cards[pull0.card] += 1;  
    }
    std::ofstream out("out.txt");
    for(const auto&[ev, prob] : std::ranges::views::zip(EVs, probs)){
        out << ev << " " << prob << std::endl;
    }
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
    
    deck cards(6);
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

    
    auto ev = expecti_max(hand, dealeri, cards);
    std::cout << action_to_str(ev.second) << " " << ev.first << " %" << std::endl;
    return 0;
}