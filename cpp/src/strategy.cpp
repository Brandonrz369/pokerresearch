#include "poker_overlay/strategy.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <unordered_map>

namespace poker {
namespace {

const std::string k_card_ranks = "23456789TJQKA";

std::string card_rank(const std::string &card) {
    if (card.empty()) {
        return "";
    }
    return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(card[0]))));
}

bool is_suited(const std::string &a, const std::string &b) {
    return a.size() > 1 && b.size() > 1 && std::tolower(static_cast<unsigned char>(a[1])) == std::tolower(static_cast<unsigned char>(b[1]));
}

std::string hand_key(const std::string &a, const std::string &b) {
    std::array<std::string, 2> ranks = {card_rank(a), card_rank(b)};
    std::sort(ranks.begin(), ranks.end(), [](const std::string &left, const std::string &right) {
        auto left_pos = k_card_ranks.find(left);
        auto right_pos = k_card_ranks.find(right);
        if (left_pos == std::string::npos || right_pos == std::string::npos) {
            return left > right;
        }
        return left_pos > right_pos;
    });
    std::string suffix;
    if (ranks[0] != ranks[1]) {
        suffix = is_suited(a, b) ? "s" : "o";
    }
    return ranks[0] + ranks[1] + suffix;
}

const std::unordered_map<std::string, double> k_preflop_strengths = {
    {"AA", 1.00}, {"KK", 0.98}, {"QQ", 0.96}, {"JJ", 0.94}, {"TT", 0.92},
    {"99", 0.88}, {"88", 0.84}, {"77", 0.80}, {"66", 0.76}, {"55", 0.70},
    {"44", 0.64}, {"33", 0.58}, {"22", 0.52}, {"AKs", 0.95}, {"AQs", 0.92},
    {"AJs", 0.90}, {"ATs", 0.87}, {"A9s", 0.82}, {"A8s", 0.78}, {"A7s", 0.74},
    {"A6s", 0.70}, {"A5s", 0.74}, {"A4s", 0.70}, {"A3s", 0.68}, {"A2s", 0.66},
    {"KQs", 0.88}, {"KJs", 0.84}, {"KTs", 0.80}, {"QJs", 0.82}, {"QTs", 0.78},
    {"JTs", 0.80}, {"T9s", 0.76}, {"98s", 0.72}, {"87s", 0.68}, {"76s", 0.64},
    {"65s", 0.60}, {"54s", 0.56}, {"AKo", 0.92}, {"AQo", 0.88}, {"AJo", 0.84},
    {"ATo", 0.80}, {"KQo", 0.80}, {"KJo", 0.76}, {"QJo", 0.74}, {"JTo", 0.70},
};

constexpr double k_default_preflop_strength = 0.45;

double high_card_bonus(const std::vector<std::string> &cards) {
    double bonus = 0.0;
    for (const auto &card : cards) {
        std::string rank = card_rank(card);
        auto pos = k_card_ranks.find(rank);
        if (pos != std::string::npos) {
            bonus += static_cast<double>(pos) / (k_card_ranks.size() * 2.0);
        }
    }
    return bonus;
}

} // namespace

double baseline_strategy::evaluate_hand(const hand_state &state) const {
    const auto &hero_cards = state.hero().cards;
    if (hero_cards.size() < 2) {
        return 0.5;
    }
    if (state.round == betting_round::preflop) {
        std::string key = hand_key(hero_cards[0], hero_cards[1]);
        auto it = k_preflop_strengths.find(key);
        if (it != k_preflop_strengths.end()) {
            return it->second;
        }
        return k_default_preflop_strength;
    }
    return postflop_strength(hero_cards, state.board);
}

