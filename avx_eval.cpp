#include "avx_eval.hpp"
#include <cstdint>
#include <iostream>
#include <utility>

#include <simde/x86/avx512/add.h>
#include <simde/x86/avx512/and.h>
#include <simde/x86/avx512/andnot.h>
#include <simde/x86/avx512/blend.h>
#include <simde/x86/avx512/cmpeq.h>
#include <simde/x86/avx512/loadu.h>
#include <simde/x86/avx512/lzcnt.h>
#include <simde/x86/avx512/or.h>
#include <simde/x86/avx512/popcnt.h>
#include <simde/x86/avx512/reduce.h>
#include <simde/x86/avx512/set1.h>
#include <simde/x86/avx512/slli.h>
#include <simde/x86/avx512/srlv.h>
#include <simde/x86/avx512/sub.h>

#define PROJECT_NAME "hand_eval_simd"


enum PokerHandAVX : std::uint64_t {
    HIGH_CARD = std::numeric_limits<std::uint64_t>::max(), 
    PAIR = 0, 
    TWO_PAIR = 1, 
    THREE_OF_A_KIND = 2,
    STRAIGHT = 3, 
    FLUSH = 4, 
    FULL_HOUSE = 7, 
    FOUR_OF_A_KIND = 24, 
    STRAIGHT_FLUSH = 39,
    ROYAL_FLUSH = 249
};


