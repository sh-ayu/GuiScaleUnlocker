// GuiScaleUnlocker - JSON configuration parsing, normalization, and reload cache.
// Pure C++20 + nlohmann::json (no LeviLamina dependency) so it can be unit-tested standalone.

#pragma once

#include "core/Config.hpp"

#include <nlohmann/json.hpp>

#include <climits>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace gsu {

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ConfigData, version, enabled, scalePercent, snapToInteger, showMessages)

// Checks field types against defaults and rewrites numbers for integer fields as 32-bit int.
// Settings editors (such as ModMenuBE sliders) may save integers like 50 as 50.0, so finite
// floats within the 32-bit signed integer range are rounded and accepted.
inline void normalizeConfig(nlohmann::json& value, nlohmann::json const& defaults) {
    using Json = nlohmann::json;

    if (defaults.is_object()) {
        if (!value.is_object()) {
            throw std::runtime_error("expected a JSON object");
        }
        for (auto const& [key, field] : defaults.items()) {
            auto it = value.find(key);
            if (it == value.end()) continue;
            normalizeConfig(*it, field);
        }
    } else if (defaults.is_number_integer()) {
        if (value.is_number_unsigned()) {
            auto const u = value.get<Json::number_unsigned_t>();
            if (u > static_cast<Json::number_unsigned_t>(INT_MAX)) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(u);
        } else if (value.is_number_integer()) {
            auto const n = value.get<Json::number_integer_t>();
            if (n < INT_MIN || n > INT_MAX) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(n);
        } else if (value.is_number_float()) {
            double const d = value.get<double>();
            if (!std::isfinite(d)) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            double const rounded = std::round(d);
            if (rounded < static_cast<double>(INT_MIN) || rounded > static_cast<double>(INT_MAX)) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(rounded);
        } else {
            throw std::runtime_error("expected a 32-bit integer");
        }
    } else if (value.type() != defaults.type()) {
        throw std::runtime_error("unexpected JSON field type");
    }
}

inline ConfigData parseConfigJson(std::string_view contents) {
    nlohmann::json defaults = ConfigData{};
    auto           edited   = nlohmann::json::parse(contents);
    normalizeConfig(edited, defaults);
    defaults.update(edited, true);
    auto config = defaults.get<ConfigData>();
    sanitize(config);
    return config;
}

// Tracks the last-seen raw config.json text so identical invalid contents are not
// re-parsed and logged repeatedly on every poll tick.
struct ConfigReloadTracker {
    std::optional<std::string> lastContents;
    bool                       lastValid = false;

    // Returns cached validity if unchanged and not forced; std::nullopt means caller should parse.
    std::optional<bool> begin(std::string const& contents, bool force) {
        if (!force && lastContents == contents) {
            return lastValid;
        }
        lastContents = contents;
        lastValid    = false;
        return std::nullopt;
    }

    void markValid() noexcept { lastValid = true; }

    void markSaved(std::string contents) {
        lastContents = std::move(contents);
        lastValid    = true;
    }
};

} // namespace gsu
