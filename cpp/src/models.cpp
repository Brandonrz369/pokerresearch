#include "poker_overlay/models.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace poker {
namespace {

std::string to_lower(std::string_view text) {
    std::string lowered(text.begin(), text.end());
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lowered;
}

} // namespace

betting_round parse_round(std::string_view name) {
    std::string lowered = to_lower(name);
    if (lowered == "preflop" || lowered == "pre-flop" || lowered == "0") {
        return betting_round::preflop;
    }
    if (lowered == "flop" || lowered == "1") {
        return betting_round::flop;
    }
    if (lowered == "turn" || lowered == "2") {
        return betting_round::turn;
    }
    if (lowered == "river" || lowered == "3") {
        return betting_round::river;
    }
    throw std::invalid_argument("Unknown betting round: " + std::string(name));
}

std::string to_string(betting_round round) {
    switch (round) {
    case betting_round::preflop:
        return "preflop";
    case betting_round::flop:
        return "flop";
    case betting_round::turn:
        return "turn";
    case betting_round::river:
        return "river";
    }
    return "preflop";
}

player_state &hand_state::hero() {
    for (auto &player : players) {
        if (player.player_id == hero_id) {
            return player;
        }
    }
    throw std::runtime_error("Hero not present in players list");
}

const player_state &hand_state::hero() const {
    for (const auto &player : players) {
        if (player.player_id == hero_id) {
            return player;
        }
    }
    throw std::runtime_error("Hero not present in players list");
}

std::vector<player_state> hand_state::active_opponents() const {
    std::vector<player_state> result;
    result.reserve(players.size());
    for (const auto &player : players) {
        if (player.player_id != hero_id && player.is_active) {
            result.push_back(player);
        }
    }
    return result;
}

bool hand_state::hero_to_act() const {
    if (next_to_act.empty()) {
        return true;
    }
    return next_to_act == hero_id;
}

hand_state build_default_hand() {
    hand_state state;
    state.hand_id = "demo-hand";
    state.hero_id = "hero";
    state.round = betting_round::flop;
    state.pot = 30.0;
    state.to_call = 5.0;
    state.board = {"Ah", "Td", "7s"};
    state.next_to_act = state.hero_id;

    player_state hero;
    hero.player_id = state.hero_id;
    hero.stack = 100.0;
    hero.position = "BTN";
    hero.cards = {"As", "Kh"};
    hero.is_active = true;
    hero.contribution = 10.0;

    player_state villain1;
    villain1.player_id = "grandkid";
    villain1.stack = 85.0;
    villain1.position = "SB";
    villain1.is_active = true;
    villain1.contribution = 10.0;

    player_state villain2;
    villain2.player_id = "stranger";
    villain2.stack = 95.0;
    villain2.position = "BB";
    villain2.is_active = true;
    villain2.contribution = 10.0;

    state.players = {hero, villain1, villain2};

    action open_raise;
    open_raise.player_id = hero.player_id;
    open_raise.move = "raise";
    open_raise.amount = 10.0;
    open_raise.round = betting_round::preflop;

    action call;
    call.player_id = villain1.player_id;
    call.move = "call";
    call.amount = 10.0;
    call.round = betting_round::preflop;

    action fold;
    fold.player_id = villain2.player_id;
    fold.move = "fold";
    fold.amount = 10.0;
    fold.round = betting_round::preflop;

    state.actions = {open_raise, call, fold};

    return state;
}

} // namespace poker

