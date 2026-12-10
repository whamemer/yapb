//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// external
#include <ystl/ystl.h>

#include <linkage/goldsrc.h>
#include <linkage/metamod.h>
#include <linkage/physint.h>

// plugin (amxx module) overrides for a bot
namespace bot {

struct Overrides {
  bool allow_move { true }; // movement allowed, false freezes the bot
  bool simulate { true }; // simulation allowed, false suspends all bot ticks
  ystl::Vector look_at {}; // forced look target, empty means ai decides
};

// forwards
class Bot;
class Graph;
class Manager;
class TickManager;

} // namespace bot

#include "constant.h"
#include "product.h"
#include "module.h"

#include "chatlib.h"
#include "speech.h"
#include "trace.h"
#include "manager.h"
#include "weapons.h"
#include "dod.h"

#include "sounds.h"
#include "config.h"

#include "engine.h"
#include "rehlds.h"

#include "graph.h"
#include "vision.h"
#include "control.h"
#include "debug.h"

#include "clients.h"

#include "behavior.h"
#include "combat.h"
#include "navigate.h"
#include "tasks.h"

#include "support.h"
#include "hooks.h"
#include "message.h"
#include "cvars.h"
#include "planner.h"
#include "storage.h"
#include "analyze.h"
#include "fakeping.h"

