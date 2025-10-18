#pragma once

#include "poker_overlay/models.hpp"

#include <string>

namespace poker {

struct recommendation {
    std::string move;
    double confidence = 0.0;
    std::string rationale;
    double strength = 0.0;
    double pot_odds = 0.0;
};

class baseline_strategy {
  public:
    baseline_strategy(double aggressive_threshold = 0.75, double call_threshold = 0.55)
        : aggressive_threshold_(aggressive_threshold), call_threshold_(call_threshold) {}

    double evaluate_hand(const hand_state &state) const;
    recommendation recommend(const hand_state &state) const;

  private:
    double aggressive_threshold_;
    double call_threshold_;

    static double compute_pot_odds(const hand_state &state);
    static double postflop_strength(const std::vector<std::string> &hero_cards, const std::vector<std::string> &board);
};

std::string friendly_translation(const recommendation &suggestion);

} // namespace poker