recommendation baseline_strategy::recommend(const hand_state &state) const {
    recommendation result;
    result.strength = evaluate_hand(state);
    result.pot_odds = compute_pot_odds(state);

    std::ostringstream rationale;
    rationale << "strength=" << std::fixed << std::setprecision(2) << result.strength;
    rationale << "; pot_odds=" << std::fixed << std::setprecision(2) << result.pot_odds;
    rationale << "; to_call=" << std::fixed << std::setprecision(2) << state.to_call;

    if (result.strength >= std::max(aggressive_threshold_, result.pot_odds + 0.1)) {
        result.move = state.to_call > 0 ? "raise" : "bet";
        result.confidence = std::min(1.0, result.strength);
        rationale << "; aggressive play justified";
    } else if (result.strength >= std::max(call_threshold_, result.pot_odds)) {
        result.move = state.to_call > 0 ? "call" : "check";
        result.confidence = result.strength;
        rationale << "; sufficient equity to continue";
    } else {
        result.move = state.to_call > 0 ? "fold" : "check";
        result.confidence = std::max(0.0, 1.0 - result.strength);
        rationale << "; insufficient equity";
    }

    result.rationale = rationale.str();
    return result;
}

double baseline_strategy::compute_pot_odds(const hand_state &state) {
    if (state.to_call <= 0.0) {
        return 0.0;
    }
    return state.to_call / (state.pot + state.to_call);
}

double baseline_strategy::postflop_strength(const std::vector<std::string> &hero_cards, const std::vector<std::string> &board) {
    std::vector<std::string> combined = hero_cards;
    combined.insert(combined.end(), board.begin(), board.end());

    double strength = 0.3;

    if (board.size() >= 3) {
        std::unordered_map<std::string, int> freq;
        for (const auto &card : combined) {
            std::string rank = card_rank(card);
            if (!rank.empty()) {
                ++freq[rank];
            }
        }
        int max_count = 0;
        for (const auto &entry : freq) {
            max_count = std::max(max_count, entry.second);
        }

        if (max_count >= 4) {
            strength = std::max(strength, 0.95);
        } else if (max_count == 3) {
            strength = std::max(strength, 0.75);
        } else if (max_count == 2) {
            for (const auto &card : hero_cards) {
                std::string rank = card_rank(card);
                if (!rank.empty() && freq[rank] >= 2) {
                    strength = std::max(strength, 0.65);
                    break;
                }
            }
        }

        std::unordered_map<char, int> suit_count;
        for (const auto &card : combined) {
            if (card.size() > 1) {
                char suit = static_cast<char>(std::tolower(static_cast<unsigned char>(card[1])));
                ++suit_count[suit];
            }
        }
        for (const auto &entry : suit_count) {
            if (entry.second >= 5) {
                strength = std::max(strength, 0.8);
            } else if (entry.second == 4 && board.size() < 5) {
                strength = std::max(strength, 0.6);
            }
        }

        std::vector<int> rank_indices;
        for (const auto &card : combined) {
            std::string rank = card_rank(card);
            auto pos = k_card_ranks.find(rank);
            if (pos != std::string::npos) {
                rank_indices.push_back(static_cast<int>(pos));
            }
        }
        std::sort(rank_indices.begin(), rank_indices.end());
        rank_indices.erase(std::unique(rank_indices.begin(), rank_indices.end()), rank_indices.end());

        int consecutive = 1;
        int best_consecutive = 1;
        for (std::size_t i = 1; i < rank_indices.size(); ++i) {
            if (rank_indices[i] - rank_indices[i - 1] == 1) {
                ++consecutive;
            } else if (rank_indices[i] - rank_indices[i - 1] > 1) {
                consecutive = 1;
            }
            best_consecutive = std::max(best_consecutive, consecutive);
        }
        if (best_consecutive >= 5) {
            strength = std::max(strength, 0.82);
        } else if (best_consecutive == 4) {
            strength = std::max(strength, 0.6);
        }
    }

    strength += high_card_bonus(hero_cards);
    return std::min(strength, 0.99);
}

std::string friendly_translation(const recommendation &suggestion) {
    std::ostringstream stream;
    stream << "Grandma translation: ";
    if (suggestion.move == "raise" || suggestion.move == "bet") {
        stream << "Sweetheart, push those chips forward with confidence.";
    } else if (suggestion.move == "call") {
        stream << "Let's see another card without scaring anyone off.";
    } else if (suggestion.move == "check") {
        stream << "Tap the table gently and keep it cozy.";
    } else {
        stream << "Sometimes folding is the fanciest dance move.";
    }
    stream << " (confidence " << std::fixed << std::setprecision(2) << suggestion.confidence * 100.0 << "%)";
    return stream.str();
}

} // namespace poker