namespace bot {

// main bot class
class Bot final : public WeaponsData,
                  public CombatData,
                  public NavigateData,
                  public VisionData,
                  public TasksData,
                  public ChatData,
                  public BehaviorData,
                  public ystl::InlineListNode<Bot> {
public:
  friend class Manager;
  friend class TickManager;
  friend class Practice;
  friend class DebugPanel;
  friend class Module;

  friend struct NavigateHook;
  friend struct ChatHook;
  friend struct BehaviorHook;
  friend struct CombatHook;
  friend struct VisionHook;
  friend struct TasksHook;
  friend struct WeaponsHook;
  friend struct ManagerHook; // test-only accessor (defined in tests/, no production code)

private:
  ystl::RWrand rg {}; // all bots has own rng

  // weapon selection and purchasing
private:
  // combat and enemy detection
private:
  // count number of enemies within radius of origin
  int NumEnemiesNear (const ystl::Vector &origin, const float radius) const;

  // count number of friendly players within radius of origin
  int NumFriendsNear (const ystl::Vector &origin, const float radius) const;

  // calculate entity scale factor for hitbox adjustment
  float CalculateScaleFactor (edict_t *ent) const;

  // check if current enemy poses a threat
  bool IsEnemyThreat ();

  // check if bot has clear line of sight to enemy
  bool SeesEnemy (edict_t *player);

  // react to newly spotted enemy
  bool ReactOnEnemy ();

  // check if bot has any weapons available
  bool HasAnyWeapons () const;

  // check if bot has any ammo for weapons
  bool HasAnyAmmo ();

  // check if bot is using knife only mode
  bool IsKnifeMode ();

  // check if bot should pause firing at distance
  bool NeedToPauseFiring (float distance);

  // lookup and track visible enemies
  bool LookupEnemies ();

  // how threatening an enemy is (closer, shooting, sniper, wounded)
  float EngagementScore (edict_t *enemy) const;

  // how many living teammates are already engaging this enemy
  int TeammatesEngaging (edict_t *enemy) const;

  // true when joining a teammate's target beats keeping our own
  bool ShouldSwitchFocus (edict_t *current, edict_t *candidate) const;

  // true when a living enemy is much closer than the given distance
  bool HasCloserThreat (float current_distance) const;

  // check if enemy is hiding behind cover
  bool IsEnemyHidden (edict_t *enemy);

  // check if enemy has god mode or invincibility
  bool IsEnemyInvincible (edict_t *enemy);

  // check if enemy has notarget flag set
  bool IsEnemyNoTarget (edict_t *enemy);

  // check if enemy is standing in dark area
  bool IsEnemyInDarkArea (edict_t *enemy) const;

  // throttled dark area check
  bool IsEnemyInDarkAreaCached (edict_t *enemy);

  // check if teammate is blocking line of fire
  bool IsFriendInLineOfFire (float distance) const;

  // check if multiple enemies are grouped together
  bool IsGroupOfEnemies (const ystl::Vector &location, float radius = 768.0f);

  // check if enemy is within visible sight cone
  bool IsEnemyInSight (ystl::Vector &end_pos);

  // check if enemy is close enough to notice
  bool IsEnemyNoticeable (float range);

  // how long the bot keeps tracking an enemy after losing sight
  float EnemyMemorySpan () const;

  // advance the noticing meter for a visible player and report whether it is filled
  bool IsEnemyNoticed (edict_t *player);

  // noticing speed per second for a visible player, from distance, motion, cover and skill
  float NoticeRate (edict_t *player);

  // aim focus error: grows while the target sweeps across the view, fades while it rests
  ystl::Vector GetAimFocusOffset (edict_t *target, float distance);

  // check if body parts are visible for aiming
  bool CheckBodyParts (edict_t *target);

  // check body part visibility using offset method
  bool CheckBodyPartsWithOffsets (edict_t *target);

  // check body part visibility using hitbox method
  bool CheckBodyPartsWithHitboxes (edict_t *target);

  // combat actions and firing
private:
  // check if weapon needs reloading and reload
  void CheckReload ();

  // day of defeat weapons (src/dod.cpp): the firing, the choice of the weapon for the distance, the reload
  void DodIdleWeapon ();
  void DodTrackDamage ();
  void DodGrenade ();
  void DodAvoidGrenade ();
  void DodSprint ();
  void DodProne ();
  int DodPickClass (int exclude) const;
  void DodSetClass (int index);
  void DodJoinClass ();
  void DodClassTick ();
  int DodFindGoal ();
  int DodPointGoal (const DodPoint &point, bool spread);
  int DodGoalFor (int index, bool defend, bool spread, int fetch = -1);
  bool DodShootsAt (const DodPoint &point); // the bot takes the point a breakable gives away by shooting it (a launcher with nothing carried, or no other way)
  int DodDestroyGoal (int destroy, bool spread);
  int DodObjectGoal (int index, bool spread);
  bool DodDestroyStep ();
  bool DodObjectStep ();
  void DodTrackObjects ();
  int DodRoleGoal ();
  int DodGuardSpot (int own, int side); // a free guard spot of the annotation within 1024 units of the own point (sturmbot), its node
  int DodFrontGoal (int side); // the place in front of the foremost point of the side, on the way of the enemy (the defence when nothing is left to take)
  void DodTrackProgress ();
  void DodTrackTurns ();
  void DodNewRouteTaste ();
  bool DodLimitDeployedView ();
  ystl::String DodPurpose ();
  bool DodReachable (int node);
  bool DodObjectiveReached ();
  bool DodPointTaken ();
  void DodObjectivePriority (float &attack, float &hunt, float &pickup);
  int DodGrenadeId () const;
  bool DodGrenadeAim (const ystl::Vector &target, ystl::Vector &point) const;
  void SelectDodWeapon (int id);
  int DodChooseWeapon (float distance) const;
  int DodOwnedOfRole (DodRole role) const;

  // the difficulty of the bot for the tactics of day of defeat: 0 noob .. 4 expert
  int DodSkill () const {
    return ystl::clamp (ystl::to_underlying (difficulty_), 0, 4);
  }
  int DodAmmoReserve (int id) const;
  bool IsDodMgDeployed () const;
  bool IsDodScoped () const;
  bool DodCanReload (int id) const;
  bool IsDodRocketRaised () const;
  bool IsDodHipMachinegun () const;
  void DodReload ();

  // the rules of the keys of the client of the game (DoDHandleButtons) that the bot has to keep too: it writes the buttons itself
  void DodLimitJump ();
  uint16_t DodFilterButtons (uint16_t buttons);

  // the machine gun on the sandbags: the bot holds a zone of dod_trigger_sandbag, faces the way of it and sets the weapon up standing
  bool DodZoneStep ();
  const DodSpot *DodHeldZone ();

  // the orders of a player (the voice commands of the game) and the voice of the bot
  bool DodCanTakeOrder () const;
  void DodTakeOrder (DodOrder order, edict_t *owner, const ystl::Vector &pos, float seconds);
  void DodDropOrder ();
  void DodOrderTick ();
  int DodOrderGoal ();
  int DodNodeNear (const ystl::Vector &target, float radius);
  int DodEscortGoal ();
  void DodEscortTick ();
  int DodThreatenedPoint ();
  void DodRescueTick ();
  void DodAssaultTick ();
  void DodWaveTick ();
  void DodVoice (const char *command, float gap, bool force = false);
  void DodCallouts ();
  void DodNestWatch ();
  void DodNestReroute ();
  void DodSpotTick ();

  // avoid incoming grenades by moving away
  void AvoidGrenades ();

  // handle strafing and movement during combat
  void AttackMovement ();
  bool DodLadderAngles (ystl::Vector &angles, int &strafe); // day of defeat: the angles of the move on a ladder (the face to the ladder, the view up or down), false off a ladder
  bool DodAdvance (float distance_sq, int approach); // day of defeat: closes in on a far enemy from cover to cover, true while the bot runs to the cover

  // main weapon firing handler
  void FireWeapons ();

  // execute actual weapon firing logic
  void DoFireWeapons ();

  // keep aim focused on current enemy
  void FocusEnemy ();

  // select best available weapon for current situation
  void SelectBestWeapon ();

  // update enemy position tracking
  void TrackEnemies ();

  // decide whether to follow human teammate

  // set reaction time based on difficulty
  void SetIdealReactionTimers (bool actual = false);

  // store last victim for revenge tracking
  void SetLastVictim (edict_t *victim);

  // clear all stored ammo information
  void ClearAmmoInfo ();

  // get offset vector for enemy body aiming
  ystl::Vector GetEnemyBodyOffset ();

  // calculate player jump velocity to reach a node, null if infeasible
  ystl::Vector CalcJumpVelocity (const ystl::Vector &start, const ystl::Vector &stop);

  // retime a mapper jump so a long, slightly higher link still clears the lip
  void RetimeJumpVelocityForLip ();

  // true when the ascent can be walked with engine step height
  bool IsWalkableAscent (const ystl::Vector &src, const ystl::Vector &dst);

  // get aiming error offset based on distance
  ystl::Vector GetBodyOffsetError (edict_t *target, float distance);

  // get custom height adjustment for aiming
  ystl::Vector GetAimBias (float distance) const;

  // navigation and pathfinding
private:
  // get random direction for camping
  int GetRandomCampDir ();

  // find node that provides best aim to target
  int FindAimingNode (const ystl::Vector &to, int &path_length);

  // find nearest graph node to bot position
  int FindNearestNode ();

  // a random node of the graph (of the given type)
  int FindRandomNode (PointType type = PointType::Count);

  // the farthest node from the origin
  int FindFarestNode (const ystl::Vector &origin, float range = 32.0f);

  // find node for taking cover
  int FindCoverNode (float max_distance);

  // find node for defending position
  int FindDefendNode (const ystl::Vector &origin);

  // find best goal node for current task
  int FindBestGoal ();

  // check if bot should rush the objective at the end of the round (personality/health/aggression gated)
  bool ShouldRushEndgameTime () const;

  // change current node index safely
  int ChangeNodeIndex (int index);

  // get estimated time to reach current node
  float GetEstimatedNodeReachTime ();

  // check if bot can duck under overhead obstacle
  bool CanDuckUnder (const ystl::Vector &normal);

  // check if bot can jump up onto ledge
  bool CanJumpUp (const ystl::Vector &normal);

  // check if forward movement is blocked (returns blocking entity or nullptr)
  edict_t *IsBlockedForward (const ystl::Vector &normal, bool include_doors = false);

  // check if left strafe movement is possible
  bool CanStrafeLeft (Trace::Result *tr);

  // check if right strafe movement is possible
  bool CanStrafeRight (Trace::Result *tr);

  // check if left side is blocked
  bool IsBlockedLeft ();

  // check if right side is blocked
  bool IsBlockedRight ();

  // check for wall on left side at distance
  bool CheckWallOnLeft (float distance = 40.0f);

  // check for wall on right side at distance
  bool CheckWallOnRight (float distance = 40.0f);

  // check for wall behind bot at distance
  bool CheckWallOnBehind (float distance = 40.0f);

  // update navigation state and path following
  bool UpdateNavigation ();

  // check if bot has active goal node
  bool HasActiveGoal ();

  // advance movement along path to goal
  bool AdvanceMovement ();

  // check if node is occupied by other bot
  bool IsOccupiedNode (int index, bool need_zero_velocity = false);

  // select best next node in path
  bool SelectBestNextNode ();

  // check if move to position is deadly (fall/drown)
  bool IsDeadlyMove (const ystl::Vector &to);

  // check if move to position is unsafe
  bool IsNotSafeToMove (const ystl::Vector &to);

  // check if node is reachable from current position
  bool IsReachableNode (int index);

  // can a player walk (or walk off an edge down) from the place of the bot straight to the point
  bool CanWalkStraightTo (const ystl::Vector &dst) const;

  // update lift/elevator state handling
  bool UpdateLiftHandling ();

  // update lift state machine
  bool UpdateLiftStates ();

  // check if came from ladder recently
  bool IsPreviousLadder () const;

  // handle player avoidance steering
  void DoPlayerAvoidance (const ystl::Vector &normal);

  // select camp buttons based on node properties

  // check terrain for walkable surface
  void CheckTerrain (const ystl::Vector &dir_normal);

  // check if bot is falling and should jump
  void CheckFall ();

  // detect if bot is stuck and needs unstuck
  bool DetectStuckStatus (const ystl::Vector &dir_normal);

  // compute collision weights for response
  void ComputeCollisionWeights (const ystl::Vector &dir_normal, CollisionWeights &weights);

  // execute collision response movement
  void ExecuteCollisionResponse ();

  // find shortest path between nodes using dijkstra/floyd (builds into staging)
  void FindShortestPath (int src_index, int dest_index, PathWalk &staging, PathMeta &meta);

  // apply a freshly built path result to the bot
  void ApplyPathResult (const PathWalk &staging, const PathMeta &meta);

  // find path between nodes (fast or shortest)
  void FindPath (int src_index, int dest_index, FindPathType path_type = FindPathType::Fast);

  // reset collision avoidance state
  void ResetCollision ();

  // ignore collision for short period
  void IgnoreCollision ();

  // set raw strafe speed value
  void SetStrafeSpeedRaw (float strafe_speed, bool allow_flip = true);

  // set strafe speed based on normal
  void SetStrafeSpeed (const ystl::Vector &normal, float strafe_speed);

  // find valid node when current is unreachable
  void FindValidNode ();

  // set origin for path following
  void SetPathOrigin ();

  // compute desired distance squared for ladder navigation
  float ComputeLadderDesiredDistance ();

  // translate input to movement commands
  void TranslateInput ();

  // move bot along path to goal
  void MoveToGoal ();

  // reset all movement state
  void ResetMovement ();

  // lookup button entity by target name
  edict_t *LookupButton (ystl::StringRef target, bool blind_test = false, bool buttons_only = false);

  // check if bot is alive in the bot state machine
  bool IsAlive () const {
    return is_alive_;
  }

  // check if bot is currently on ladder
  bool IsOnLadder () const {
    return pev->movetype == MOVETYPE_FLY;
  }

  // check if bot is on ground or partial ground
  bool IsOnFloor () const {
    return !!(pev->flags & (FL_ONGROUND | FL_PARTIALGROUND));
  }

  // check if bot is in water (swimming)
  bool IsInWater () const {
    return pev->waterlevel >= 2;
  }

  // check if bot is in narrow passage
  bool IsInNarrowPlace () const {
    return has_flag (path_flags_, NodeFlag::Narrow);
  }

  // ensure current node index is valid
  void EnsureCurrentNodeIndex () {
    if (current_node_index_ == kInvalidNodeIndex) {
      ChangeNodeIndex (FindNearestNode ());
    }
  }

  // check if path has jump travel flag
  bool HasJumpTravelFlag () const {
    return has_flag (current_travel_flags_, PathFlag::Jump);
  }

  // get skill percentage based on difficulty
  int Skill () const {
    return ystl::to_underlying (difficulty_) * 25;
  }

  // check if node index is valid for prediction
  bool IsNodeValidForPredict (const int index) const {
    return Graph::instance ().Exists (index) && index != current_node_index_;
  }

  // vision and looking
private:
  // get preferred camping direction for position
  ystl::Vector GetCampDirection (const ystl::Vector &dest);

  // check if destination is within field of view
  float IsInFov (const ystl::Vector &dest) const;

  // check if origin is within view cone angles
  bool IsInViewCone (const ystl::Vector &origin);

  // check if bot can see item classname at dest
  bool SeesItem (const ystl::Vector &dest, ystl::StringRef classname);

  // set aim direction for look angles
  void SetAimDirection ();

  // update look angles toward target
  void UpdateLookAngles ();

  // update body angles to match look direction
  void UpdateBodyAngles ();

  // update predicted node index for path
  void UpdatePredictedIndex ();

  // refresh enemy prediction data
  void RefreshEnemyPredict ();

  // tasks and behavior states
private:
  // complete current active task
  void CompleteTask ();

  // execute all pending tasks by priority
  void ExecuteTasks ();

  // run logic while the game holds the bot frozen (the seconds after the restart of a round)
  void LogicWhileFrozen ();

  // normal behavior task handler
  void TaskNormal ();

  // hunt enemy task handler
  void TaskHunt ();

  // seek cover task handler
  void TaskSeekCover ();

  // attack enemy task handler
  void TaskAttack ();

  // pause/wait task handler
  void TaskPause ();

  // camping task handler
  void TaskCamp ();

  // hide from enemy task handler
  void TaskHide ();

  // move to position task handler
  void TaskMoveTo ();

  // follow user task handler

  // double jump task handler

  // pickup item task handler
  void TaskPickupItem ();

  // shoot breakable entity task handler
  void TaskShootBreakable ();

  // immutable task descriptor (handler, resumable, name), indexed by id
  static const ystl::Tuple<bot::Task::Function, bool, ystl::StringRef> &TaskInfo (TaskId id);

  // task handler lookup by id
  static bot::Task::Function TaskHandler (TaskId id);

  // default resume flag for a task id
  static bool TaskResumable (TaskId id);

  // task name lookup by id
  static ystl::StringRef TaskName (TaskId id);

  // chat communication
private:
  // check if message matches chat keywords
  bool CheckChatKeywords (ystl::StringRef chat_text, ystl::String &reply);

  // check if bot is currently replying to chat
  bool IsReplyingToChat ();

  // pickups and items
private:
  // get movement speed reduction factor
  float GetShiftSpeed ();

  // check if bot can run with heavy weight operations
  bool CanRunHeavyWeight ();

  // check if pickup is blocked by obstacle
  bool IsPickupBlocked ();

  // validate existing pickup entities in radius
  bool ValidateExistingPickup (const ystl::Array<InterestingEntity> &interesting, float radius_sq);

  // lookup breakable entity to shoot
  edict_t *LookupBreakable ();

  // main loop and frame handling
private:
  // main bot update function
  void Update ();

  // check spawn conditions and zones

  // check and process message queue
  void CheckMsgQueue ();

  // process one plugin chat request when the bot is between actions
  bool ProcessPendingChat ();

  // mode/cvar guards shared by queued and direct chat
  bool IsChatAllowed (ystl::StringRef message, BotChatSource source, bool force);

  // run the pre hook and guards for a text message
  bool CanSendChat (ystl::StringRef message, bool team_only, BotChatSource source, bool force);

  // update hearing and sound tracking
  void UpdateHearing ();

  // update pickup item tracking
  void UpdatePickups ();

  // ensure pickup entities are cleared
  void EnsurePickupEntitiesClear ();

  // check parachute deployment
  void CheckParachute ();

  // print debug message to console
  void DebugMsgInternal (ystl::StringRef str);

  // main frame update handler
  void SlowFrame ();

  // set bot condition flags
  void SetConditions ();

  // override condition flags
  void OverrideConditions ();

  // update emotional state machine
  void UpdateEmotions ();

  // react to enemy contacts shared by teammates
  void UpdateTeamAwareness ();

  // regroup with nearby teammates when idling alone

  // update team join state machine
  void UpdateTeamJoin ();

  // inline helpers
private:
  // check if using sniper rifle
  bool UsesSniper () const {
    return weapon_type_ == WeaponType::Sniper;
  }

  // check if using rifle
  bool UsesRifle () const {
    return weapon_type_ == WeaponType::Rifle;
  }

  // check if using pistol
  bool UsesPistol () const {
    return weapon_type_ == WeaponType::Pistol;
  }

  // check if using submachine gun
  bool UsesSubmachine () const {
    return weapon_type_ == WeaponType::SMG;
  }

  // check if using heavy weapon (a machine gun)
  bool UsesHeavy () const {
    return weapon_type_ == WeaponType::Heavy;
  }

  // check if using weak weapon (submachine gun)
  bool UsesWeakWeapon () const {
    return UsesSubmachine ();
  }

  // check if using weapon suitable for camping
  bool UsesCampGun () const {
    return UsesSubmachine () || UsesRifle () || UsesSniper () || UsesHeavy ();
  }

  // check if using knife
  bool UsesKnife () const {
    return weapon_type_ == WeaponType::Melee;
  }

  // check if recoil punchangle is high
  bool IsRecoilHigh () const {
    return pev->punchangle.x < -1.45f;
  }

public:
  void DodSpotNote (DodSpotEvent event); // a kill or a death of the bot near the spot of its role (the message of a death calls it)

  // the top speed of the bot move commands: what the client of the game sends (the walk or the sprint less the penalties of the stamina and of the machine guns), within the
  // limit of the server
  float MaxSpeed () const;

  entvars_t *pev {};

  int index_ {}; // saved bot index
  GameTeam wanted_team_ {}; // player team bot wants select
  Difficulty difficulty_ {}; // bots hard level
  bool diff_locked_ {}; // manual difficulty, keep it fixed against cvar/auto changes

  int ping_base_ {}; // base ping level for randomizing
  ystl::Atomic<int> ping_ {}; // bot's acutal ping

  ystl::IntervalTimer spawn_timer_ {}; // elapsed since this bot spawned
  ystl::CountdownTimer slow_frame_timer_ {}; // time to per-second think
  float health_value_ {}; // clamped bot health
  ystl::CountdownTimer stay_timer_ {}; // stay time before reconnect
  float join_server_time_ {}; // time when bot joined the game
  float play_server_time_ {}; // time bot spent in the game

  int retry_join_ {}; // retry count for choosing team/class
  int vote_kick_index_ {}; // the human of the team who killed the bot (yb_tkpunish)
  int last_vote_kick_ {}; // the last one punished
  Team team_ {}; // bot team

  bool is_alive_ {}; // has the player been killed or has he just respawned

  bool not_started_ {}; // team/class not chosen yet
  bool hud_initialized_ {}; // the game has sent the reset of the hud, so it has announced the new player to everybody
  bool kicked_by_rotation_ {}; // is bot kicked due to rotation ?

  ystl::Atomic<bool> kick_me_from_server_ {}; // kick the bot off the server?
  bool is_stale_ {}; // bot is leaving server

  Personality personality_ {}; // bots type

public:
  // movement allowed, false freezes the bot
  bool IsMoveAllowed () const {
    return overrides_.allow_move;
  }

  // enable/disable movement
  void SetMoveAllowed (bool state) {
    overrides_.allow_move = state;
  }

  // simulation allowed, false suspends all bot ticks
  bool IsSimulating () const {
    return overrides_.simulate;
  }

  // player is frozen by the engine or another plugin
  bool IsFrozen () const {
    return (pev->flags & FL_FROZEN) != 0;
  }

  // enable/disable simulation
  void SetSimulating (bool state);

  // clear movement inputs while simulation is suspended
  void ResetSimulation ();

  // bot is leaving the server
  bool IsStale () const {
    return is_stale_;
  }

  // set the bot personality
  bool SetPersonality (Personality personality) {
    if (personality < Personality::Normal || personality > Personality::Careful) {
      return false;
    }

    personality_ = personality;
    return true;
  }

  // get the current weapon classname
  const char *GetWeaponName () const {
    const auto *info = dod::FindWeapon (dod_weapon_, pev->playerclass);

    return info ? info->classname : "";
  }

  // forced look target, empty means ai decides
  ystl::Vector &ForcedLookAt () {
    return overrides_.look_at;
  }

public:
  Bot (edict_t *bot, Difficulty difficulty, Personality personality, Team team, bool diff_locked);
  ~Bot () = default;

public:
  // run logic that can skip frames
  void Logic ();

  // called when bot is spawned
  void Spawned ();

  // take damage from inflictor
  void TakeDamage (edict_t *inflictor, int damage, int armor, int bits);

  // show debug overlay for bot state
  void ShowDebugOverlay ();

  // called at start of new round
  void NewRound ();

  // reset path search type for new search
  void ResetPathSearchType ();

  // push message to message queue, false when a chat pre hook blocked it
  bool PushMsgQueue (Msg message);

  // queue a plugin chat message, sent on the next safe bot tick
  bool QueueChat (ystl::StringRef message, bool team_only, bool force);

  // set/get who is allowed to chat for this bot
  bool SetChatMode (BotChatMode mode);
  BotChatMode GetChatMode () const;

  // prepare chat message for sending
  void PrepareChatMessage (ystl::StringRef message);

  // check if bot should send chat message
  void CheckForChat ();

  // clear search nodes for path finding
  void ClearSearchNodes ();

  // check breakable entity on touch
  void CheckBreakable (edict_t *touch);

  // check for breakables around bot
  void CheckBreakablesAround ();

  // start new task with priority and data
  void StartTask (TaskId id, float desire, int data, float time, bool resume, bool preserve_goal = false);

  // plugin overrides (movement freeze, forced look target)
  Overrides overrides_ {};

  // clear specific task by id
  void ClearTask (TaskId id);

  // filter tasks by conditions
  void FilterTasks ();

  // clear all tasks
  void ClearTasks ();

  // check task priorities and select max desire task
  void CheckTaskPriorities ();

  // send message to chat
  void SendToChat (
    ystl::StringRef message, bool team_only, BotChatSource source = BotChatSource::Bot, bool force = false, bool from_queue = false);

  // push chat message to queue
  void PushChatMessage (Chat type, bool is_team_say = false);

  // kill the bot
  void Kill ();

  // kick bot from server
  void Kick (bool silent = false);



  // teleport bot to origin
  void SendBotToOrigin (const ystl::Vector &origin);

  // mark bot as stale (leaving)
  void MarkStale (bool kicked = false);

  // set new difficulty level
  void SetNewDifficulty (Difficulty new_difficulty);

  // check if bot has primary weapon
  bool HasPrimaryWeapon () const;

  // check if bot has secondary weapon
  bool HasSecondaryWeapon () const;

  // find next best node in path
  bool FindNextBestNode ();

  // find next best node with error handling
  bool FindNextBestNodeEx (const ystl::Array<int32_t> &data, bool handle_fails);

  // check if bot can see entity
  bool SeesEntity (const ystl::Vector &dest, bool from_body = false);

  // get ammo count for weapon id

  // get connection time in seconds
  float GetConnectionTime ();

  // get current task pointer
  bot::Task *Task ();

public:
  // get ammo in current weapon clip
  int GetAmmoInClip () const {
    return dod_clip_;
  }

  // check if bot is ducking/crouching
  bool IsDucking () const {
    return !!(pev->flags & FL_DUCKING);
  }

  // get center of bot bounding box
  ystl::Vector GetCenter () const {
    return (pev->absmax + pev->absmin) * 0.5;
  };

  // get eye position of bot
  ystl::Vector GetEyesPos () const {
    return pev->origin + pev->view_ofs;
  };

  // get current task id
  TaskId GetTaskId () {
    return Task ()->id;
  }

  // tasks that must not be disturbed once started (pickups)
  bool HasUninterruptibleTask () {
    return GetTaskId () == TaskId::PickupItem;
  }

  // is a living teammate already heading to or holding this node (avoid stacking on the same spot)
  bool IsTeammateTargetingNode (int node);

  // breakables the bot gave up on (unbreakable, blocked or timed out)
  bool IsIgnoredBreakable (edict_t *ent) {
    return !game.IsNullEntity (ent) && ignored_breakable_.contains (ent);
  }

  // path blockers are retried even after being ignored as decor
  void ForgetIgnoredBreakable (edict_t *ent) {
    if (!game.IsNullEntity (ent)) {
      ignored_breakable_.erase_if ([ent] (edict_t *ignored) {
        return ignored == ent;
      });
    }
  }

  // no smashing decor while frozen or right after spawn
  bool IsBreakableAllowed () const {
    return pev->maxspeed >= 10.0f && spawn_timer_.greater_than (5.0f);
  }

  // get bot entity pointer
  edict_t *Ent () const {
    return pev->pContainingEntity;
  };

  // get bot array index
  int Index () const {
    return index_;
  }

  // get entity index with worldspawn offset
  int Entindex () const {
    return index_ + 1;
  }

  // get current node index in graph
  int GetCurrentNodeIndex () const {
    return current_node_index_;
  }

  // check if low on ammo for weapon
  bool IsLowOnAmmo (float factor) const;

  // print formatted debug message
  template <typename... Args> void DebugMsg (const char *fmt, Args &&...args) {
    // dynamic buffer, debug text is unbounded
    ystl::String formatted {};
    formatted.assignf (fmt, ystl::forward<Args> (args)...);

    DebugMsgInternal (formatted);
  }

  // execute client command with format
  template <typename... Args> void IssueCommand (const char *fmt, Args &&...args);
};

// execute client command helper
template <typename... Args> void Bot::IssueCommand (const char *fmt, Args &&...args) {
  game.Command (Ent (), fmt, ystl::forward<Args> (args)...);
}

} // namespace bot
