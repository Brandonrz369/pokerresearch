#pragma once

#include "poker_overlay/json.hpp"
#include "poker_overlay/models.hpp"

#include <string>
#include <vector>

namespace poker {

struct dataset_hand {
    hand_state state;
    std::string title;
    std::string tip;
};

struct dataset {
    std::string source_path;
    std::vector<dataset_hand> hands;
    std::string summary;
};

dataset load_dataset(const std::string &path);
hand_state load_hand_from_file(const std::string &path);
mini_json::value to_json(const hand_state &state);

} // namespace poker

