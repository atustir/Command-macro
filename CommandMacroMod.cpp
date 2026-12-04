#include "CommandMacroMod.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <pl/Input.hpp>
#include <pl/ModMenu.hpp>
#include "Assets.h"
#include "CommandSender.h"

namespace macro {

namespace {

constexpr int kMaxTouchLogs = 6;
constexpr int kMaxKeyLogs = 60;
constexpr int kMaxTextLogs = 8;
constexpr int kMaxMouseLogs = 20;
constexpr int kMaxMoveLogs = 12;
constexpr const char* kShowUiKey = "showUi";
constexpr const char* kScaleKey = "uiScale";
constexpr const char* kCursorKey = "cursorMode";
constexpr const char* kToggleKey = "toggleUi";

std::atomic<bool> gAssetsOk{false};

long long msSinceStart() {
  static const auto t0 = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}

void diag(const std::filesystem::path& dir, const std::string& rawLine) {
  const std::string line = "[+" + std::to_string(msSinceStart()) + "ms] " + rawLine;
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

template <class T>
std::string asText(const T& v) {
  if constexpr (std::is_convertible_v<const T&, std::string_view>) {
    return std::string(std::string_view(v));
  } else {
    return std::to_string(v);
  }
}

bool registerAssets(const std::filesystem::path& dir, const char* when) {
  std::string failed;
  const bool ok = assets::registerAll(&failed);
  diag(dir, std::string("registerAll(") + when + ") returned " + (ok ? "true" : "false") +
            (failed.empty() ? std::string() : ", failed: " + failed));
  return ok;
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

  registerAssets(self.getDataDir(), "load");

  CommandSender::instance().install([this](const std::string& message) {
    getSelf().getLogger().info("{}", message);
    diag(getSelf().getDataDir(), message);
  });
  diag(self.getDataDir(), std::string("sender ready=") + (CommandSender::instance().isReady() ? "true" : "false"));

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
    if (mOverlay.isEditing()) return mOverlay.onEditKey(e);
    onKeyEvent(e.keyCode, e.isKeyDown);
    return false;
  });

  pl::input::registerTouchCallback([this](const pl::input::TouchEvent& e) {
    static std::atomic<int> sTouchLogs{0};
    static std::atomic<bool> sResubmitted{false};
    static std::atomic<int> sMoveLogs{0};
    if (e.action == 2 && sMoveLogs.fetch_add(1) < kMaxMoveLogs) {
      diag(getSelf().getDataDir(), "touch move x=" + std::to_string(e.x) + " y=" + std::to_string(e.y));
    }
    if (e.action == 0) {
      auto& cfg = mEngine.config();
      if (sTouchLogs.fetch_add(1) < kMaxTouchLogs) {
        diag(getSelf().getDataDir(),
             "touch down x=" + std::to_string(e.x) + " y=" + std::to_string(e.y) +
             " panel=(" + std::to_string(cfg.overlayX) + "," + std::to_string(cfg.overlayY) +
             ") overlayEnabled=" + (cfg.overlayEnabled ? "true" : "false"));
      }
      if (!sResubmitted.exchange(true)) {
        if (!gAssetsOk) gAssetsOk = registerAssets(getSelf().getDataDir(), "first touch retry");
        mOverlay.rebuildAndSubmit();
        diag(getSelf().getDataDir(), "resubmitted draw commands on first touch");
      }
    }
    return mOverlay.onTouch(e);
  });

  pl::input::registerTextInputCallback([this](const pl::input::TextInputEvent& e) {
    if (!mOverlay.isEditing()) return false;
    static std::atomic<int> sTextLogs{0};
    if (sTextLogs.fetch_add(1) < kMaxTextLogs) {
      diag(getSelf().getDataDir(), "text input '" + std::string(e.text) + "'");
    }
    mOverlay.onTextInput(std::string(e.text));
    return true;
  });

  pl::input::registerMouseCallback([this](const pl::input::MouseEvent& e) {
    static std::atomic<int> sMouseLogs{0};
    if (sMouseLogs.fetch_add(1) < kMaxMouseLogs) {
      diag(getSelf().getDataDir(), "mouse button=" + std::to_string(e.button) + " down=" + (e.isDown ? "1" : "0"));
    }
    return mOverlay.onMouseButton(e.button, e.isDown);
  });

