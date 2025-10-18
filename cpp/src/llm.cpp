#include "poker_overlay/llm.hpp"

#include "poker_overlay/io.hpp"

#include <cstdlib>
#include <sstream>
#include <stdexcept>

#ifdef POKER_OVERLAY_HAVE_CURL
#include <curl/curl.h>
#endif

namespace poker {

llm_config llm_config::from_environment() {
    llm_config config;
    if (const char *url = std::getenv("POKER_OVERLAY_LLM_URL")) {
        config.url = url;
    }
    if (const char *token = std::getenv("POKER_OVERLAY_LLM_TOKEN")) {
        config.api_key = token;
    }
    if (const char *model = std::getenv("POKER_OVERLAY_LLM_MODEL")) {
        config.model = model;
    }
    if (const char *instructions = std::getenv("POKER_OVERLAY_LLM_INSTRUCTIONS")) {
        config.instructions = instructions;
    }
    return config;
}

namespace {

std::string default_instructions() {
    return "Answer with a short, cheerful poker tip that supports the suggested move.";
}

#ifdef POKER_OVERLAY_HAVE_CURL

size_t capture_response(char *ptr, size_t size, size_t nmemb, void *userdata) {
    auto *stream = static_cast<std::ostringstream *>(userdata);
    stream->write(ptr, static_cast<std::streamsize>(size * nmemb));
    return size * nmemb;
}

#endif

} // namespace

std::optional<std::string> call_llm_recommendation(const hand_state &state, const recommendation &baseline,
                                                   const llm_config &config, std::string *error) {
    if (!config.is_valid()) {
        if (error) {
            *error = "LLM URL is not configured.";
        }
        return std::nullopt;
    }

#ifdef POKER_OVERLAY_HAVE_CURL
    CURL *handle = curl_easy_init();
    if (!handle) {
        if (error) {
            *error = "Unable to initialise CURL.";
        }
        return std::nullopt;
    }

    std::ostringstream response;
    std::string payload;
    {
        mini_json::value::object_t object;
        object.emplace("model", config.model.empty() ? mini_json::value(nullptr) : mini_json::value(config.model));
        object.emplace("instructions", config.instructions.empty() ? default_instructions() : config.instructions);
        object.emplace("baseline_move", baseline.move);
        object.emplace("baseline_confidence", baseline.confidence);
        object.emplace("baseline_rationale", baseline.rationale);
        object.emplace("hand_state", to_json(state));
        payload = mini_json::value(object).dump(2);
    }

    curl_easy_setopt(handle, CURLOPT_URL, config.url.c_str());
    curl_easy_setopt(handle, CURLOPT_POST, 1L);
    curl_easy_setopt(handle, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, capture_response);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &response);

    struct curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    std::string auth_header;
    if (!config.api_key.empty()) {
        auth_header = "Authorization: Bearer " + config.api_key;
        headers = curl_slist_append(headers, auth_header.c_str());
    }
    curl_easy_setopt(handle, CURLOPT_HTTPHEADER, headers);

    CURLcode code = curl_easy_perform(handle);
    curl_slist_free_all(headers);
    curl_easy_cleanup(handle);

    if (code != CURLE_OK) {
        if (error) {
            *error = std::string("LLM request failed: ") + curl_easy_strerror(code);
        }
        return std::nullopt;
    }

    std::string text = response.str();
    if (text.empty()) {
        if (error) {
            *error = "LLM responded with an empty message.";
        }
        return std::nullopt;
    }
    return text;
#else
    if (error) {
        *error = "LLM support requires libcurl at build time.";
    }
    return std::nullopt;
#endif
}

} // namespace poker

