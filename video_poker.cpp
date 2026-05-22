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


int main() {
    deck d(1);
}