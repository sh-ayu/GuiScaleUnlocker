// GuiScaleUnlocker for LeviLamina (Minecraft Bedrock client).

#include "core/Commands.hpp"
#include "core/Config.hpp"

#include <ll/api/memory/Hook.h>
#include <ll/api/mod/NativeMod.h>
#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/service/TargetedBedrock.h>
#include <mc/client/game/ClientInstance.h>
#include <mc/client/game/IClientInstance.h>
#include <mc/client/game/MinecraftGame.h>
#include <mc/client/gui/GuiData.h>
#include <mc/client/gui/ScreenSizeData.h>
#include <mc/deps/core/math/Vec2.h>
#include <mc/deps/core_graphics/math/Rect.h>
#include <mc/network/LoopbackPacketSender.h>
#include <mc/network/packet/CommandRequestPacket.h>
#include <mc/network/packet/TextPacket.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <climits>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

namespace gsu {

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ConfigData, version, enabled, scalePercent, snapToInteger, showMessages)

namespace {
using namespace std::chrono_literals;
using Json  = nlohmann::json;
using Clock = std::chrono::steady_clock;

void requireConfigTypes(Json const& value, Json const& defaults) {
    if (defaults.is_object()) {
        if (!value.is_object()) throw std::runtime_error("expected a JSON object");
        for (auto const& [key, field] : defaults.items()) {
            if (auto it = value.find(key); it != value.end()) {
                requireConfigTypes(*it, field);
            }
        }
    } else if (defaults.is_number_integer()) {
        bool fits = false;
        if (value.is_number_unsigned()) {
            fits = value.get<Json::number_unsigned_t>() <= INT_MAX;
        } else if (value.is_number_integer()) {
            auto const n = value.get<Json::number_integer_t>();
            fits = n >= INT_MIN && n <= INT_MAX;
        }
        if (!fits) throw std::runtime_error("expected a 32-bit integer");
    } else if (value.type() != defaults.type()) {
        throw std::runtime_error("unexpected JSON field type");
    }
}

void sendLocalMessage(std::string const& message) {
    if (auto client = ll::service::getClientInstance()) {
        client->getGuiData()->displayClientMessage("[GuiScale] " + message, std::nullopt, false);
    }
}

class Mod {
public:
    bool load();
    bool enable();
    bool disable();

    float onCalculateGuiScale(GuiData& guiData, float vanillaScale);
    void  onFrameUpdate();
    bool  handlePacket(Packet const& packet);

    void logError(char const* action, std::exception const& error) const {
        if (mSelf) mSelf->getLogger().error("{}: {}", action, error.what());
    }

private:
    bool reload(bool force);
    bool saveConfig(ConfigData const& config);
    void watch(std::stop_token stop);

    std::shared_ptr<ll::mod::NativeMod> mSelf;
    std::filesystem::path               mConfigPath;
    std::optional<std::string>          mLastConfig;
    bool                                mLastConfigValid = false;

