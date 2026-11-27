// GuiScaleUnlocker - client chat command parsing.

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace gsu {

enum class CommandKind {
    NotOurs,
    Status,
    SetPercent,
    On,
    Off,
    Toggle,
    SnapToggle,
    SnapOn,
    SnapOff,
    Reset,
    Reload,
    Help,
    Invalid,
};

struct ParsedCommand {
    CommandKind        kind = CommandKind::NotOurs;
    std::optional<int> percent;
    std::string        error;
};

ParsedCommand parseCommand(std::string_view text);

} // namespace gsu
