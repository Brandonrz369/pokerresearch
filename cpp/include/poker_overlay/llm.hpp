#pragma once

#include "poker_overlay/models.hpp"
#include "poker_overlay/strategy.hpp"

#include <optional>
#include <string>

namespace poker {

struct llm_config {
    std::string url;
    std::string api_key;
    std::string model;
    std::string instructions;

    bool is_valid() const { return !url.empty(); }

    static llm_config from_environment();
};

std::optional<std::string> call_llm_recommendation(const hand_state &state, const recommendation &baseline,
                                                   const llm_config &config, std::string *error = nullptr);

} // namespace poker