    std::mutex                  mMutex;
    std::condition_variable_any mWorkerWake;
    ConfigData                  mConfig;
    ScaleCalculation            mLastScale{};
    bool                        mRunning         = false;
    bool                        mRefreshPending  = false;
    bool                        mSaveRequested   = false;
    bool                        mReloadRequested = false;
    std::optional<bool>         mReloadResult;
    std::optional<std::string>  mPendingMessage;
    std::jthread                mWorker;
};

Mod mod;

LL_TYPE_INSTANCE_HOOK(
    GuiScaleHook,
    ll::memory::HookPriority::Normal,
    GuiData,
    &GuiData::calculateGuiScale,
    float,
    ::Vec2 const&                  totalScreenSize,
    ::Vec2 const&                  safeZone,
    ::cg::math::Rect<float> const& clientViewportModifiers
) {
    float const vanillaScale = origin(totalScreenSize, safeZone, clientViewportModifiers);
    try {
        return mod.onCalculateGuiScale(*this, vanillaScale);
    } catch (std::exception const& error) {
        mod.logError("calculateGuiScale hook failed", error);
        return vanillaScale;
    }
}

LL_TYPE_INSTANCE_HOOK(
    FrameHook,
    ll::memory::HookPriority::Normal,
    MinecraftGame,
    &MinecraftGame::$update,
    void
) {
    origin();
    try {
        mod.onFrameUpdate();
    } catch (std::exception const& error) {
        mod.logError("Frame update failed", error);
    }
}

LL_TYPE_INSTANCE_HOOK(
    CommandHook,
    ll::memory::HookPriority::Normal,
    LoopbackPacketSender,
    &LoopbackPacketSender::$sendToServer,
    void,
    Packet& packet
) {
    try {
        if (mod.handlePacket(packet)) return;
    } catch (std::exception const& error) {
        mod.logError("Command handling failed", error);
    }
    origin(packet);
}

bool Mod::load() {
    mSelf = ll::mod::NativeMod::current();
    if (!mSelf) return false;

    mConfigPath = mSelf->getConfigDir() / "config.json";
    try {
        if (!std::filesystem::exists(mConfigPath)) {
            std::filesystem::create_directories(mConfigPath.parent_path());
            std::string const serialized = Json(ConfigData{}).dump(4) + '\n';
            std::ofstream     out(mConfigPath, std::ios::binary | std::ios::trunc);
            out.exceptions(std::ios::failbit | std::ios::badbit);
            out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
            out.close();
        }
    } catch (std::exception const& error) {
        mSelf->getLogger().warn("Unable to create config.json: {}", error.what());
    }

    reload(true);
    return true;
}

bool Mod::saveConfig(ConfigData const& config) {
    try {
        std::filesystem::create_directories(mConfigPath.parent_path());
        std::string const serialized = Json(config).dump(4) + '\n';
        std::ofstream     out(mConfigPath, std::ios::binary | std::ios::trunc);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        out.close();
        {
            std::lock_guard lock(mMutex);
            mLastConfig      = serialized;
            mLastConfigValid = true;
        }
        return true;
    } catch (std::exception const& error) {
        mSelf->getLogger().warn("Unable to save config.json: {}", error.what());
        return false;
    }
}

bool Mod::reload(bool force) {
    try {
        std::ifstream in(mConfigPath, std::ios::binary);
        if (!in) {
            if (force) mSelf->getLogger().warn("Unable to open config.json");
            return false;
        }
        std::string contents(64 * 1024 + 1, '\0');
        in.read(contents.data(), static_cast<std::streamsize>(contents.size()));
        if (!in.eof() || in.bad()) {
            if (force) mSelf->getLogger().warn("Unreadable config.json or file exceeds 64 KiB");
            return false;
        }
        contents.resize(static_cast<std::size_t>(in.gcount()));

        {
            std::lock_guard lock(mMutex);
            if (!force && mLastConfig == contents) return mLastConfigValid;
        }

        Json       defaults = ConfigData{};
        auto const edited   = Json::parse(contents);
        requireConfigTypes(edited, defaults);
        defaults.update(edited, true);
        auto config = defaults.get<ConfigData>();
        sanitize(config);

        bool changed = force;
        {
            std::lock_guard lock(mMutex);
            if (!force && mSaveRequested) return true;
            mLastConfig      = std::move(contents);
            mLastConfigValid = true;
            if (mConfig.enabled != config.enabled || mConfig.scalePercent != config.scalePercent
                || mConfig.snapToInteger != config.snapToInteger) {
                changed = true;
            }
            mConfig = std::move(config);
            if (changed) {
                mRefreshPending = true;
            }
        }
        return true;
    } catch (std::exception const& error) {
        {
            std::lock_guard lock(mMutex);
            mLastConfigValid = false;
        }
        mSelf->getLogger().warn("Unable to reload config.json: {}", error.what());
        return false;
    }
}

bool Mod::enable() {
    if (GuiScaleHook::hook() != 0) {
        mSelf->getLogger().error("Could not install the GuiData::calculateGuiScale hook");
        return false;
    }
    if (FrameHook::hook() != 0) {
        mSelf->getLogger().error("Could not install the MinecraftGame update hook");
        GuiScaleHook::unhook();
        return false;
    }
    if (CommandHook::hook() != 0) {
        mSelf->getLogger().error("Could not install the local command hook");
        FrameHook::unhook();
        GuiScaleHook::unhook();
        return false;
    }

    {
        std::lock_guard lock(mMutex);
        mRunning        = true;
        mRefreshPending = true;
    }

    try {
        mWorker = std::jthread([this](std::stop_token stop) { watch(stop); });
    } catch (std::exception const& error) {
        mSelf->getLogger().error("Unable to start GuiScaleUnlocker worker: {}", error.what());
        disable();
        return false;
    }

    mSelf->getLogger().info(
        "GuiScaleUnlocker enabled (enabled={}, scalePercent={}%, snapToInteger={})",
        mConfig.enabled,
        mConfig.scalePercent,
        mConfig.snapToInteger
    );
    return true;
}

bool Mod::disable() {
    {
        std::lock_guard lock(mMutex);
        mRunning         = false;
        mRefreshPending  = false;
        mReloadRequested = false;
        mReloadResult.reset();
        mPendingMessage.reset();
    }
    mWorkerWake.notify_all();
    mWorker.request_stop();
    if (mWorker.joinable()) mWorker.join();

    bool       savePending = false;
    ConfigData configToSave{};
    {
        std::lock_guard lock(mMutex);
        savePending = std::exchange(mSaveRequested, false);
        if (savePending) {
            configToSave = mConfig;
        }
    }
    if (savePending) {
        saveConfig(configToSave);
    }

    bool const cmdOk   = CommandHook::unhook();
    bool const frameOk = FrameHook::unhook();
    bool const scaleOk = GuiScaleHook::unhook();

    if (auto client = ll::service::getClientInstance()) {
        client->refreshScreenSizeData();
    }
    return cmdOk && frameOk && scaleOk;
}

void Mod::watch(std::stop_token stop) {
    try {
        std::optional<Clock::time_point> nextPoll;
        while (!stop.stop_requested()) {
            auto const now             = Clock::now();
            bool       saveRequested   = false;
            bool       reloadRequested = false;
            ConfigData configToSave{};
            {
                std::lock_guard lock(mMutex);
                saveRequested   = std::exchange(mSaveRequested, false);
                reloadRequested = std::exchange(mReloadRequested, false);
                if (saveRequested) {
                    configToSave = mConfig;
                }
            }

            if (saveRequested) {
                saveConfig(configToSave);
                nextPoll = Clock::now() + 500ms;
            }

            if (reloadRequested || (!saveRequested && (!nextPoll || now >= *nextPoll))) {
                nextPoll = Clock::now() + 500ms;
                bool const ok = reload(reloadRequested);
                if (reloadRequested) {
                    std::lock_guard lock(mMutex);
                    mReloadResult = ok;
                }
            }

            std::unique_lock lock(mMutex);
            mWorkerWake.wait_for(lock, stop, 100ms, [this] { return mSaveRequested || mReloadRequested; });
        }
    } catch (std::exception const& error) {
        mSelf->getLogger().error("GuiScaleUnlocker worker stopped: {}", error.what());
    }
}

float Mod::onCalculateGuiScale(GuiData& guiData, float vanillaScale) {
    ConfigData cfg;
    {
        std::lock_guard lock(mMutex);
        if (!mRunning) return vanillaScale;
        cfg = mConfig;
    }

    int const vanillaOffset = guiData.mClient.getGuiScaleOffset();
    auto const calc = computeTargetScale(vanillaScale, vanillaOffset, cfg);

    {
        std::lock_guard lock(mMutex);
        mLastScale = calc;
    }

    if (!cfg.enabled || std::abs(calc.appliedScale - vanillaScale) < 1e-4f) {
        return vanillaScale;
    }

    // Keep GuiData's internal scale fields synchronized if origin() updated them directly.
    if (std::abs(guiData.mGuiScale - vanillaScale) < 1e-4f) {
        guiData.mGuiScale    = calc.appliedScale;
        guiData.mInvGuiScale = 1.0f / calc.appliedScale;
    }

    auto& sizeData = guiData.mScreenSizeData.get();
    auto const& clientSize = sizeData.clientScreenSize.get();
    if (clientSize.x > 0.0f && clientSize.y > 0.0f && vanillaScale > 0.0f) {
        auto& uiSize = sizeData.clientUIScreenSize.get();
        float const expectedW = clientSize.x / vanillaScale;
        float const expectedH = clientSize.y / vanillaScale;
        if (std::abs(uiSize.x - expectedW) <= 1.5f && std::abs(uiSize.y - expectedH) <= 1.5f) {
            uiSize.x = clientSize.x / calc.appliedScale;
            uiSize.y = clientSize.y / calc.appliedScale;
        }
    }

    return calc.appliedScale;
}

void Mod::onFrameUpdate() {
    bool                       needRefresh = false;
    std::optional<bool>        reloaded;
    std::optional<std::string> message;
    {
        std::lock_guard lock(mMutex);
        if (!mRunning) return;
        needRefresh = std::exchange(mRefreshPending, false);
        reloaded    = std::exchange(mReloadResult, std::nullopt);
        message     = std::exchange(mPendingMessage, std::nullopt);
    }

    if (needRefresh) {
        if (auto client = ll::service::getClientInstance()) {
            client->refreshScreenSizeData();
        } else {
            // ClientInstance is not ready yet; retry on a later frame.
            std::lock_guard lock(mMutex);
            if (mRunning) mRefreshPending = true;
        }
    }

    if (reloaded) {
        sendLocalMessage(*reloaded ? "Config reloaded." : "Config reload failed. See the log.");
    }
    if (message && !message->empty()) {
        sendLocalMessage(*message);
    }
}

bool Mod::handlePacket(Packet const& packet) {
    ParsedCommand command;
    switch (packet.getId()) {
    case MinecraftPacketIds::CommandRequest:
        command = parseCommand(static_cast<CommandRequestPacket const&>(packet).mCommand.get());
        break;
    case MinecraftPacketIds::Text:
        command = std::visit(
            [](auto const& body) { return parseCommand(body.mMessage.get()); },
            static_cast<TextPacket const&>(packet).mBody.get()
        );
        break;
    default:
        return false;
    }

    if (command.kind == CommandKind::NotOurs) return false;

    std::string message;
    bool        save = false;
    {
        std::lock_guard lock(mMutex);
        if (!mRunning) return false;

        switch (command.kind) {
        case CommandKind::NotOurs:
            return false;
        case CommandKind::Status:
            message = fmt::format(
                "{} | {}% (scale {:.2f} / base {:.1f}, snap={})",
                mConfig.enabled ? "Enabled" : "Disabled",
                mConfig.scalePercent,
                mLastScale.appliedScale,
                mLastScale.baseScale,
                mConfig.snapToInteger ? "on" : "off"
            );
            break;
        case CommandKind::SetPercent: {
            mConfig.enabled      = true;
            mConfig.scalePercent = clampPercent(*command.percent);
            save = true;
            mRefreshPending = true;
            if (mConfig.showMessages) {
                message = fmt::format("UI scale set to {}%.", mConfig.scalePercent);
            }
            break;
        }
        case CommandKind::On:
        case CommandKind::Off:
        case CommandKind::Toggle: {
            if (command.kind == CommandKind::Toggle) {
                mConfig.enabled = !mConfig.enabled;
            } else {
                mConfig.enabled = (command.kind == CommandKind::On);
            }
            save = true;
            mRefreshPending = true;
            if (mConfig.showMessages) {
                message = mConfig.enabled
                    ? fmt::format("Enabled ({}%).", mConfig.scalePercent)
                    : "Disabled (vanilla scale).";
            }
            break;
        }
        case CommandKind::SnapToggle:
        case CommandKind::SnapOn:
        case CommandKind::SnapOff: {
            if (command.kind == CommandKind::SnapToggle) {
                mConfig.snapToInteger = !mConfig.snapToInteger;
            } else {
                mConfig.snapToInteger = (command.kind == CommandKind::SnapOn);
            }
            save = true;
            mRefreshPending = true;
            if (mConfig.showMessages) {
                message = std::string("Integer snap ") + (mConfig.snapToInteger ? "ON." : "OFF.");
            }
            break;
        }
        case CommandKind::Reset:
            mConfig.enabled       = true;
            mConfig.scalePercent  = kDefaultPercent;
            mConfig.snapToInteger = false;
            save = true;
            mRefreshPending = true;
            if (mConfig.showMessages) {
                message = fmt::format("Reset to {}%.", kDefaultPercent);
            }
            break;
        case CommandKind::Reload:
            mReloadRequested = true;
            break;
        case CommandKind::Help:
            message = ".guiscale <10-100> | status | on | off | toggle | snap [on|off] | reset | reload";
            break;
        case CommandKind::Invalid:
            message = command.error;
            break;
        }

        if (save) {
            mSaveRequested = true;
        }
    }

    if (save || command.kind == CommandKind::Reload) {
        mWorkerWake.notify_one();
    }

    if (!message.empty()) {
        sendLocalMessage(message);
    }
    return true;
}

} // namespace
} // namespace gsu

LL_REGISTER_MOD(gsu::Mod, gsu::mod)
