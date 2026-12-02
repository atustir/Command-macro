#pragma once
#include <cstddef>
#include <cstdint>

namespace macro::game {

// ---------------------------------------------------------------------------
// Everything in this header is valid for exactly ONE libminecraftpe.so build.
//
// Where these numbers come from: they were read out of Uranium Client 3.1.9
// (libUraniumClient.so, built for Minecraft Bedrock 1.26.66, Android arm64),
// whose "Command Hotkey" feature does the same job as this mod. Uranium
// resolves each game function as   <load bias of libminecraftpe.so> + RVA,
// and only does so when the module's GNU build-id equals kExpectedBuildId.
// This mod uses the same rule: CommandSender::install() refuses to hook
// anything when the build-id differs, because calling a wrong address inside
// the game would crash it instead of failing politely.
//
// To support another Minecraft build: read that build's build-id (the mod logs
// it at startup), find the five functions below in that libminecraftpe.so, and
// replace the constants. Nothing else in the mod needs to change.
// (Credit for locating these functions on 1.26.66 goes to the Uranium Client
// author - please keep that in mind when you share this mod.)
// ---------------------------------------------------------------------------

inline constexpr const char* kExpectedBuildId = "e96ddd68541814923c35460f8b99f27a66c51232";
inline constexpr const char* kExpectedBuildNote = "Minecraft Bedrock 1.26.66 (Android arm64)";

// RVA = offset from the module's load bias (dl_phdr_info::dlpi_addr).
inline constexpr std::uintptr_t kRvaClientInstanceUpdate   = 0x09b7b418; // ClientInstance::update(bool)  - runs on the game thread, hooked
inline constexpr std::uintptr_t kRvaClientGetLocalPlayer   = 0x09b7f7b0; // ClientInstance::getLocalPlayer()  - null outside a world
inline constexpr std::uintptr_t kRvaClientGetPacketSender  = 0x09b95064; // ClientInstance::getPacketSender()
inline constexpr std::uintptr_t kRvaLoopbackSendToServer   = 0x0cc8a13c; // LoopbackPacketSender::sendToServer(Packet&)
inline constexpr std::uintptr_t kRvaMinecraftPacketsCreate = 0x0cc2d854; // MinecraftPackets::createPacket(MinecraftPacketIds)

// MinecraftPacketIds::Text
inline constexpr int kTextPacketId = 9;
// Byte offset of TextPacket's `std::string` message field inside the packet object.
inline constexpr std::size_t kTextPacketMessageOffset = 0x90;

} // namespace macro::game
