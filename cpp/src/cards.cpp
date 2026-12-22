#include "cards.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <bit>
#include <cstdint>

namespace {
constexpr std::array<char, 13> kRanks{{'2', '3', '4', '5', '6', '7', '8', '9', 'T', 'J', 'Q', 'K', 'A'}};
constexpr std::array<char, 4> kSuits{{'c', 'd', 'h', 's'}};

// Value (2..14) of the highest rank in a non-empty mask.
inline int top(std::uint32_t m) { return std::bit_width(m) + 1; }

// Mask without its highest bit (mask must be non-empty).
inline std::uint32_t drop_top(std::uint32_t m) { return m ^ std::bit_floor(m); }

// High card of the best straight in the mask, or 0 if there is none.
inline int straight_high(std::uint32_t m) {
    std::uint32_t w = (m << 1) | (m >> 12);   // bit 0 = ace playing low
    w &= w >> 1;                              // runs of 2
    w &= w >> 2;                              // runs of 4
    w &= (m << 1 | m >> 12) >> 4;             // runs of 5
    return w ? std::bit_width(w) + 4 : 0;
}

}

int card_id(const std::string &card) {
    if (card.size() != 2) {
        throw std::invalid_argument("Card must be 2 chars like As");
    }
    return card_id(card[0], card[1]);
}

int card_id(char rank, char suit) {
    auto rank_it = std::find(kRanks.begin(), kRanks.end(), rank);
    auto suit_it = std::find(kSuits.begin(), kSuits.end(), suit);
    if (rank_it == kRanks.end() || suit_it == kSuits.end()) {
        throw std::invalid_argument("Invalid card rank/suit");
    }
    int r = static_cast<int>(rank_it - kRanks.begin());
    int s = static_cast<int>(suit_it - kSuits.begin());
    return s * 13 + r;
}

std::string card_str(int card) {
    int rank = card % 13;
    int suit = card / 13;
    std::string out;
    out.push_back(kRanks[static_cast<std::size_t>(rank)]);
    out.push_back(kSuits[static_cast<std::size_t>(suit)]);
    return out;
}

std::array<int, 2> parse_hand(const std::string &hand) {
    if (hand.size() != 4) {
        throw std::invalid_argument("Hand must be 4 chars like AsKd");
    }
    int c1 = card_id(hand.substr(0, 2));
    int c2 = card_id(hand.substr(2, 2));
    if (c1 == c2) {
        throw std::invalid_argument("Hand has duplicate card");
    }
    if (c1 < c2) {
        return {c1, c2};
    }
    return {c2, c1};
}

std::vector<int> parse_board(const std::string &board) {
    if (board.size() % 2 != 0) {
        throw std::invalid_argument("Board string must have even length");
    }
    std::vector<int> cards;
    cards.reserve(board.size() / 2);
    for (std::size_t i = 0; i < board.size(); i += 2) {
        cards.push_back(card_id(board.substr(i, 2)));
    }
    return cards;
}

Strength evaluate_7(const std::array<int, 7> &cards) {
    std::uint32_t suits[4] = {};
    std::uint32_t m1 = 0, m2 = 0, m3 = 0, m4 = 0;  // ranks seen >= 1, 2, 3, 4 times

    for (int card : cards) {
        const std::uint32_t bit = 1u << (card % 13);
        suits[card / 13] |= bit;
        m4 |= m3 & bit;
        m3 |= m2 & bit;
        m2 |= m1 & bit;
        m1 |= bit;
    }

    // With 7 cards, a flush rules out quads and full houses, so we can return early.
    for (std::uint32_t s : suits) {
        if (std::popcount(s) < 5) continue;
        if (int high = straight_high(s)) return {8, high, 0, 0, 0, 0};
        Strength r{5};
        for (int i = 1; i <= 5; ++i, s = drop_top(s)) r[i] = top(s);
        return r;
    }

    if (m4) return {7, top(m4), top(m1 & ~m4), 0, 0, 0};

    if (m3) {
        const std::uint32_t pairs = m2 & ~std::bit_floor(m3);  // includes a 2nd trips
        if (pairs) return {6, top(m3), top(pairs), 0, 0, 0};
    }

    if (int high = straight_high(m1)) return {4, high, 0, 0, 0, 0};

    if (m3) {
        std::uint32_t k = m1 & ~m3;
        return {3, top(m3), top(k), top(drop_top(k)), 0, 0};
    }

    if (std::popcount(m2) >= 2) {
        const std::uint32_t rest = drop_top(m2);
        const std::uint32_t k = m1 & ~(std::bit_floor(m2) | std::bit_floor(rest));
        return {2, top(m2), top(rest), top(k), 0, 0};
    }

    if (m2) {
        std::uint32_t k = m1 & ~m2;
        const int a = top(k); k = drop_top(k);
        const int b = top(k); k = drop_top(k);
        return {1, top(m2), a, b, top(k), 0};
    }

    Strength r{0};
    for (int i = 1; i <= 5; ++i, m1 = drop_top(m1)) r[i] = top(m1);
    return r;
}
