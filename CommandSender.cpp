#include "CommandSender.h"
#include <cstdint>
#include <cstring>
#include <link.h>
#include <type_traits>
#include <utility>
#include <pl/memory/Hook.hpp>
#include "GameOffsets.h"

#ifndef NT_GNU_BUILD_ID
#define NT_GNU_BUILD_ID 3
#endif

namespace macro {

namespace {

// ---- locating libminecraftpe.so and reading its GNU build-id ---------------

struct ModuleInfo {
    bool found = false;
    std::uintptr_t base = 0; // load bias: address = base + RVA
    std::string buildId;     // lowercase hex, empty if the note was not found
};

std::string toHex(const unsigned char* bytes, std::size_t n) {
    static const char* kDigits = "0123456789abcdef";
    std::string out;
    out.reserve(n * 2);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(kDigits[bytes[i] >> 4]);
        out.push_back(kDigits[bytes[i] & 0xF]);
    }
    return out;
}

int phdrCallback(dl_phdr_info* info, std::size_t, void* user) {
    auto* out = static_cast<ModuleInfo*>(user);
    if (!info->dlpi_name || !std::strstr(info->dlpi_name, "libminecraftpe.so")) return 0;

    out->found = true;
    out->base = static_cast<std::uintptr_t>(info->dlpi_addr);

    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_NOTE) continue;

        const auto* p = reinterpret_cast<const unsigned char*>(out->base + ph.p_vaddr);
        const auto* end = p + ph.p_memsz;
        while (p + 12 <= end) {
            std::uint32_t nameSize = 0, descSize = 0, type = 0;
            std::memcpy(&nameSize, p, 4);
            std::memcpy(&descSize, p + 4, 4);
            std::memcpy(&type, p + 8, 4);
            const unsigned char* name = p + 12;
            const unsigned char* desc = name + ((nameSize + 3u) & ~3u);
            const unsigned char* next = desc + ((descSize + 3u) & ~3u);
            if (next > end) break;
            if (type == NT_GNU_BUILD_ID && nameSize == 4 && std::memcmp(name, "GNU", 4) == 0) {
                out->buildId = toHex(desc, descSize);
                return 1;
            }
            p = next;
        }
    }
    return 1; // module seen; stop iterating
}

// ---- the hook --------------------------------------------------------------

using ClientUpdateFn = bool (*)(void* clientInstance, bool flag);

// Written by pl::memory::hook() with a pointer to the original function.
void* gOriginalClientUpdate = nullptr;

bool detourClientUpdate(void* clientInstance, bool flag) {
    CommandSender::instance().onGameTick(clientInstance);
    auto original = reinterpret_cast<ClientUpdateFn>(gOriginalClientUpdate);
    return original ? original(clientInstance, flag) : false;
}

// pl::memory::hook() returns an int status in Uranium's use of it (0 = ok); this
// also compiles if the SDK header declares it as void or bool.
template <class F>
int callHook(F&& f) {
    if constexpr (std::is_void_v<std::invoke_result_t<F>>) {
        f();
        return 0;
    } else {
        return static_cast<int>(f());
    }
}

// Same sanity test Uranium applies to the PacketSender pointer before using it:
// non-null, inside the user-space address range (top tag byte and low 16 bits ignored).
bool plausiblePointer(const void* p) {
    const auto v = reinterpret_cast<std::uintptr_t>(p);
    return v != 0 && ((v & 0x00ffffffffff0000ULL) - 0x10000ULL) <= 0x7ffffffeffffULL;
}

std::string trimmed(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

} // namespace

CommandSender& CommandSender::instance() {
    static CommandSender inst;
    return inst;
}

void CommandSender::say(const std::string& message) {
    if (mLog) mLog("[CommandSender] " + message);
}

