#include "CommandMacroMod.h"
#include <filesystem>
#include <pl/Input.hpp>
#include <pl/ModMenu.hpp>
#include "Assets.h"
#include "CommandSender.h"

namespace macro {

CommandMacroMod& CommandMacroMod::instance() {
    static CommandMacroMod inst;
    return inst;
}

CommandMacroMod::CommandMacroMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool CommandMacroMod::load() {
    auto& self = getSelf();
    std::error_code ec;
    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (!mEngine.load(self.getConfigDir() / "config.json")) {
        self.getLogger().warn("Could not read or write config.json - using default settings.");
    }

    if (!assets::registerAll()) {
        self.getLogger().info("Failed to register one or more overlay images");
    }

    // Hooks the game's per-tick update so macro commands can be sent from the game
    // thread (see CommandSender.h). Installed once, here, for the same reason the
    // input callbacks below are: hooks can't be cleanly re-registered. If the running
    // Minecraft build isn't the one GameOffsets.h was made for, nothing is hooked, the
    // reason is logged, and the rest of the mod (UI, config) still works.
    CommandSender::instance().install([this](const std::string& message) {
        getSelf().getLogger().info("{}", message);
    });

    // Input API docs: "There is currently no unregister API. Register
    // callbacks once per process" - so these are registered here in load()
    // (which runs once), not in enable() (which can run again if the user
    // re-enables the mod without a full process restart). Everything is
    // gated internally by config().overlayEnabled / capture state instead.
    pl::input::registerKeyCallback([this](const pl::input::KeyEvent& e) {
        if (mOverlay.isCapturingKey()) {
            if (e.isKeyDown) mOverlay.captureKey(e.keyCode);
            return true; // swallow all input while capturing a new keybind
        }
        onKeyEvent(e.keyCode, e.isKeyDown);
        return false; // see onKeyEvent() for the consume-vs-pass-through logic
    });

    pl::input::registerTouchCallback([this](const pl::input::TouchEvent& e) {
        return mOverlay.onTouch(e);
    });

    pl::input::registerTextInputCallback([this](const pl::input::TextInputEvent& e) {
        if (mOverlay.isAwaitingText()) {
            mOverlay.onTextCommitted(e.text);
            return true;
        }
        return false;
    });

    self.getLogger().info("load ok, mod id '{}'", self.getId());

    return true;
}

bool CommandMacroMod::enable() {
    bool ok = pl::modmenu::ModuleBuilder(kModuleId, "Command Macro")
                  .modId(getSelf().getId())
                  .description("Custom Alt+key command macros, up to 50 slots.")
                  .defaultEnabled(mEngine.config().overlayEnabled)
                  .onToggle([](std::string_view, bool enabled) {
                      auto& mod = CommandMacroMod::instance();
                      mod.mEngine.config().overlayEnabled = enabled;
                      mod.mEngine.save();
                      mod.mOverlay.rebuildAndSubmit();
                  })
                  .registerModule();

    getSelf().getLogger().info("enable: registerModule returned {}, id '{}', module '{}'", ok, getSelf().getId(), kModuleId);
    mOverlay.rebuildAndSubmit(); // push current state (handles overlayEnabled == true on load)
    return ok;
}

bool CommandMacroMod::disable() {
    getSelf().getLogger().info("disable");
    pl::modmenu::unregisterModule(kModuleId);
    CommandSender::instance().clear(); // don't let a queued command fire after the mod is disabled
    mEngine.save();
    return true;
}

bool CommandMacroMod::unload() {
    return true;
}

void CommandMacroMod::onKeyEvent(int keyCode, bool isDown) {
    if (!mEngine.config().overlayEnabled) return; // UI hidden -> macros inert too

    auto commands = mEngine.onKeyEvent(keyCode, isDown);
    if (commands.empty()) return;

    auto& sender = CommandSender::instance();
    if (!sender.isReady()) {
        // The reason was logged once at startup (see load()).
        getSelf().getLogger().info("Macro not sent: command sending is unavailable on this Minecraft build.");
        return;
    }
    // Queued here (input thread), actually sent on the next game tick (game thread).
    for (auto& command : commands) {
        sender.enqueue(std::move(command));
    }
}

} // namespace macro

