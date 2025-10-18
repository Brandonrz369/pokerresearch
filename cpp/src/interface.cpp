#include "poker_overlay/interface.hpp"

#include <chrono>
#include <cctype>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <vector>

namespace poker {
namespace {

std::string uppercase(std::string text) {
    for (char &ch : text) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::vector<std::string> encouragements() {
    return {
        "You've got more rhythm than a jukebox, let's make them dance!",
        "If they raise their eyebrow, you raise the pot.",
        "Sip your tea, smile, and take their stack.",
        "Grandma's rule: win the hand, win the story.",
    };
}

std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&time);
    std::ostringstream stream;
    stream << std::put_time(&tm, "%H:%M:%S");
    return stream.str();
}

std::string trim(const std::string &input) {
    const auto begin = input.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return "";
    }
    const auto end = input.find_last_not_of(" \t\r\n");
    return input.substr(begin, end - begin + 1);
}

std::vector<std::string> split_cards(const std::string &text) {
    std::istringstream stream(text);
    std::vector<std::string> cards;
    std::string card;
    while (stream >> card) {
        cards.push_back(card);
    }
    return cards;
}

} // namespace

grandma_interface::grandma_interface()
    : strategy_(), built_in_dataset_(load_or_default_dataset("data/grandma_training.json")),
      llm_(llm_config::from_environment()), rng_(std::random_device{}()) {}

void grandma_interface::run() {
    print_banner();
    std::cout << "Welcome to Grandma's Poker Buddy!" << std::endl;
    std::cout << "Press ENTER to accept any default option. Type 'q' to exit at any menu." << std::endl;

    std::string input;
    bool running = true;
    while (running) {
        show_menu();
        std::getline(std::cin, input);
        input = trim(input);
        if (input.empty()) {
            handle_quick_start();
            continue;
        }
        if (input == "1") {
            handle_quick_start();
        } else if (input == "2") {
            handle_dataset_browser();
        } else if (input == "3") {
            handle_manual_entry();
        } else if (input == "4") {
            handle_llm_settings();
        } else if (input == "q" || input == "quit" || input == "exit") {
            running = false;
        } else {
            std::cout << "I didn't catch that. Let's try a menu number or 'q' to exit." << std::endl;
        }
    }

    std::cout << "\nKeep those chips warm, darling. Goodbye!" << std::endl;
}

void grandma_interface::print_banner() const {
    std::cout << "========================================================" << std::endl;
    std::cout << "   _   _                 _                             " << std::endl;
    std::cout << "  | | | | ___  _ __ ___ | |__   ___  _ __   __ _  ___  " << std::endl;
    std::cout << "  | |_| |/ _ \\| '_ ` _ \\| '_ \\ / _ \\| '_ \\ / _` |/ _ \\ " << std::endl;
    std::cout << "  |  _  | (_) | | | | | | |_) | (_) | | | | (_| |  __/ " << std::endl;
    std::cout << "  |_| |_|\\___/|_| |_| |_|_.__/ \\___/|_| |_|\\__, |\\___| " << std::endl;
    std::cout << "                                           |___/       " << std::endl;
    std::cout << "========================================================" << std::endl;
}

void grandma_interface::show_menu() const {
    std::cout << "\nWhat shall we do next?" << std::endl;
    std::cout << "  [1] Surprise me with a ready-made scenario" << std::endl;
    std::cout << "  [2] Browse a dataset (or load your own file)" << std::endl;
    std::cout << "  [3] Enter a hand manually" << std::endl;
    std::cout << "  [4] Configure optional LLM sidekick" << std::endl;
    std::cout << "  [q] Exit and go brag about your winnings" << std::endl;
    std::cout << "Choice: " << std::flush;
}

void grandma_interface::handle_quick_start() {
    if (built_in_dataset_.hands.empty()) {
        dataset_hand hand;
        hand.state = build_default_hand();
        hand.title = "Warm-up hand";
        hand.tip = "Two cards, one heart, plenty of sass.";
        present_hand(hand, true);
        return;
    }
    std::uniform_int_distribution<std::size_t> dist(0, built_in_dataset_.hands.size() - 1);
    present_hand(built_in_dataset_.hands[dist(rng_)], true);
}

void grandma_interface::handle_dataset_browser() {
    std::cout << "Enter a dataset file path (leave blank for built-in): " << std::flush;
    std::string path;
    std::getline(std::cin, path);
    path = trim(path);
    dataset data;
    try {
        if (path.empty()) {
            data = built_in_dataset_;
            if (data.hands.empty()) {
                throw std::runtime_error("No hands in built-in dataset.");
            }
        } else {
            data = load_dataset(path);
            if (data.hands.empty()) {
                std::cout << "That file didn't contain any hands, so we'll use the built-in practice set." << std::endl;
                data = built_in_dataset_;
            }
        }
    } catch (const std::exception &error) {
        std::cout << "Couldn't load that dataset: " << error.what() << std::endl;
        data = built_in_dataset_;
    }

    if (data.hands.empty()) {
        std::cout << "Hmm, still no practice hands. Let's craft one manually." << std::endl;
        handle_manual_entry();
        return;
    }

    auto hand = choose_hand_from_dataset(data);
    present_hand(hand, true);
}

