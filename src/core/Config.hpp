// GuiScaleUnlocker for LeviLamina (Minecraft Bedrock client).
// Pure C++20 configuration and scale calculation logic (no LeviLamina dependency).

#pragma once

#include <algorithm>
#include <cmath>

namespace gsu {

inline constexpr int   kMinPercent = 10;
inline constexpr int   kMaxPercent = 100;
inline constexpr int   kDefaultPercent = 40;
inline constexpr float kMinGuiScale = 0.5f;
inline constexpr float kMaxGuiScale = 8.0f;

struct ConfigData {
    int  version       = 1;
    bool enabled       = true;
    int  scalePercent  = kDefaultPercent; // Relative to vanilla 100% (offset 0) scale.
    bool snapToInteger = false;
    bool showMessages  = true;
};

struct ScaleCalculation {
    float vanillaScale = 1.0f;
    float baseScale    = 1.0f;
    float appliedScale = 1.0f;
};

inline int clampPercent(int value) noexcept {
    return std::clamp(value, kMinPercent, kMaxPercent);
}

inline bool sanitize(ConfigData& cfg) noexcept {
    int const clamped = clampPercent(cfg.scalePercent);
    bool const changed = (clamped != cfg.scalePercent);
    cfg.scalePercent = clamped;
    return changed;
}

// Reconstructs the vanilla 100% (offset 0) reference scale from the vanilla computed scale
// and the client's current GUI scale offset (typically -2..+2).
inline float estimateBaseScale(float vanillaScale, int vanillaGuiScaleOffset) noexcept {
    if (!(vanillaScale > 0.0f) || !std::isfinite(vanillaScale)) {
        return 1.0f;
    }
    int const clampedOffset = std::clamp(vanillaGuiScaleOffset, -4, 4);
    float const base = vanillaScale - static_cast<float>(clampedOffset);
    return std::clamp(base, 1.0f, kMaxGuiScale);
}

inline ScaleCalculation computeTargetScale(
    float             vanillaScale,
    int               vanillaGuiScaleOffset,
    ConfigData const& cfg
) noexcept {
    float const safeVanilla = (vanillaScale > 0.0f && std::isfinite(vanillaScale))
        ? std::clamp(vanillaScale, kMinGuiScale, kMaxGuiScale)
        : 1.0f;
    float const base = estimateBaseScale(safeVanilla, vanillaGuiScaleOffset);

    if (!cfg.enabled) {
        return {safeVanilla, base, safeVanilla};
    }

    int const percent = clampPercent(cfg.scalePercent);
    float target = base * (static_cast<float>(percent) / 100.0f);
    if (cfg.snapToInteger) {
        target = std::max(1.0f, std::round(target));
    }
    target = std::clamp(target, kMinGuiScale, kMaxGuiScale);
    return {safeVanilla, base, target};
}

} // namespace gsu
