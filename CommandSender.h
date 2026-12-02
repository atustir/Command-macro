#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace macro {

// Sends a macro's command string to the game, the same way Uranium Client's
// "Command Hotkey" does:
//
//   1. Key callbacks (any thread) only enqueue the string.
//   2. A hook on ClientInstance::update() - which runs on the game thread -
//      drains the queue, builds a TextPacket through MinecraftPackets::createPacket,
//      writes the string into its message field and hands it to
//      ClientInstance::getPacketSender()->sendToServer().
//
// Doing the send on the game thread (not inside the key callback) is what keeps
// this from racing the game's own packet code.
//
// Nothing is hooked unless the running libminecraftpe.so has the build-id the
// offsets in GameOffsets.h were taken from - see install().
class CommandSender {
public:
    using LogFn = std::function<void(const std::string&)>;

    // The game functions the sender calls. install() fills this from GameOffsets.h;
    // bind() lets a test (or a port to another build) supply its own.
    struct GameFns {
        // returns shared_ptr<Packet>; declared with void so no game headers are needed
        std::shared_ptr<void> (*createPacket)(int packetId) = nullptr;
        void* (*getPacketSender)(void* clientInstance) = nullptr;
        void (*sendToServer)(void* packetSender, void* packet) = nullptr;
        void* (*getLocalPlayer)(void* clientInstance) = nullptr;
    };

    static CommandSender& instance();

    // Call once from CommandMacroMod::load(). Locates libminecraftpe.so, checks
    // its build-id, and hooks ClientInstance::update(). Returns true only if
    // everything succeeded; on false the mod keeps working but macros are not
    // sent, and the reason has been passed to `log`.
    bool install(LogFn log);

    // True once commands can actually be delivered.
    bool isReady() const { return mReady.load(std::memory_order_acquire); }

    // Thread-safe. Queues a command for the next game tick. Leading/trailing
    // whitespace is trimmed; an empty command is ignored. Returns false if the
    // sender is not ready, the command is empty, or the queue is full.
    bool enqueue(std::string command);

    // Drops anything still waiting (used when the mod is disabled).
    void clear();

    // --- below: called by the hook / by tests, not by normal mod code ---

    // Supplies the game functions directly and marks the sender ready.
    void bind(const GameFns& fns);

    // Runs on the game thread, once per ClientInstance::update().
    void onGameTick(void* clientInstance);

private:
    CommandSender() = default;

    bool sendText(void* clientInstance, const std::string& text);
    void say(const std::string& message);

    static constexpr std::size_t kMaxQueued = 64;

    GameFns mFns;
    LogFn mLog;
    bool mInstalled = false;
    bool mWarnedNoWorld = false;

    std::mutex mMutex;                 // guards mQueue
    std::vector<std::string> mQueue;
    std::atomic<bool> mPending{false}; // cheap "anything queued?" check for the per-tick path
    std::atomic<bool> mReady{false};
};

} // namespace macro