void grandma_interface::handle_manual_entry() {
    auto hand = prompt_hand_from_user();
    present_hand(hand, true);
}

void grandma_interface::handle_llm_settings() {
    std::cout << "\nOptional LLM helper configuration:" << std::endl;
    std::cout << "  URL: " << (llm_.url.empty() ? "<not set>" : llm_.url) << std::endl;
    std::cout << "  Model: " << (llm_.model.empty() ? "<default>" : llm_.model) << std::endl;
    std::cout << "  Token: " << (llm_.api_key.empty() ? "<not set>" : "<hidden>") << std::endl;
    std::cout << "  Instructions: " << (llm_.instructions.empty() ? "<grandma default>" : llm_.instructions) << std::endl;

    std::cout << "Enter new URL (blank to keep, 'off' to disable): " << std::flush;
    std::string input;
    std::getline(std::cin, input);
    input = trim(input);
    if (input == "off") {
        llm_.url.clear();
    } else if (!input.empty()) {
        llm_.url = input;
    }

    std::cout << "Enter API token (blank to keep current, '-' to clear): " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (input == "-") {
        llm_.api_key.clear();
    } else if (!input.empty()) {
        llm_.api_key = input;
    }

    std::cout << "Preferred model name (optional): " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (!input.empty()) {
        llm_.model = input;
    }

    std::cout << "Custom instructions (leave blank for default pep talk): " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (!input.empty()) {
        llm_.instructions = input;
    }

    std::cout << "Got it! The LLM helper is now " << (llm_.is_valid() ? "armed with sugar cookies." : "taking a nap.")
              << std::endl;
}

void grandma_interface::present_hand(const dataset_hand &hand, bool allow_llm) {
    auto suggestion = strategy_.recommend(hand.state);
    present_recommendation(hand.state, suggestion, hand.title.empty() ? "Practice hand" : hand.title, allow_llm);
    if (!hand.tip.empty()) {
        std::cout << "Grandma whispers: " << hand.tip << std::endl;
    }
}

void grandma_interface::present_recommendation(const hand_state &state, const recommendation &suggestion,
                                               const std::string &context, bool allow_llm) {
    std::cout << "\n========================================================" << std::endl;
    std::cout << "Hand: " << (context.empty() ? state.hand_id : context) << " (" << timestamp() << ")" << std::endl;
    std::cout << "Stage: " << to_string(state.round) << "    Pot: $" << std::fixed << std::setprecision(2) << state.pot
              << "    To call: $" << state.to_call << std::endl;
    std::cout << "Board: ";
    if (state.board.empty()) {
        std::cout << "<no community cards yet>";
    } else {
        for (const auto &card : state.board) {
            std::cout << card << ' ';
        }
    }
    std::cout << std::endl;
    std::cout << "Your cards: ";
    for (const auto &card : state.hero().cards) {
        std::cout << card << ' ';
    }
    std::cout << std::endl;

    std::cout << "\nRecommended move: " << uppercase(suggestion.move) << std::endl;
    std::cout << "Confidence: " << std::fixed << std::setprecision(0) << suggestion.confidence * 100.0 << "%" << std::endl;
    std::cout << "Why: " << suggestion.rationale << std::endl;
    std::cout << friendly_translation(suggestion) << std::endl;

    auto pep = encouragements();
    std::uniform_int_distribution<std::size_t> dist(0, pep.size() - 1);
    std::cout << pep[dist(rng_)] << std::endl;

    if (allow_llm && llm_.is_valid()) {
        std::string error;
        if (auto extra = call_llm_recommendation(state, suggestion, llm_, &error)) {
            std::cout << "\nLLM sidekick says: " << *extra << std::endl;
        } else {
            std::cout << "\n(LLM sidekick snoozed: " << error << ")" << std::endl;
        }
    } else if (allow_llm) {
        std::cout << "\n(Psst: Configure the LLM helper from the menu if you want a second opinion.)" << std::endl;
    }

    std::cout << "--------------------------------------------------------" << std::endl;
    std::cout << "Press ENTER when you're ready for the next decision." << std::endl;
    std::string pause;
    std::getline(std::cin, pause);
}

