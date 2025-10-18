#pragma once

#include "poker_overlay/io.hpp"
#include "poker_overlay/llm.hpp"
#include "poker_overlay/strategy.hpp"

#include <random>
#include <string>
#include <vector>

namespace poker {

class grandma_interface {
  public:
    grandma_interface();
    void run();

  private:
    baseline_strategy strategy_;
    dataset built_in_dataset_;
    llm_config llm_;
    std::mt19937 rng_;

    void print_banner() const;
    void show_menu() const;
    void handle_quick_start();
    void handle_dataset_browser();
    void handle_manual_entry();
    void handle_llm_settings();
    void present_hand(const dataset_hand &hand, bool allow_llm);
    void present_recommendation(const hand_state &state, const recommendation &suggestion,
                                const std::string &context, bool allow_llm);
    dataset_hand prompt_hand_from_user();
    dataset_hand choose_hand_from_dataset(const dataset &data);
    dataset load_or_default_dataset(const std::string &path_hint) const;
};

} // namespace poker