// __attribute__((optimize("O3")))
inline __attribute__((always_inline))
simde__m512i evaluate_hands_avx512(
    // mask of which suits have been seen
    const simde__m512i v_suit,
    // mask of which ranks have been seen
    const simde__m512i v_rank,
    // counts of which ranks have been seen (64 bit lane / 3 bit sections [0 - 4 is 3 bits] = 21 possible rank storage)
    const simde__m512i v_counts
) {
    // Constants
    const simde__m512i v_one = simde_mm512_set1_epi64(1);
    const simde__m512i v_two = simde_mm512_set1_epi64(2);
    const simde__m512i v_three = simde_mm512_set1_epi64(3);
    const simde__m512i v_four = simde_mm512_set1_epi64(4);
    const simde__m512i v_mask_0F = simde_mm512_set1_epi64(0b1111); // 1111 is the suit mask for a flush
    const simde__m512i v_31 = simde_mm512_set1_epi64(0x1'1111); // 0x1 1111 is the bit pattern for a regular straight
    const simde__m512i v_broadway = simde_mm512_set1_epi64(0x1'1110'0000'0001); // 0x1 1110 0000 0001 represents a broadway straight
    const simde__m512i v_63 = simde_mm512_set1_epi64(63);

    // --- 1. Flush Check ---
    // If the suit mask only has one bit set, the hand is a flush
    const simde__m512i v_suit_popcnt = simde_mm512_popcnt_epi64(v_suit);
    const simde__mmask8 is_flush = simde_mm512_cmpeq_epi64_mask(v_suit_popcnt, v_one);

    // --- 2. Straight Check ---
    // if (rankbits >> ctz(rankbits)) == 0x11111 = 31 we have a normal straight
    // _mm512_tzcnt_epi64 doesn't exist, so we take advantage of an equivalence
    // tzcnt(x) = popcnt(~x & (x - 1))
    const simde__m512i v_rank_minus_one = simde_mm512_sub_epi64(v_rank, v_one);
    const simde__m512i v_tz_mask = simde_mm512_andnot_si512(v_rank, v_rank_minus_one);
    const simde__m512i v_ctz = simde_mm512_popcnt_epi64(v_tz_mask);
    const simde__m512i v_shifted_ranks = simde_mm512_srlv_epi64(v_rank, v_ctz);

    const simde__mmask8 is_normal_straight = simde_mm512_cmpeq_epi64_mask(v_shifted_ranks, v_31);
    const simde__mmask8 is_broadway_straight = simde_mm512_cmpeq_epi64_mask(v_rank, v_broadway);
    const simde__mmask8 is_straight = is_normal_straight | is_broadway_straight;

    // --- 3. Rank Popcnt & Count Extraction ---
    // we know based on the popcnt of the rank mask the possible hands:
    // - it literally can't be 1 because that's 5oak
    // - if it's 2, that means either 4oak or full house
    // - if it's 3, that means either 3oak or 2pair
    // - if it's 4, that means pair
    // - if it's 5, that means straight or high card
    const simde__m512i v_rank_popcnt = simde_mm512_popcnt_epi64(v_rank);

    // Extract count at CTZ: (counts >> ctz) & 0xF
    // if the popcnt from earlier is:
    // - 2, then we either have a 4/1 split (4oak) or a 3/2 split (full house)
    // - 3, then we either have a 3/1/1 split (3oak) or a 2/2/1 split (2pair)
    // this means the count of the rank at the CTZ uniquely determines the hand for 2 unique ranks
    // for 3 unique ranks, if we see a count of 3 or a count of 2 it is also uniquely determined
    const simde__m512i v_shift_ctz = simde_mm512_popcnt_epi64(v_tz_mask);
    const simde__m512i v_count_ctz = simde_mm512_and_si512(
        simde_mm512_srlv_epi64(v_counts, v_shift_ctz), v_mask_0F
    );

    // Extract count at CLZ: (counts >> (63 - clz)) & 0xF
    // if we see a count of 1 at the CTZ, then we should check the CLZ
    // if we see 1/2 we know it's 2pair, if we see 1/3 we know it's 3oak
    const simde__m512i v_clz = simde_mm512_lzcnt_epi64(v_rank);
    const simde__m512i v_shift_clz = simde_mm512_sub_epi64(v_63, v_clz);
    const simde__m512i v_count_high = simde_mm512_and_si512(
        simde_mm512_srlv_epi64(v_counts, v_shift_clz), v_mask_0F
    );

    // --- 4. Evaluate Combinations ---

    // Popcnt == 2 (4OAK or Full House)
    const simde__mmask8 is_pop2 = simde_mm512_cmpeq_epi64_mask(v_rank_popcnt, v_two);
    const simde__mmask8 is_ctz_1 = simde_mm512_cmpeq_epi64_mask(v_count_ctz, v_one);
    const simde__mmask8 is_ctz_4 = simde_mm512_cmpeq_epi64_mask(v_count_ctz, v_four);
    const simde__mmask8 is_4oak = is_pop2 & (is_ctz_1 | is_ctz_4);
    const simde__mmask8 is_full_house = is_pop2 & ~is_4oak;

    // Popcnt == 3 (3OAK or 2Pair)
    const simde__mmask8 is_pop3 = simde_mm512_cmpeq_epi64_mask(v_rank_popcnt, v_three);
    const simde__mmask8 is_ctz_3 = simde_mm512_cmpeq_epi64_mask(v_count_ctz, v_three);
    const simde__mmask8 is_ctz_2 = simde_mm512_cmpeq_epi64_mask(v_count_ctz, v_two);
    const simde__mmask8 is_high_2 = simde_mm512_cmpeq_epi64_mask(v_count_high, v_two);

    const simde__mmask8 is_pop3_ctz1 = is_pop3 & is_ctz_1;
    const simde__mmask8 is_3oak = (is_pop3 & is_ctz_3) | (is_pop3_ctz1 & ~is_high_2);
    const simde__mmask8 is_2pair = (is_pop3 & is_ctz_2) | (is_pop3_ctz1 & is_high_2);

    // Popcnt == 4 (Pair)
    const simde__mmask8 is_pair = simde_mm512_cmpeq_epi64_mask(v_rank_popcnt, v_four);

    // --- 5. Resolve Final Ranks ---
    // Start with HIGH_CARD baseline, layer masks on top to override.
    // Masks are mutually exclusive among non-straight/flush hands.
    simde__m512i v_result = simde_mm512_set1_epi64(HIGH_CARD);

    v_result = simde_mm512_mask_blend_epi64(is_pair, v_result, simde_mm512_set1_epi64(PAIR));
    v_result = simde_mm512_mask_blend_epi64(is_2pair, v_result, simde_mm512_set1_epi64(TWO_PAIR));
    v_result = simde_mm512_mask_blend_epi64(is_3oak, v_result, simde_mm512_set1_epi64(THREE_OF_A_KIND));
    v_result = simde_mm512_mask_blend_epi64(is_straight, v_result, simde_mm512_set1_epi64(STRAIGHT));
    v_result = simde_mm512_mask_blend_epi64(is_flush, v_result, simde_mm512_set1_epi64(FLUSH));
    v_result = simde_mm512_mask_blend_epi64(is_full_house, v_result, simde_mm512_set1_epi64(FULL_HOUSE));
    v_result = simde_mm512_mask_blend_epi64(is_4oak, v_result, simde_mm512_set1_epi64(FOUR_OF_A_KIND));

    // Straight Flush overwrites standalone straight or flush masks
    v_result = simde_mm512_mask_blend_epi64(is_straight & is_flush, v_result, simde_mm512_set1_epi64(STRAIGHT_FLUSH));

    // Royal Flush overrides Straight Flush
    v_result = simde_mm512_mask_blend_epi64(is_broadway_straight & is_flush, v_result, simde_mm512_set1_epi64(ROYAL_FLUSH));

    return v_result;
}

inline __attribute__((always_inline))
simde__m512i evaluate_batch(
    const HandBatch& batch
    ) {
    simde__m512i v_suit_mask = simde_mm512_setzero_si512();
    simde__m512i v_rank_mask = simde_mm512_setzero_si512();
    simde__m512i v_rank_counts = simde_mm512_setzero_si512();

    for (std::size_t card = 0; card < 5; ++card) {
        const simde__m512i v_ranks = simde_mm512_load_si512(batch.ranks[card].data());
        const simde__m512i v_suits = simde_mm512_load_si512(batch.suits[card].data());

        v_suit_mask = simde_mm512_or_si512(v_suit_mask, v_suits);
        v_rank_mask = simde_mm512_or_si512(v_rank_mask, v_ranks);
        v_rank_counts = simde_mm512_add_epi64(v_rank_counts, v_ranks);
    }

    return evaluate_hands_avx512(v_suit_mask, v_rank_mask, v_rank_counts);
}

std::int64_t evaluate_batches(
    const std::size_t num_hands,
    const HandBatch* batches
) {
    const std::size_t num_batches = num_hands / 8;
    const std::size_t num_remainder = num_hands % 8;

    simde__m512i total_score = simde_mm512_setzero_si512();
    for(std::size_t i = 0; i < num_batches; i++) {
        const simde__m512i batch_score = evaluate_batch(batches[i]);
        total_score = simde_mm512_add_epi64(total_score, batch_score);
    }

    if (num_remainder > 0) {
        const simde__m512i batch_score = evaluate_batch(batches[num_batches]);

        // Create a bitmask for the valid hands (e.g., a remainder of 3 creates 0b00000111)
        const simde__mmask8 valid_mask = (1 << num_remainder) - 1;
        total_score = simde_mm512_mask_add_epi64(total_score, valid_mask, total_score, batch_score);
    }

    return simde_mm512_reduce_add_epi64(total_score);
}
