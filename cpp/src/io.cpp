#include "poker_overlay/io.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace poker {
namespace {

using mini_json::parse_error;

const mini_json::value::object_t &as_object_with_fallback(const mini_json::value &node) {
    if (!node.is_object()) {
        throw parse_error("Expected JSON object");
    }
    return node.as_object();
}

std::string get_string(const mini_json::value::object_t &object, const std::string &key, const std::string &fallback = {}) {
    auto it = object.find(key);
    if (it == object.end()) {
        return fallback;
    }
    if (it->second.is_string()) {
        return it->second.as_string();
    }
    if (it->second.is_number()) {
        return std::to_string(it->second.as_number());
    }
    throw parse_error("Expected string value for key " + key);
}

double get_number(const mini_json::value::object_t &object, const std::string &key, double fallback = 0.0) {
    auto it = object.find(key);
    if (it == object.end()) {
        return fallback;
    }
    if (it->second.is_number()) {
        return it->second.as_number();
    }
    if (it->second.is_string()) {
        return std::stod(it->second.as_string());
    }
    throw parse_error("Expected numeric value for key " + key);
}

bool get_boolean(const mini_json::value::object_t &object, const std::string &key, bool fallback = false) {
    auto it = object.find(key);
    if (it == object.end()) {
        return fallback;
    }
    if (it->second.is_boolean()) {
        return it->second.as_boolean();
    }
    if (it->second.is_number()) {
        return it->second.as_number() != 0.0;
    }
    throw parse_error("Expected boolean value for key " + key);
}

std::vector<std::string> to_string_vector(const mini_json::value &value) {
    std::vector<std::string> items;
    if (!value.is_array()) {
        return items;
    }
    for (const auto &entry : value.as_array()) {
        if (entry.is_string()) {
            items.push_back(entry.as_string());
        } else if (entry.is_number()) {
            items.push_back(std::to_string(entry.as_number()));
        }
    }
    return items;
}

player_state parse_player(const mini_json::value &node) {
    const auto &object = as_object_with_fallback(node);
    player_state player;
    player.player_id = get_string(object, "player_id", "player");
    player.stack = get_number(object, "stack", 0.0);
    player.position = get_string(object, "position", "?");
    auto cards_it = object.find("cards");
    if (cards_it != object.end()) {
        player.cards = to_string_vector(cards_it->second);
    }
    player.is_active = get_boolean(object, "is_active", true);
    player.contribution = get_number(object, "contribution", 0.0);
    return player;
}

action parse_action(const mini_json::value &node) {
    const auto &object = as_object_with_fallback(node);
    action act;
    act.player_id = get_string(object, "player_id", "unknown");
    act.move = get_string(object, "move", "call");
    act.amount = get_number(object, "amount", 0.0);
    if (auto it = object.find("round"); it != object.end() && it->second.is_string()) {
        act.round = parse_round(it->second.as_string());
    }
    return act;
}

hand_state parse_hand(const mini_json::value &node) {
    const auto &object = as_object_with_fallback(node);
    hand_state state;
    state.hand_id = get_string(object, "hand_id", "hand");
    state.hero_id = get_string(object, "hero_id", "hero");
    state.round = parse_round(get_string(object, "round", "preflop"));
    state.pot = get_number(object, "pot", 0.0);
    state.to_call = get_number(object, "to_call", 0.0);

    if (auto it = object.find("board"); it != object.end()) {
        state.board = to_string_vector(it->second);
    }

    if (auto it = object.find("players"); it != object.end() && it->second.is_array()) {
        for (const auto &entry : it->second.as_array()) {
            state.players.push_back(parse_player(entry));
        }
    }

    if (state.players.empty()) {
        state.players.push_back(state.hero_id.empty() ? player_state{} : player_state{state.hero_id, 0.0, "BTN", {}, true, 0.0});
        state.players.back().player_id = state.hero_id.empty() ? "hero" : state.hero_id;
    }

    if (auto it = object.find("actions"); it != object.end() && it->second.is_array()) {
        for (const auto &entry : it->second.as_array()) {
            state.actions.push_back(parse_action(entry));
        }
    }

    state.next_to_act = get_string(object, "next_to_act", state.hero_id);

    return state;
}

mini_json::value::array_t actions_to_json(const std::vector<action> &actions) {
    mini_json::value::array_t array;
    for (const auto &action : actions) {
        mini_json::value::object_t object;
        object.emplace("player_id", action.player_id);
        object.emplace("move", action.move);
        object.emplace("amount", action.amount);
        object.emplace("round", to_string(action.round));
        array.emplace_back(object);
    }
    return array;
}

mini_json::value::array_t players_to_json(const std::vector<player_state> &players) {
    mini_json::value::array_t array;
    for (const auto &player : players) {
        mini_json::value::object_t object;
        object.emplace("player_id", player.player_id);
        object.emplace("stack", player.stack);
        object.emplace("position", player.position);
        mini_json::value::array_t cards;
        for (const auto &card : player.cards) {
            cards.emplace_back(card);
        }
        object.emplace("cards", cards);
        object.emplace("is_active", player.is_active);
        object.emplace("contribution", player.contribution);
        array.emplace_back(object);
    }
    return array;
}

} // namespace