  self.getLogger().info("load ok, mod id '{}'", self.getId());
  diag(self.getDataDir(), "load ok");
  return true;
}

bool CommandMacroMod::enable() {
  auto dataDir = getSelf().getDataDir();
  auto& cfg = mEngine.config();

  if (!cfg.firstRunDone) {
    cfg.firstRunDone = true;
    cfg.overlayEnabled = true;
    mEngine.save();
  }

  diag(dataDir, std::string("enable start, overlayEnabled=") + (cfg.overlayEnabled ? "true" : "false") +
                ", sizeof(ModuleInfo)=" + std::to_string(sizeof(pl::modmenu::ModuleInfo)) +
                ", sizeof(DrawCommand)=" + std::to_string(sizeof(pl::modmenu::DrawCommand)));

  gAssetsOk = registerAssets(dataDir, "enable");

  bool ok = pl::modmenu::ModuleBuilder(kModuleId, "Command Macro")
      .modId(getSelf().getId())
      .description("Custom Alt+key command macros, up to 50 slots.")
      .defaultEnabled(cfg.overlayEnabled)
      .config(kShowUiKey, "Show editor", pl::modmenu::ConfigType::Toggle, cfg.overlayEnabled ? "true" : "false", "", "")
      .config(kCursorKey, "Mouse cursor mode", pl::modmenu::ConfigType::Toggle, cfg.cursorMode ? "true" : "false", "", "")
      .config(kToggleKey, "Toggle editor key", pl::modmenu::ConfigType::Keybind, "", "", "")
      .config(kScaleKey, "UI size (%)", pl::modmenu::ConfigType::SliderInt, std::to_string(cfg.uiScalePercent), "100", "350")
      .onToggle([](std::string_view moduleId, bool enabled) {
        auto& mod = CommandMacroMod::instance();
        diag(mod.getSelf().getDataDir(), "onToggle module=" + std::string(moduleId) + " enabled=" + (enabled ? "true" : "false"));
        mod.mEngine.config().overlayEnabled = enabled;
        mod.mEngine.save();
        mod.mOverlay.rebuildAndSubmit();
      })
      .onConfigChanged([](auto&&, auto&& key, auto&& value) {
        auto& mod = CommandMacroMod::instance();
        const std::string k = asText(key);
        const std::string v = asText(value);
        diag(mod.getSelf().getDataDir(), "onConfigChanged key=" + k + " value=" + v);
        auto& c = mod.mEngine.config();
        const bool on = (v == "true" || v == "1");
        if (k == kShowUiKey) {
          c.overlayEnabled = on;
          pl::modmenu::setModuleEnabled(kModuleId, on);
        } else if (k == kCursorKey) {
          c.cursorMode = on;
        } else if (k == kScaleKey) {
          try { c.uiScalePercent = std::clamp(std::stoi(v), 100, 350); } catch (...) { return; }
        } else {
          return;
        }
        mod.mEngine.save();
        mod.mOverlay.rebuildAndSubmit();
      })
      .onKeybind([](auto&&... args) {
        if constexpr (sizeof...(args) == 3) {
          auto t = std::forward_as_tuple(args...);
          const std::string k = asText(std::get<1>(t));
          const bool down = static_cast<bool>(std::get<2>(t));
          auto& mod = CommandMacroMod::instance();
          diag(mod.getSelf().getDataDir(), "onKeybind key=" + k + " down=" + (down ? "1" : "0"));
          if (!down || k != kToggleKey) return;
          auto& c = mod.mEngine.config();
          c.overlayEnabled = !c.overlayEnabled;
          pl::modmenu::setModuleEnabled(kModuleId, c.overlayEnabled);
          mod.mEngine.save();
          mod.mOverlay.rebuildAndSubmit();
        }
      })
      .registerModule();

  getSelf().getLogger().info("enable: registerModule returned {}, id '{}', module '{}'", ok, getSelf().getId(), kModuleId);
  diag(dataDir, std::string("registerModule returned ") + (ok ? "true" : "false"));
  pl::modmenu::setModuleEnabled(kModuleId, cfg.overlayEnabled);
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
  auto commands = mEngine.onKeyEvent(keyCode, isDown);
  if (commands.empty()) return;

  auto& sender = CommandSender::instance();
  diag(getSelf().getDataDir(), "macro matched key=" + std::to_string(keyCode) + " commands=" +
       std::to_string(commands.size()) + " senderReady=" + (sender.isReady() ? "true" : "false"));
  if (!sender.isReady()) {
    getSelf().getLogger().info("Macro not sent: command sending is unavailable on this Minecraft build.");
    return;
  }
  for (auto& command : commands) {
    const std::string shown = command;
    const bool queued = sender.enqueue(std::move(command));
    diag(getSelf().getDataDir(), "enqueue '" + shown + "' -> " + (queued ? "queued" : "rejected"));
  }
}

} // namespace macro
