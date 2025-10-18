#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace poker {

enum class betting_round {
    preflop,
    flop,
    turn,
    river
};

betting_round parse_round(std::string_view name);
std::string to_string(betting_round round);

struct action {
    std::string player_id;
    std::string move;
    double amount = 0.0;
    betting_round round = betting_round::preflop;
};

struct player_state {
    std::string player_id;
    double stack = 0.0;
    std::string position;
    std::vector<std::string> cards;
    bool is_active = true;
    double contribution = 0.0;
};

struct hand_state {
    std::string hand_id;
    std::string hero_id;
    betting_round round = betting_round::preflop;
    double pot = 0.0;
    double to_call = 0.0;
    std::vector<std::string> board;
    std::vector<player_state> players;
    std::vector<action> actions;
    std::string next_to_act;

    player_state &hero();
    const player_state &hero() const;
    std::vector<player_state> active_opponents() const;
    bool hero_to_act() const;
};

hand_state build_default_hand();

} // namespace poker