dataset load_dataset(const std::string &path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Unable to open dataset: " + path);
    }
    std::stringstream buffer;
    buffer << input.rdbuf();
    auto root = mini_json::parse(buffer.str());

    dataset data;
    data.source_path = path;

    if (root.is_array()) {
        for (const auto &entry : root.as_array()) {
            if (!entry.is_object()) {
                continue;
            }
            dataset_hand item;
            const auto &object = entry.as_object();
            item.title = get_string(object, "title", "Surprise Scenario");
            item.tip = get_string(object, "tip", "Trust your instincts and count to three before acting.");
            auto hand_it = object.find("hand");
            if (hand_it != object.end()) {
                item.state = parse_hand(hand_it->second);
            } else {
                item.state = parse_hand(entry);
            }
            data.hands.push_back(item);
        }
        return data;
    }

    if (root.is_object()) {
        const auto &object = root.as_object();
        if (auto summary_it = object.find("summary"); summary_it != object.end() && summary_it->second.is_string()) {
            data.summary = summary_it->second.as_string();
        }
        if (auto hands_it = object.find("hands"); hands_it != object.end() && hands_it->second.is_array()) {
            for (const auto &entry : hands_it->second.as_array()) {
                if (!entry.is_object()) {
                    continue;
                }
                dataset_hand item;
                const auto &entry_object = entry.as_object();
                item.title = get_string(entry_object, "title", "Practice Hand");
                item.tip = get_string(entry_object, "tip", "Deep breath, then call the shot.");
                if (auto hand_it = entry_object.find("hand"); hand_it != entry_object.end()) {
                    item.state = parse_hand(hand_it->second);
                } else {
                    item.state = parse_hand(entry);
                }
                data.hands.push_back(item);
            }
            return data;
        }
        dataset_hand single;
        single.title = get_string(object, "title", "Single Hand");
        single.tip = get_string(object, "tip", "Lean on the odds and smile.");
        single.state = parse_hand(root);
        data.hands.push_back(single);
        return data;
    }

    throw std::runtime_error("Unsupported dataset format: " + path);
}

hand_state load_hand_from_file(const std::string &path) {
    dataset data = load_dataset(path);
    if (data.hands.empty()) {
        throw std::runtime_error("No hands present in dataset: " + path);
    }
    return data.hands.front().state;
}

mini_json::value to_json(const hand_state &state) {
    mini_json::value::object_t object;
    object.emplace("hand_id", state.hand_id);
    object.emplace("hero_id", state.hero_id);
    object.emplace("round", to_string(state.round));
    object.emplace("pot", state.pot);
    object.emplace("to_call", state.to_call);
    object.emplace("next_to_act", state.next_to_act);

    mini_json::value::array_t board;
    for (const auto &card : state.board) {
        board.emplace_back(card);
    }
    object.emplace("board", board);
    object.emplace("players", players_to_json(state.players));
    object.emplace("actions", actions_to_json(state.actions));

    return object;
}

} // namespace poker

