#include "CommandMacroMod.h"
#include <filesystem>
#include <fstream>
#include <string>
#include <pl/Input.hpp>
#include <pl/ModMenu.hpp>
#include "Assets.h"
#include "CommandSender.h"

namespace macro {

namespace {

void diag(const std::filesystem::path& dir, const std::string& line) {
 std::error_code ec;
 std::filesystem::create_directories(dir, ec);
 std::ofstream f(dir / "diagnostic.txt", std::ios::app);
 if (f) f << line << '\n';

 // The mod's own data dir above may be inside app-private storage, which a
 // non-rooted phone's file manager can't reach. Also try a couple of public
 // locations that always can, so there is at least one place this is findable.
 static const char* const kPublicCandidates[] = {
 "/storage/emulated/0/Download/CommandMacro_diagnostic.txt",
 "/storage/emulated/0/CommandMacro_diagnostic.txt",
 "/sdcard/Download/CommandMacro_diagnostic.txt",
 };
 for (const char* path : kPublicCandidates) {
 std::ofstream pf(path, std::ios::app);
 if (pf) { pf << line << '\n'; break; }
 }
}

} // namespace

CommandMacroMod& CommandMacroMod::instance() {
 static CommandMacroMod inst;
 return inst;
}

CommandMacroMod::CommandMacroMod() : mSelf(*ll::mod::NativeMod::current()) {
 diag(mSelf.getDataDir(), "constructed, id=" + std::string(mSelf.getId()) + ", modDir=" + mSelf.getModDir().string());
}

bool CommandMacroMod::load() {
 auto& self = getSelf();
 diag(self.getDataDir(), "load start");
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
 diag(self.getDataDir(), "load ok");
 return true;
}

bool CommandMacroMod::enable() {
 auto dataDir = getSelf().getDataDir();
 diag(dataDir, std::string("enable start, overlayEnabled=") + (mEngine.config().overlayEnabled ? "true" : "false") + ", sizeof(ModuleInfo)=" + std::to_string(sizeof(pl::modmenu::ModuleInfo)));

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
 .onConfigChanged([](auto&&...) {})
 .onKeybind([](auto&&...) {})
 .registerModule();

 getSelf().getLogger().info("enable: registerModule returned {}, id '{}', module '{}'", ok, getSelf().getId(), kModuleId);
 diag(dataDir, std::string("registerModule returned ") + (ok ? "true" : "false"));
 mOverlay.rebuildAndSubmit(); // push current state (handles overlayEnabled == true on load)
 diag(dataDir, "enable end");
 return ok;
}

bool CommandMacroMod::disable() {
 getSelf().getLogger().info("disable");
 diag(getSelf().getDataDir(), "disable");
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
