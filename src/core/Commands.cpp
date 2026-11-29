// GuiScaleUnlocker - client chat command parsing.

#include "core/Commands.hpp"
#include "core/Config.hpp"

#include <cctype>
#include <charconv>
#include <string>
#include <vector>

namespace gsu {
namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

// Commands are short; bail out before tokenizing long server chat messages.
constexpr std::size_t kMaxCommandLength = 128;

std::vector<std::string> splitWords(std::string_view s) {
    std::vector<std::string> out;
    std::string              cur;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!cur.empty()) {
                out.push_back(lower(cur));
                cur.clear();
                if (out.size() > 3) return out;
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(lower(cur));
    return out;
}

std::optional<int> parsePercentToken(std::string_view token) {
    if (token.empty()) return std::nullopt;
    if (token.back() == '%') token.remove_suffix(1);
    if (token.empty()) return std::nullopt;

    int value = 0;
    auto const [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (ec != std::errc{} || ptr != token.data() + token.size()) {
        return std::nullopt;
    }
    return value;
}

} // namespace

ParsedCommand parseCommand(std::string_view text) {
    text = trim(text);
    if (text.empty() || (text.front() != '.' && text.front() != '/')) return {};
    if (text.size() > kMaxCommandLength) return {};
    text.remove_prefix(1);

    auto const words = splitWords(text);
    if (words.empty()) return {};
    if (words[0] != "guiscale" && words[0] != "gs") return {};

    if (words.size() == 1) {
        return {CommandKind::Status, std::nullopt, {}};
    }

    std::string const& arg = words[1];

    if (words.size() == 2) {
        if (arg == "status") return {CommandKind::Status, std::nullopt, {}};
        if (arg == "on" || arg == "enable") return {CommandKind::On, std::nullopt, {}};
        if (arg == "off" || arg == "disable") return {CommandKind::Off, std::nullopt, {}};
        if (arg == "toggle") return {CommandKind::Toggle, std::nullopt, {}};
        if (arg == "snap") return {CommandKind::SnapToggle, std::nullopt, {}};
        if (arg == "reset") return {CommandKind::Reset, std::nullopt, {}};
        if (arg == "reload") return {CommandKind::Reload, std::nullopt, {}};
        if (arg == "help" || arg == "?") return {CommandKind::Help, std::nullopt, {}};

        if (auto pct = parsePercentToken(arg)) {
            if (*pct < kMinPercent || *pct > kMaxPercent) {
                return {
                    CommandKind::Invalid,
                    std::nullopt,
                    "Percent must be between " + std::to_string(kMinPercent) + "% and "
                        + std::to_string(kMaxPercent) + "%."
                };
            }
            return {CommandKind::SetPercent, *pct, {}};
        }
        return {CommandKind::Invalid, std::nullopt, "Unknown subcommand '" + arg + "'. Try .guiscale help"};
    }

    if (words.size() == 3) {
        if (arg == "set") {
            if (auto pct = parsePercentToken(words[2])) {
                if (*pct < kMinPercent || *pct > kMaxPercent) {
                    return {
                        CommandKind::Invalid,
                        std::nullopt,
                        "Percent must be between " + std::to_string(kMinPercent) + "% and "
                            + std::to_string(kMaxPercent) + "%."
                    };
                }
                return {CommandKind::SetPercent, *pct, {}};
            }
            return {CommandKind::Invalid, std::nullopt, "Invalid percent '" + words[2] + "'. Example: .guiscale 40"};
        }
        if (arg == "snap") {
            if (words[2] == "on" || words[2] == "true") return {CommandKind::SnapOn, std::nullopt, {}};
            if (words[2] == "off" || words[2] == "false") return {CommandKind::SnapOff, std::nullopt, {}};
            return {CommandKind::Invalid, std::nullopt, "Usage: .guiscale snap [on|off]"};
        }
    }

    return {CommandKind::Invalid, std::nullopt, "Too many arguments. Try .guiscale help"};
}

} // namespace gsu
