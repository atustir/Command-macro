#include "CommandMacroMod.h"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <pl/Input.hpp>
#include <pl/ModMenu.hpp>
#include "Assets.h"
#include "CommandSender.h"

namespace macro {

namespace {

constexpr int kMaxTouchLogs = 6;
constexpr int kMaxKeyLogs = 4;

void diag(const std::filesystem::path& dir, const std::string& line) {
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  std::ofstream f(dir / "diagnostic.txt", std::ios::app);
  if (f) f << line << '\n';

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
  diag(mSelf.getDataDir(), std::string("---- build ") + __DATE__ + " " + __TIME__ + " ----");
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

  CommandSender::instance().install([this](const std::string& message) {
    getSelf().getLogger().info("{}", message);
  });

  // Input callbacks have no unregister API: register once here, never in enable().
  pl::input::registerKeyCallback([this](const pl::input::KeyEvent& e) {
    static std::atomic<int> sKeyLogs{0};
    if (sKeyLogs.fetch_add(1) < kMaxKeyLogs) {
      diag(getSelf().getDataDir(), "key code=" + std::to_string(e.keyCode) + " down=" + (e.isKeyDown ? "1" : "0"));
    }
    if (mOverlay.isCapturingKey()) {
      if (e.isKeyDown) mOverlay.captureKey(e.keyCode);
      return true;
    }
    onKeyEvent(e.keyCode, e.isKeyDown);
    return false;
  });

  pl::input::registerTouchCallback([this](const pl::input::TouchEvent& e) {
    static std::atomic<int> sTouchLogs{0};
    static std::atomic<bool> sResubmitted{false};
    if (e.action == 0) {
      auto& cfg = mEngine.config();
      if (sTouchLogs.fetch_add(1) < kMaxTouchLogs) {
        diag(getSelf().getDataDir(),
             "touch down x=" + std::to_string(e.x) + " y=" + std::to_string(e.y) +
             " panel=(" + std::to_string(cfg.overlayX) + "," + std::to_string(cfg.overlayY) +
             ") overlayEnabled=" + (cfg.overlayEnabled ? "true" : "false"));
      }
      if (!sResubmitted.exchange(true)) {
        mOverlay.rebuildAndSubmit();
        diag(getSelf().getDataDir(), "resubmitted draw commands on first touch");
      }
    }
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
  auto& cfg = mEngine.config();

  // One-time migration: older builds saved overlayEnabled=false, which hid the UI forever.
  if (!cfg.firstRunDone) {
    cfg.overlayEnabled = true;
    cfg.firstRunDone = true;
    mEngine.save();
  }

  diag(dataDir, std::string("enable start, overlayEnabled=") + (cfg.overlayEnabled ? "true" : "false") +
                ", sizeof(ModuleInfo)=" + std::to_string(sizeof(pl::modmenu::ModuleInfo)) +
                ", sizeof(DrawCommand)=" + std::to_string(sizeof(pl::modmenu::DrawCommand)));

  bool ok = pl::modmenu::ModuleBuilder(kModuleId, "Command Macro")
      .modId(getSelf().getId())
      .description("Custom Alt+key command macros, up to 50 slots.")
      .defaultEnabled(cfg.overlayEnabled)
      .onToggle([](std::string_view, bool enabled) {
        auto& mod = CommandMacroMod::instance();
        mod.mEngine.config().overlayEnabled = enabled;
        mod.mEngine.save();
        mod.mOverlay.rebuildAndSubmit();
        diag(mod.getSelf().getDataDir(), std::string("onToggle enabled=") + (enabled ? "true" : "false"));
      })
      .onConfigChanged([](auto&&...) {})
      .onKeybind([](auto&&...) {})
      .registerModule();

  getSelf().getLogger().info("enable: registerModule returned {}, id '{}', module '{}'", ok, getSelf().getId(), kModuleId);
  diag(dataDir, std::string("registerModule returned ") + (ok ? "true" : "false"));
  mOverlay.rebuildAndSubmit();
  diag(dataDir, "enable end");
  return ok;
}

bool CommandMacroMod::disable() {
  getSelf().getLogger().info("disable");
  diag(getSelf().getDataDir(), "disable");
  pl::modmenu::unregisterModule(kModuleId);
  CommandSender::instance().clear();
  mEngine.save();
  return true;
}

bool CommandMacroMod::unload() {
  return true;
}

void CommandMacroMod::onKeyEvent(int keyCode, bool isDown) {
  if (!mEngine.config().overlayEnabled) return;

  auto commands = mEngine.onKeyEvent(keyCode, isDown);
  if (commands.empty()) return;

  auto& sender = CommandSender::instance();
  if (!sender.isReady()) {
    getSelf().getLogger().info("Macro not sent: command sending is unavailable on this Minecraft build.");
    return;
  }
  for (auto& command : commands) {
    sender.enqueue(std::move(command));
  }
}

} // namespace macro
