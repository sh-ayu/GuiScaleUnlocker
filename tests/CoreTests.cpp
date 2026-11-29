#include "core/Commands.hpp"
#include "core/Config.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

int failures = 0;

void expect(bool cond, char const* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << '\n';
        ++failures;
    }
}

bool near(float a, float b, float eps = 1e-4f) {
    return std::abs(a - b) <= eps;
}

#define CHECK(expr) expect((expr), #expr, __LINE__)

void testConfigSanitize() {
    gsu::ConfigData cfg{};
    CHECK(cfg.enabled);
    CHECK(cfg.scalePercent == 40);
    CHECK(!gsu::sanitize(cfg));

    cfg.scalePercent = 5;
    CHECK(gsu::sanitize(cfg));
    CHECK(cfg.scalePercent == gsu::kMinPercent);

    cfg.scalePercent = 250;
    CHECK(gsu::sanitize(cfg));
    CHECK(cfg.scalePercent == gsu::kMaxPercent);
}

void testScaleCalculation2560x1369() {
    gsu::ConfigData cfg{};
    cfg.enabled       = true;
    cfg.scalePercent  = 40;
    cfg.snapToInteger = false;

    // 2560x1369: base optimal scale = 5.0; with vanilla offset -2, vanillaScale = 3.0 (60%).
    auto const c40 = gsu::computeTargetScale(3.0f, -2, cfg);
    CHECK(near(c40.baseScale, 5.0f));
    CHECK(near(c40.appliedScale, 2.0f));

    // Same resolution with vanilla offset 0 -> vanillaScale = 5.0 -> 40% is still 2.0.
    auto const c40FromZero = gsu::computeTargetScale(5.0f, 0, cfg);
    CHECK(near(c40FromZero.baseScale, 5.0f));
    CHECK(near(c40FromZero.appliedScale, 2.0f));

    // 20% -> 1.0
    cfg.scalePercent = 20;
    auto const c20 = gsu::computeTargetScale(3.0f, -2, cfg);
    CHECK(near(c20.appliedScale, 1.0f));

    // 50% -> 2.5 (or 3.0 with integer snap)
    cfg.scalePercent = 50;
    auto const c50 = gsu::computeTargetScale(3.0f, -2, cfg);
    CHECK(near(c50.appliedScale, 2.5f));

    cfg.snapToInteger = true;
    auto const c50Snap = gsu::computeTargetScale(3.0f, -2, cfg);
    CHECK(near(c50Snap.appliedScale, 3.0f));

    // Disabled -> returns vanilla scale unchanged (even when snapToInteger is true).
    cfg.enabled = false;
    auto const cOff = gsu::computeTargetScale(3.0f, -2, cfg);
    CHECK(near(cOff.appliedScale, 3.0f));
    auto const cOffFrac = gsu::computeTargetScale(2.5f, -2, cfg);
    CHECK(near(cOffFrac.appliedScale, 2.5f));
}

void testScaleCalculation1080pAndClamp() {
    gsu::ConfigData cfg{};
    cfg.enabled      = true;
    cfg.scalePercent = 40;

    // 1920x1080: base optimal scale = 4.0; with vanilla offset -2, vanillaScale = 2.0.
    auto const c = gsu::computeTargetScale(2.0f, -2, cfg);
    CHECK(near(c.baseScale, 4.0f));
    CHECK(near(c.appliedScale, 1.6f));

    // Small percent still stays above safe lower bound 0.5f.
    cfg.scalePercent = 10;
    auto const cMin = gsu::computeTargetScale(2.0f, -2, cfg);
    CHECK(near(cMin.appliedScale, 0.5f));
}

void testCommands() {
    CHECK(gsu::parseCommand("hello").kind == gsu::CommandKind::NotOurs);
    CHECK(gsu::parseCommand("/other 40").kind == gsu::CommandKind::NotOurs);
    CHECK(gsu::parseCommand(".guiscale").kind == gsu::CommandKind::Status);
    CHECK(gsu::parseCommand("/gs status").kind == gsu::CommandKind::Status);

    auto p1 = gsu::parseCommand(".guiscale 40");
    CHECK(p1.kind == gsu::CommandKind::SetPercent && p1.percent == 40);

    auto p2 = gsu::parseCommand("/gs 35%");
    CHECK(p2.kind == gsu::CommandKind::SetPercent && p2.percent == 35);

    auto p3 = gsu::parseCommand(".guiscale set 25%");
    CHECK(p3.kind == gsu::CommandKind::SetPercent && p3.percent == 25);

    auto pBadRange = gsu::parseCommand(".guiscale 5");
    CHECK(pBadRange.kind == gsu::CommandKind::Invalid);

    auto pBadHigh = gsu::parseCommand(".guiscale 120%");
    CHECK(pBadHigh.kind == gsu::CommandKind::Invalid);

    CHECK(gsu::parseCommand(".guiscale on").kind == gsu::CommandKind::On);
    CHECK(gsu::parseCommand(".guiscale off").kind == gsu::CommandKind::Off);
    CHECK(gsu::parseCommand(".guiscale toggle").kind == gsu::CommandKind::Toggle);
    CHECK(gsu::parseCommand(".guiscale snap").kind == gsu::CommandKind::SnapToggle);
    CHECK(gsu::parseCommand(".guiscale snap on").kind == gsu::CommandKind::SnapOn);
    CHECK(gsu::parseCommand(".guiscale snap off").kind == gsu::CommandKind::SnapOff);
    CHECK(gsu::parseCommand(".guiscale reset").kind == gsu::CommandKind::Reset);
    CHECK(gsu::parseCommand(".guiscale reload").kind == gsu::CommandKind::Reload);
    CHECK(gsu::parseCommand(".guiscale help").kind == gsu::CommandKind::Help);

    CHECK(gsu::parseCommand(".guiscale a b c d").kind == gsu::CommandKind::Invalid);
    CHECK(gsu::parseCommand("." + std::string(200, 'a')).kind == gsu::CommandKind::NotOurs);
}

} // namespace

int main() {
    testConfigSanitize();
    testScaleCalculation2560x1369();
    testScaleCalculation1080pAndClamp();
    testCommands();

    if (failures > 0) {
        std::cerr << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "All GuiScaleUnlocker tests passed.\n";
    return EXIT_SUCCESS;
}
