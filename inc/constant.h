//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// the sides of the game the way the bot numbers them (the axis go first, as the indexes of the practice and of the team data)
namespace bot {

enum class Team : int32_t {
  Axis = 0,
  Allies,
  Spectator,
  Unassigned,
  Invalid = -1,
  Num = Spectator,
};
YSTL_ENABLE_ENUM_ARITHMETIC (Team);

// the sides the way the game numbers them (pev->team, the jointeam command, the team arguments of the commands and of the natives)
enum class GameTeam : int32_t {
  Unassigned = 0,
  Allies = 1,
  Axis = 2,
  Spectator = 3,
  Any = 5,
  Invalid = -1,
};

// personalities defines
enum class Personality : int32_t {
  Normal = 0,
  Rusher,
  Careful,
  Invalid = -1
};

// bot difficulties
enum class Difficulty : int32_t {
  Noob,
  Easy,
  Normal,
  Hard,
  Expert,
  Invalid = -1
};
YSTL_ENABLE_ENUM_ARITHMETIC (Difficulty);

constexpr auto kInfiniteDistance = 9999999.0f;
constexpr auto kInvalidLightLevel = kInfiniteDistance;
constexpr float kPlayerJumpTakeoff = 268.0f; // engine jump takeoff speed, ~45u height at 800 gravity

// minimal configuration file version accepted by the bot (older configs are rejected before parsing)
constexpr auto kMinimalConfigVersionMajor = 4;
constexpr auto kMinimalConfigVersionMinor = 7;
constexpr auto kBotThinkInterval = 1.0f / 40.0f;
constexpr auto kBotFullThinkInterval = 1.0f / 10.0f;
constexpr auto kSprayDistance = 272.0f;
constexpr auto kSprayDistanceX2 = kSprayDistance * 2;
constexpr auto kGrenadeDamageRadius = 385.0f;
constexpr auto kViewFrameUpdate = 1.0f / 25.0f;
constexpr auto kMinMovedDistance = ystl::sqrf (2.0f);
constexpr auto kStuckMaxDuration = 0.75f;
constexpr auto kStuckLatchDuration = 0.5f;
constexpr auto kStuckSpeedThreshold = 60.0f; // rolling speed under this while wanting to move counts as stuck
constexpr auto kStuckUnstuckDistance = 75.0f; // crawl this far from the stuck spot to clear the state
constexpr auto kAvoidStallTime = 0.4f; // pinned under avoidance this long, terrain probing takes over
constexpr auto kAvoidQueueTimeout = 2.0f; // queued behind a hindrance in a choke this long, back out
constexpr auto kAvoidYieldTime = 0.5f; // back out window once a queued bot yields
constexpr auto kCopyGoalRepath = 1.0f; // minimum gap between goal-copy repaths while stuck with a hindrance
constexpr auto kAimDriftYawDeg = 2.0f; // idle view drift, yaw amplitude in degrees
constexpr auto kAimDriftPitchDeg = 2.0f; // idle view drift, pitch amplitude in degrees
constexpr auto kAimDriftYawRate = 33.0f; // idle yaw drift speed, degrees per second
constexpr auto kAimDriftPitchRate = 13.0f; // idle pitch drift speed, degrees per second
constexpr auto kInfiniteDistanceLong = static_cast<int> (kInfiniteDistance);
constexpr auto kNumCollisionResponses = 4;
constexpr auto kGameMaxPlayers = 32;
constexpr auto kInvalidNodeIndex = -1;
constexpr auto kConfigExtension = "cfg";

} // namespace bot