bool CommandSender::install(LogFn log) {
    mLog = std::move(log);
    if (mInstalled) return isReady();
    mInstalled = true; // a failed attempt is not retried - hooks must be installed at most once

    ModuleInfo mod;
    dl_iterate_phdr(&phdrCallback, &mod);
    if (!mod.found) {
        say("libminecraftpe.so is not loaded - macros will not be sent.");
        return false;
    }
    if (mod.buildId != game::kExpectedBuildId) {
        say("Unsupported Minecraft build: libminecraftpe.so build-id is '" +
            (mod.buildId.empty() ? std::string("<not found>") : mod.buildId) +
            "', but the command offsets in GameOffsets.h are for '" + game::kExpectedBuildId +
            "' (" + game::kExpectedBuildNote + "). Macros will NOT be sent. "
            "Nothing was hooked, so the game is unaffected.");
        return false;
    }

    GameFns fns;
    fns.createPacket   = reinterpret_cast<decltype(fns.createPacket)>(mod.base + game::kRvaMinecraftPacketsCreate);
    fns.getPacketSender = reinterpret_cast<decltype(fns.getPacketSender)>(mod.base + game::kRvaClientGetPacketSender);
    fns.sendToServer   = reinterpret_cast<decltype(fns.sendToServer)>(mod.base + game::kRvaLoopbackSendToServer);
    fns.getLocalPlayer = reinterpret_cast<decltype(fns.getLocalPlayer)>(mod.base + game::kRvaClientGetLocalPlayer);

    void* target = reinterpret_cast<void*>(mod.base + game::kRvaClientInstanceUpdate);
    void* detour = reinterpret_cast<void*>(&detourClientUpdate);

    // Bind the functions first so the very first tick after the hook goes live is already safe.
    mFns = fns;
    const int rc = callHook([&] {
        return pl::memory::hook(target, detour, &gOriginalClientUpdate, pl::memory::HookPriority::Normal);
    });
    if (rc != 0 || gOriginalClientUpdate == nullptr) {
        mFns = GameFns{};
        say("Hooking ClientInstance::update failed (status " + std::to_string(rc) +
            ") - macros will not be sent.");
        return false;
    }

    mReady.store(true, std::memory_order_release);
    say(std::string("Ready: ") + game::kExpectedBuildNote + ", build-id matched.");
    return true;
}

void CommandSender::bind(const GameFns& fns) {
    mFns = fns;
    mReady.store(fns.createPacket && fns.getPacketSender && fns.sendToServer && fns.getLocalPlayer,
                 std::memory_order_release);
}

bool CommandSender::enqueue(std::string command) {
    if (!isReady()) return false;
    command = trimmed(command);
    if (command.empty()) return false;

    std::lock_guard<std::mutex> lock(mMutex);
    if (mQueue.size() >= kMaxQueued) return false;
    mQueue.push_back(std::move(command));
    mPending.store(true, std::memory_order_release);
    return true;
}

void CommandSender::clear() {
    std::lock_guard<std::mutex> lock(mMutex);
    mQueue.clear();
    mPending.store(false, std::memory_order_release);
}

void CommandSender::onGameTick(void* clientInstance) {
    // Per-tick fast path: one relaxed-cost atomic load when nothing is queued.
    if (!mPending.load(std::memory_order_acquire)) return;

    std::vector<std::string> batch;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        batch.swap(mQueue);
        mPending.store(false, std::memory_order_release);
    }

    // This runs inside the game's own update call - nothing may escape it.
    try {
        if (!isReady() || !clientInstance) return;

        // Outside a world there is no player to send for. Drop the batch rather than
        // keeping it, so a stale command can't fire later when a world is entered.
        if (!mFns.getLocalPlayer(clientInstance)) {
            if (!mWarnedNoWorld) {
                say("Macro ignored: not in a world.");
                mWarnedNoWorld = true;
            }
            return;
        }
        mWarnedNoWorld = false;

        for (const auto& command : batch) {
            if (!sendText(clientInstance, command)) say("Failed to send: " + command);
        }
    } catch (...) {
    }
}

bool CommandSender::sendText(void* clientInstance, const std::string& text) {
    std::shared_ptr<void> packet = mFns.createPacket(game::kTextPacketId);
    if (!packet) return false;

    // Same as Uranium: the TextPacket's message is a std::string at a fixed offset,
    // and nothing else in the packet is touched.
    auto* message = reinterpret_cast<std::string*>(static_cast<char*>(packet.get()) +
                                                   game::kTextPacketMessageOffset);
    *message = text;

    void* sender = mFns.getPacketSender(clientInstance);
    if (!plausiblePointer(sender)) return false;

    mFns.sendToServer(sender, packet.get());
    return true; // `packet` (shared_ptr from the game's own control block) releases here
}

} // namespace macro