dataset_hand grandma_interface::prompt_hand_from_user() {
    dataset_hand hand;
    hand.state = build_default_hand();

    std::cout << "Give this hand a playful title (optional): " << std::flush;
    std::string input;
    std::getline(std::cin, input);
    hand.title = trim(input);

    std::cout << "Which betting round are we in? [flop] " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (!input.empty()) {
        try {
            hand.state.round = parse_round(input);
        } catch (const std::exception &) {
            std::cout << "I'll remember it as the flop for now." << std::endl;
        }
    }

    std::cout << "Hero cards (space separated, e.g., 'As Kh') [As Kh]: " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    auto hero_cards = split_cards(input);
    if (hero_cards.size() >= 2) {
        hand.state.hero().cards = {hero_cards[0], hero_cards[1]};
    }

    std::cout << "Board cards (0-5 cards, e.g., 'Ah Td 7s') [Ah Td 7s]: " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    auto board_cards = split_cards(input);
    if (!board_cards.empty()) {
        hand.state.board = board_cards;
    }

    std::cout << "Total pot size right now [$" << hand.state.pot << "]: " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (!input.empty()) {
        try {
            hand.state.pot = std::stod(input);
        } catch (const std::exception &) {
            std::cout << "We'll keep the pot at $" << hand.state.pot << "." << std::endl;
        }
    }

    std::cout << "How much to call? [$" << hand.state.to_call << "]: " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    if (!input.empty()) {
        try {
            hand.state.to_call = std::stod(input);
        } catch (const std::exception &) {
            std::cout << "Sticking with $" << hand.state.to_call << " to call." << std::endl;
        }
    }

    std::cout << "How many opponents are still in the hand? [" << hand.state.active_opponents().size() << "]: " << std::flush;
    std::getline(std::cin, input);
    input = trim(input);
    int opponents = static_cast<int>(hand.state.active_opponents().size());
    if (!input.empty()) {
        try {
            opponents = std::max(0, std::stoi(input));
        } catch (const std::exception &) {
            std::cout << "We'll keep it at " << opponents << " opponents." << std::endl;
        }
    }

    std::vector<std::string> hero_cards_copy = hand.state.hero().cards;
    hand.state.players.clear();
    player_state hero = build_default_hand().hero();
    hero.player_id = hand.state.hero_id.empty() ? "hero" : hand.state.hero_id;
    hero.cards = hero_cards_copy;
    hero.stack = 100.0;
    hand.state.players.push_back(hero);

    for (int i = 0; i < opponents; ++i) {
        player_state opponent;
        opponent.player_id = "opponent-" + std::to_string(i + 1);
        opponent.stack = 80.0 + 5.0 * i;
        opponent.position = i == 0 ? "SB" : (i == 1 ? "BB" : "BTN");
        opponent.is_active = true;
        opponent.contribution = 10.0;
        hand.state.players.push_back(opponent);
    }

    hand.tip = "Trust your read and count to three before acting.";
    return hand;
}

dataset_hand grandma_interface::choose_hand_from_dataset(const dataset &data) {
    if (data.hands.size() == 1) {
        return data.hands.front();
    }

    std::cout << "\nPick a scenario:" << std::endl;
    for (std::size_t i = 0; i < data.hands.size(); ++i) {
        std::cout << "  [" << (i + 1) << "] " << (data.hands[i].title.empty() ? ("Hand " + std::to_string(i + 1))
                                                              : data.hands[i].title)
                  << std::endl;
    }
    std::cout << "Selection (blank for a surprise): " << std::flush;
    std::string input;
    std::getline(std::cin, input);
    input = trim(input);
    if (input.empty()) {
        std::uniform_int_distribution<std::size_t> dist(0, data.hands.size() - 1);
        return data.hands[dist(rng_)];
    }
    try {
        int index = std::stoi(input);
        if (index >= 1 && static_cast<std::size_t>(index) <= data.hands.size()) {
            return data.hands[static_cast<std::size_t>(index - 1)];
        }
    } catch (const std::exception &) {
        std::cout << "We'll roll with a surprise." << std::endl;
    }
    std::uniform_int_distribution<std::size_t> dist(0, data.hands.size() - 1);
    return data.hands[dist(rng_)];
}

dataset grandma_interface::load_or_default_dataset(const std::string &path_hint) const {
    if (!path_hint.empty()) {
        std::vector<std::filesystem::path> candidates;
        candidates.emplace_back(path_hint);
        std::filesystem::path hint_path(path_hint);
        if (!hint_path.is_absolute()) {
            candidates.emplace_back(std::filesystem::path("..") / hint_path);
            candidates.emplace_back(std::filesystem::path("../..") / hint_path);
        }
        for (const auto &candidate : candidates) {
            try {
                if (std::filesystem::exists(candidate)) {
                    return load_dataset(candidate.string());
                }
            } catch (...) {
                // keep trying other candidates
            }
        }
    }
    dataset data;
    dataset_hand sample;
    sample.state = build_default_hand();
    sample.title = "Grandma's favourite flop";
    sample.tip = "Top pair with top kicker? Don't be shy.";
    data.hands.push_back(sample);
    data.source_path = path_hint;
    data.summary = "Built-in practice hands for instant fun.";
    return data;
}

} // namespace poker

