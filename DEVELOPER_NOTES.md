# Command Macro mod - v3 (command sending implemented)

Your Freecam.zip let me confirm the real SDK instead of guessing. `libFreecam.so`
only imports three `pl::` symbols (`pl::memory::hook`, `pl::memory::resolveSignatures`,
`pl::modmenu::registerModule`), and its manifest.json showed the real field
names. Combined with LeviMC's current official docs, here's what's **confirmed
real**, with sources:

- Lifecycle: `PL_REGISTER_MOD(Type, Type::instance())`, `ll::mod::NativeMod::current()`,
  `getSelf()`, `load()/enable()/disable()/unload()` - https://levimc.org/LeviLamina/developer_guides/android/api/mod/
- Input: `pl::input::registerKeyCallback/registerTouchCallback/registerTextInputCallback`,
  `showKeyboard()` - https://levimc.org/LeviLamina/developer_guides/android/api/input/
  (note: **no unregister API** - register once in `load()`, which this mod does)
- Mod Menu + HUD overlay: `pl::modmenu::ModuleBuilder`, `DrawCommand`,
  `submitDrawCommands()`, `registerImage()`/`registerFont()` -
  https://levimc.org/LeviLamina/developer_guides/android/api/mod_menu/
- Config: `pl::config::ConfigFile<T>` over a plain struct -
  official tutorial at https://levimc.org/tutorials/develop/first-android-mod/
- The real build setup: https://github.com/QYCottage/levilauncher-android-mod-template
  (fetches the real SDK, https://github.com/LiteLDev/preloader-android, automatically)

## What changed from the first draft
Everything. The first draft invented a `pl::input`/`pl::render`/`pl::game`
API shape that doesn't exist. This version uses only the calls above, so the
touch-drag, scrolling, tap-to-rebind, tap-to-edit (via the real soft-keyboard
text-input callback), and the overlay panel itself (drawn with
`submitDrawCommands`, not a fictitious `drawRect`/`drawText`) are built on
real, documented API.

## How commands are sent (new in v3)
Found by reading Uranium Client 3.1.9's "Command Hotkey" (`libUraniumClient.so`
is not stripped, so its symbols and strings are readable). It works like this,
and so does this mod (`src/mod/CommandSender.{h,cpp}`):

1. Key callbacks only **enqueue** the command string (any thread).
2. A hook on `ClientInstance::update()` (runs on the game thread) drains the queue:
   `MinecraftPackets::createPacket(9)` -> a `TextPacket`; the command is written
   into its message `std::string` (offset `0x90`); then
   `ClientInstance::getPacketSender()->sendToServer(packet)`.
3. Nothing is sent while there is no local player (main menu), and queued commands
   are dropped rather than replayed later.

Uranium doesn't set a text type or author on the packet, and neither does this mod,
so behaviour should match Uranium's Command Hotkey on the same server. Write the
command exactly as you would in chat, starting with `/`.

### Build lock (important)
The five function addresses in `src/mod/GameOffsets.h` are plain offsets into
`libminecraftpe.so`, valid for **one build only**: GNU build-id
`e96ddd68541814923c35460f8b99f27a66c51232` (Minecraft Bedrock 1.26.66, arm64 - the
build Uranium 3.1.9 targets). At startup the mod reads the running library's build-id:

- match: hooks `ClientInstance::update`, macros work;
- no match: **hooks nothing** (the game is untouched), logs the actual build-id next
  to the expected one, and macros are not sent. The overlay/config still work.

To support another Minecraft build, locate those five functions in that build's
`libminecraftpe.so` and update the build-id + constants in `GameOffsets.h`.
Re-verified `pl::memory::hook`'s real signature from Uranium's imports:
`int pl::memory::hook(void* target, void* detour, void** original, HookPriority)`,
0 = success (Normal = 200).

Credit: the function locations come from the Uranium Client author's work.

## Still assumptions, lower risk
- `pl::config::ConfigFile<T>`'s exact constructor - `MacroEngine::load()` guesses
  `std::make_unique<pl::config::ConfigFile<T>>(path)`; the docs only confirmed
  `->value()` access. One line to fix if wrong.
- `DrawCommand`'s text-related fields beyond `.fontId` (I used `.text`) -
  confirmed field names were `x,y,w,h,imageId,fontId`; check `<pl/ModMenu.hpp>`
  for the rest.
- `registerFont()` needs real `.ttf` bytes, which I can't generate - see the
  TODO in `Assets.cpp`.

## Build
Start from the template repo above rather than a from-scratch CMake setup:
clone `levilauncher-android-mod-template`, set the `MOD_*` variables in its
`CMakeLists.txt`, then drop these files into its `src/mod/` (replacing
`MyMod.h/.cpp`, `Config.h/.cpp`) and point `src/main.cpp` at
`macro::CommandMacroMod` as shown here. v3 adds `CommandSender.cpp` - **re-run
CMake's configure step** so a file-globbing CMakeLists picks it up. `scripts/package.ps1 -Abi arm64-v8a`
builds the `.levipack` the same way your freecam one was built.
