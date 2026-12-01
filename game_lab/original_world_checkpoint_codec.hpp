// SPDX-License-Identifier: MIT
#pragma once
#include "original_world_snapshot.hpp"
#include <string_view>
namespace game_lab {
inline constexpr size_t originalWorldFileLimit=128u*1024u*1024u;
inline constexpr size_t originalWorldAllocationLimit=512u*1024u*1024u;
inline std::optional<std::string> encodeOriginalWorldCheckpoint(const OriginalWorldSnapshot&,std::string&);
inline std::optional<OriginalWorldSnapshot> decodeOriginalWorldCheckpoint(std::string_view,std::string&);
inline std::string originalWorldCheckpointValueIssue(const OriginalWorldSnapshot&);
inline bool originalWorldPersistentEqual(const OriginalWorldSnapshot&,const OriginalWorldSnapshot&,std::string&);
// Version 2 App world (v1 above stays frozen). The version is read from the header.
inline unsigned originalWorldCheckpointVersion(std::string_view);
inline std::string originalAppWorldIssue(const OriginalAppWorld&);
inline std::optional<std::string> encodeOriginalAppWorld(const OriginalAppWorld&,std::string&);
inline std::optional<OriginalAppWorld> decodeOriginalAppWorld(std::string_view,std::string&);
}
#include "original_world_checkpoint_codec.cpp"
