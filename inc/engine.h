//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// line draw
namespace bot {

enum class DrawLineType : int32_t {
  Simple,
  Arrow,
  Num
};

// variable type
enum class Var : int32_t {
  Normal = 0,
  ReadOnly,
  Password,
  NoServer,
  GameRef,
  Xash3D // registrable only on xash3d engine
};

// the engine and the environment the bot runs in
enum class GameFlags : int32_t {
  None = 0,
  Xash3D = ystl::bit (1), // game is running under the xash engine (additional flag)
  Mobility = ystl::bit (4), // additional flag that bot is running on android (additional flag)
  ReHLDS = ystl::bit (5), // server engine is rehlds (SV_DropClient available)
  Metamod = ystl::bit (6), // game running under meta\mod
  HasFakePings = ystl::bit (10), // on that game version we can fake bots pings
  AnniversaryHL25 = ystl::bit (12), // half-life 25th anniversary engine
  Xash3DLegacy = ystl::bit (13), // old xash3d-branch
  HasStudioModels = ystl::bit (15), // game supports studio models, so we can use hitbox-based aiming
  GoldClient = ystl::bit (16) // game is custom-built goldclient engine
};
YSTL_ENABLE_ENUM_FLAGS (GameFlags);

// defines map type
enum class MapFlags : int32_t {
  None = 0,
  HasDoors = ystl::bit (10), // additional flags
  HasButtons = ystl::bit (11) // map has buttons
};
YSTL_ENABLE_ENUM_FLAGS (MapFlags);

// recursive entity search
enum class EntitySearchResult : int32_t {
  Continue,
  Break
};

// player body parts
enum class PlayerPart : int32_t {
  Invalid = -1,
  Head = 1,
  Chest,
  Stomach,
  LeftArm,
  RightArm,
  LeftLeg,
  RightLeg,
  Feet // custom!
};

// entity prototype
using EntityProto = void (*) (entvars_t *);

// work around missing precache string allocation on original hlds
class EngineWrap final {
public:
  EngineWrap () = default;
  ~EngineWrap () = default;

private:
  const char *AllocStr (const char *str) const {
    return string_t::from (engfuncs.pfnAllocString (str));
  }

public:
  int32_t PrecacheModel (const char *model) const {
    return engfuncs.pfnPrecacheModel (AllocStr (model));
  }

  int32_t PrecacheSound (const char *sound) const {
    return engfuncs.pfnPrecacheSound (AllocStr (sound));
  }

  void SetModel (edict_t *ent, const char *model) {
    engfuncs.pfnSetModel (ent, AllocStr (model));
  }
};

// player model part info enumerator
class PlayerHitboxEnumerator final {
public:
  struct Info {
    float updated {};
    ystl::Vector head {};
    ystl::Vector stomach {};
    ystl::Vector feet {};
    ystl::Vector right {};
    ystl::Vector left {};
  } parts_[kGameMaxPlayers] {};

public:
  // get's the enemy part based on bone info
  ystl::Vector Get (edict_t *ent, PlayerPart part, float update_timestamp);

  // update bones positions for given player
  void Update (edict_t *ent);

  // reset all the poisitons
  void Reset ();
};

// fake client command state kept in one buffer with tokens into it
struct Command final {
  static constexpr size_t kMaxArgs = 80; // same argument limit as the engine
  static constexpr size_t kBufferSize = ystl::Strings::StaticBufferSize;

  char buffer[kBufferSize] {}; // formatted command text
  char tail_buffer[kBufferSize] {}; // args string for the gamedll (see tail)
  ystl::FixedArray<ystl::StringRef, kMaxArgs> args {}; // tokens into buffer
  ystl::StringRef tail {}; // pfncmd_args () result for the current part
  size_t length = 0; // formatted length of buffer
  size_t arg_count = 0;

  // drops tokens of the current part
  void Reset () {
    arg_count = 0;
    tail = {};
  }

  // true while a bot client command is being executed
  bool Active () const {
    return arg_count != 0;
  }

  // token by index, empty ref when out of bounds
  ystl::StringRef Argv (size_t index) const {
    return index < arg_count ? args[index] : ystl::StringRef {};
  }

  // null-terminates a token span in place, so that the gamedll can read it as a c-string
  void Terminate (ystl::StringRef span) {
    buffer[span.chars () - buffer + span.size ()] = ystl::kNullChar;
  }
};

// provides utility functions to not call original engine (less call-cost)
class Game final : public ystl::Singleton<Game> {
public:
  using EntitySearch = const ystl::Lambda<EntitySearchResult (edict_t *)> &;

private:
  ystl::FixedArray<int32_t, ystl::to_underlying (DrawLineType::Num)> draw_models_ {};
  ystl::FixedArray<int32_t, ystl::to_underlying (Team::Num)> spawn_count_ {};

  // bot client command
  bot::Command bot_cmd_ {};

  edict_t *start_entity_ {};
  edict_t *local_entity_ {};

  ystl::SharedLibrary game_lib_ {};
  ystl::SharedLibrary engine_lib_ {};
  EngineWrap engine_wrap_ {};

  bool precached_ {};

  GameFlags game_flags_ {};
  MapFlags map_flags_ {};

  ystl::CountdownTimer one_second_timer_ {}; // per second updated
  ystl::CountdownTimer half_second_timer_ {}; // per half second update

public:
  Game ();
  ~Game () = default;

public:
  // preaches internal stuff
  void Precache ();

  // initialize levels
  void LevelInitialize (edict_t *entities, int max);

  // when entity spawns
  void OnSpawnEntity (edict_t *ent);

  // when two entities touch
  void OnTouchEntity (edict_t *touched, edict_t *other);

  // shutdown levels
  void LevelShutdown ();

  // display world line
  void DrawLine (edict_t *ent, const ystl::Vector &start, const ystl::Vector &end, int width, int noise, const ystl::Color &color,
    int brightness, int speed, int life, DrawLineType type = DrawLineType::Simple) const;

  // display world axis-aligned box outline
  void DrawBox (edict_t *ent, const ystl::Vector &bbmin, const ystl::Vector &bbmax, int width, int noise, const ystl::Color &color,
    int brightness, int speed, int life) const;

  // we are on dedicated server ?
  bool IsDedicatedServer ();

  // get stripped down mod name
  const char *GetRunningModName ();

  // get the valid mapname
  const char *GetMapName ();

  // get the "any" entity origin
  ystl::Vector GetEntityOrigin (edict_t *ent);

  // registers a server command
  void RegisterEngineCommand (const char *command, void func ());

  // play's sound to client
  void PlaySound (edict_t *ent, const char *sound);

  // sends bot command
  void PrepareBotArgs (edict_t *ent);

  // checks whether software rendering is enabled
  bool IsSoftwareRenderer ();

  // checks if this is 25th anniversary half-life update
  bool Is25thAnniversaryUpdate ();

  // check if engine is goldclient listenserver
  bool IsGoldClientListenServer ();

  // detect xash3d before cvar registration, the sentinel needs the flag early
  void DetectXashEngine ();

  // load the game binary in non metamod mode
  bool LoadGameBinary ();

  // names of the game binary for the platform
  void ConstructGameBinaryName (ystl::SmallArray<ystl::String> &libs);

  // do post-load stuff
  bool Postload ();

  // executes stuff every 1 second
  void SlowFrame ();

  // runs full per-frame orchestration (startframe hook body)
  void Frame ();

  // search entities by variable field
  void SearchEntities (ystl::StringRef field, ystl::StringRef value, EntitySearch functor);

  // search entities in sphere
  void SearchEntities (const ystl::Vector &position, float radius, EntitySearch functor) const;

  // check if map has entity
  bool HasEntityInGame (ystl::StringRef classname) const;

  // print the version to server console on startup
  void PrintBotVersion () const;

  // ensure prosperous gaming environment as per: https://github.com/yapb/yapb/issues/575
  void EnsureHealthyGameEnvironment ();

  // creates a fake client's a nd resets all the entvars
  edict_t *CreateFakeClient (ystl::StringRef name);

  // mark breakable entity as invalid
  void MarkBreakableAsInvalid (edict_t *ent);

  // is developer mode ?
  bool IsDeveloperMode () const;

  // entity utils
public:
  // check if entity is alive
  bool IsAliveEntity (edict_t *ent) const;

  // checks if entity is fakeclient
  bool IsFakeClientEntity (edict_t *ent) const;

  // check if entity is a player
  bool IsPlayerEntity (edict_t *ent) const;

  // check if entity is a monster
  bool IsMonsterEntity (edict_t *ent) const;

  // check if entity is a item
  bool IsItemEntity (edict_t *ent) const;

  // check if entity is a door entity
  bool IsDoorEntity (edict_t *ent) const;

  // this function is checking that pointed by ent pointer obstacle, can be destroyed
  bool IsBreakableEntity (edict_t *ent, bool initial_seed = false) const;

  // public inlines
public:
  // get the current time on server
  float Time () const {
    return globals->time;
  }

  // get "maxplayers" limit on server
  int MaxClients () const {
    return globals->maxClients;
  }

  // get the fakeclient command interface
  bool IsBotCmd () const {
    return bot_cmd_.Active ();
  }

  // a say command of a bot the way the engine gives it to the game dll for a real client: the second token is the text, and the args string keeps the quotes the client typed
  // (the game dll of day of defeat compares it against the ready signal of the clan match in quotes, the command text of Command () loses them); PrepareSayQuoted only sets the
  // arguments up (the tests read them), CommandSayQuoted runs the command for the bot
  void PrepareSayQuoted (ystl::StringRef text);
  void CommandSayQuoted (edict_t *ent, ystl::StringRef text);

  // gets custom engine args for client command
  const char *BotArgs () const {
    return bot_cmd_.tail.chars ();
  }

  // gets custom engine argv for client command
  const char *BotArgv (int32_t index) const {
    return bot_cmd_.Argv (static_cast<size_t> (index)).chars ();
  }

  // gets custom engine argc for client command
  int32_t BotArgc () const {
    return static_cast<int32_t> (bot_cmd_.arg_count);
  }

  // gets edict pointer out of entity index
  YSTL_FORCE_INLINE edict_t *EntityOfIndex (const int index) const {
    if (!start_entity_) [[unlikely]] {
      return engfuncs.pfnPEntityOfEntIndex (index);
    }
    return static_cast<edict_t *> (start_entity_ + index);
  };

  // gets edict pointer out of entity index (player)
  YSTL_FORCE_INLINE edict_t *PlayerOfIndex (const int index) const {
    if (!start_entity_) [[unlikely]] {
      return engfuncs.pfnPEntityOfEntIndex (index + 1);
    }
    return EntityOfIndex (index) + 1;
  };

  // gets edict index out of it's pointer
  YSTL_FORCE_INLINE int IndexOfEntity (const edict_t *ent) const {
    return static_cast<int> (ent - start_entity_);
  };

  // gets edict index of it's pointer (player)
  YSTL_FORCE_INLINE int IndexOfPlayer (const edict_t *ent) const {
    return IndexOfEntity (ent) - 1;
  }

  // verify entity isn't null
  YSTL_FORCE_INLINE bool IsNullEntity (const edict_t *ent) const {
    return !start_entity_ || !ent || !IndexOfEntity (ent) || ent->free;
  }

  // get the worldspawn entity
  edict_t *GetStartEntity () const {
    return start_entity_;
  }

  // get spawn count for team
  int GetSpawnCount (Team team) const {
    return spawn_count_[team];
  }

  // gets the player team
  Team GetPlayerTeam (edict_t *ent) const;

  // get real gamedll team (matches gamedll indices)
  Team GetPlayerTeamGame (edict_t *ent) const {
    return GetPlayerTeam (ent) + Team::Allies;
  }

  // sets the precache to uninitialized
  void SetUnprecached () {
    precached_ = false;
  }

  // gets the local entity (host edict)
  edict_t *GetLocalEntity () {
    return local_entity_;
  }

  // sets the local entity (host edict)
  void SetLocalEntity (edict_t *ent) {
    local_entity_ = ent;
  }

  // sets player start entity draw models
  void SetPlayerStartDrawModels ();

  // check the engine visibility wrapper
  bool CheckVisibility (edict_t *ent, uint8_t *set);

  // get pvs/pas visibility set
  uint8_t *GetVisibilitySet (Bot *bot, bool pvs) const;

  // what kind of game engine / game dll / mod / tool we're running ?
  bool Is (const GameFlags type) const {
    return has_flag (game_flags_, type);
  }

  // adds game flag
  void AddGameFlag (const GameFlags type) {
    game_flags_ |= type;
  }

  // clears game flag
  void ClearGameFlag (const GameFlags type) {
    game_flags_ &= ~type;
  }

  // gets the map type
  bool MapIs (const MapFlags type) const {
    return has_flag (map_flags_, type);
  }

  // get loaded gamelib
  const ystl::SharedLibrary &Lib () {
    return game_lib_;
  }

  // get loaded engine lib
  const ystl::SharedLibrary &Elib () {
    return engine_lib_;
  }

  // check if map has breakables
  bool HasBreakables () const;

  // is breakable entity is valid ?
  bool IsBreakableValid (edict_t *ent) const;

  // find variable value by variable name
  ystl::StringRef FindCvar (ystl::StringRef name) {
    return engfuncs.pfnCVarGetString (name.chars ());
  }

  // helper to sending the client message
  void SendClientMessage (bool console, edict_t *ent, ystl::StringRef message);

  // helper to sending the server message
  void SendServerMessage (ystl::StringRef message);

  // helper for sending hud messages to client
  void SendHudMessage (edict_t *ent, const hudtextparms_t &htp, ystl::StringRef message);

  // send server command
  template <typename... Args> void ServerCommand (const char *fmt, Args &&...args) {
    engfuncs.pfnServerCommand (
      ystl::strings.concat (ystl::strings.format (fmt, ystl::forward<Args> (args)...), "\n", ystl::Strings::StaticBufferSize));
  }

  // send a bot command
  template <typename... Args> void Command (edict_t *ent, const char *fmt, Args &&...args) {
    const auto result = ystl::fmtwrap ().exec (bot_cmd_.buffer, bot::Command::kBufferSize, fmt, ystl::forward<Args> (args)...);

    // snprintf returns the would-be length on truncation, clamp to the real one
    bot_cmd_.length = result > 0 ? ystl::min (static_cast<size_t> (result), bot::Command::kBufferSize - 1) : 0;
    PrepareBotArgs (ent);
  }

  // prints data to servers console
  template <typename... Args> void Print (const char *fmt, Args &&...args) {
    SendServerMessage (
      ystl::strings.concat (ystl::strings.format (conf.Translate (fmt), ystl::forward<Args> (args)...), "\n", ystl::Strings::StaticBufferSize));
  }

  // prints center message to specified player
  template <typename... Args> void ClientPrint (edict_t *ent, const char *fmt, Args &&...args) {
    if (IsNullEntity (ent)) {
      Print (fmt, ystl::forward<Args> (args)...);
      return;
    }
    SendClientMessage (true, ent,
      ystl::strings.concat (ystl::strings.format (conf.Translate (fmt), ystl::forward<Args> (args)...), "\n", ystl::Strings::StaticBufferSize));
  }

  // prints message to client console
  template <typename... Args> void CenterPrint (edict_t *ent, const char *fmt, Args &&...args) {
    if (IsNullEntity (ent)) {
      Print (fmt, ystl::forward<Args> (args)...);
      return;
    }
    SendClientMessage (false, ent,
      ystl::strings.concat (ystl::strings.format (conf.Translate (fmt), ystl::forward<Args> (args)...), "\n", ystl::Strings::StaticBufferSize));
  }
};

class MessageWriter final {
private:
  bool auto_destruct_ { false };

public:
  MessageWriter () = default;

  MessageWriter (int dest, int type, const ystl::Vector &pos = nullptr, edict_t *to = nullptr) {
    Start (dest, type, pos, to);
    auto_destruct_ = true;
  }

  ~MessageWriter () {
    if (auto_destruct_) {
      end ();
    }
  }

public:
  MessageWriter &Start (int dest, int type, const ystl::Vector &pos = nullptr, edict_t *to = nullptr) {
    engfuncs.pfnMessageBegin (dest, type, pos, to);
    return *this;
  }

  void end () {
    engfuncs.pfnMessageEnd ();
  }

  MessageWriter &WriteByte (int val) {
    engfuncs.pfnWriteByte (val);
    return *this;
  }

  MessageWriter &WriteLong (int val) {
    engfuncs.pfnWriteLong (val);
    return *this;
  }

  MessageWriter &WriteChar (int val) {
    engfuncs.pfnWriteChar (val);
    return *this;
  }

  MessageWriter &WriteShort (int val) {
    engfuncs.pfnWriteShort (val);
    return *this;
  }

  MessageWriter &WriteCoord (float val) {
    engfuncs.pfnWriteCoord (val);
    return *this;
  }

  MessageWriter &WriteString (const char *val) {
    engfuncs.pfnWriteString (val);
    return *this;
  }

public:
  static uint16_t Fu16 (float value, float scale) {
    return static_cast<uint16_t> (
      ystl::clamp (value * ystl::bit (static_cast<short> (scale)), 0.0f, static_cast<float> (ystl::numeric_limits<uint16_t>::max ())));
  }

  static short Fs16 (float value, float scale) {
    return static_cast<short> (ystl::clamp (value * ystl::bit (static_cast<short> (scale)),
      static_cast<float> (-ystl::numeric_limits<short>::max ()), static_cast<float> (ystl::numeric_limits<short>::max ())));
  }
};

class LightMeasure final : public ystl::Singleton<LightMeasure> {
private:
  lightstyle_t lightstyle_[MAX_LIGHTSTYLES] {};
  uint32_t lightstyle_value_[MAX_LIGHTSTYLEVALUE] {};
  bool do_animation_ = false;

  ystl::Color point_;
  model_t *world_model_ = nullptr;

public:
  LightMeasure () {
    InitializeLightstyles ();
    point_.reset ();
  }

public:
  void InitializeLightstyles ();
  void AnimateLight ();
  void UpdateLight (int style, char *value);

  float GetLightLevel (const ystl::Vector &point);
  float GetSkyColor ();

private:
  template <typename S, typename M> bool RecursiveLightPoint (const M *node, const ystl::Vector &start, const ystl::Vector &end);
  template <typename S, typename M> static bool LightPointProc (LightMeasure *self, const ystl::Vector &start, const ystl::Vector &end);

public:
  void ResetWorldModel () {
    world_model_ = nullptr;
  }

  void SetWorldModel (model_t *model) {
    if (world_model_) {
      return;
    }
    world_model_ = model;
  }

  model_t *GetWorldModel () const {
    return world_model_;
  }

  void EnableAnimation (bool enable) {
    do_animation_ = enable;
  }
};

// shape for the interesting-entity registry below
template <typename Kind> struct TrackedEntity {
  edict_t *ent {};
  Kind kind {};
};

enum class EntityKind : uint8_t {
  Pickup,
  Button,
  Monster,
  Breakable
};

using InterestingEntity = TrackedEntity<EntityKind>;

enum class GrenadeKind : uint8_t {
  Explosive,
  Other
};

struct ActiveGrenade {
  edict_t *ent {};
  GrenadeKind kind {};
};

// hashes an edict by its entity index
struct EdictHash {
  uint32_t operator() (const edict_t *key) const noexcept {
    return Game::instance ().IndexOfEntity (key);
  }
};

// the opening of a round that has no timer: such a round lasts until a side wins, it has no middle and no end, the bots
// take this time after the start for its first half (they do not sit down and do not go hunting yet)
inline constexpr float kRoundOpeningSeconds = 150.0f;

// offload bot manager class from things it shouldn't do
class GameState final : public ystl::Singleton<GameState> {
private:
  bool round_over_ {}; // well, round is over>
  bool reset_hud_ {}; // reset hud is called for some one
  bool round_timed_ {}; // the map runs a round timer (the side that holds the points wins when it runs out)
  int round_state_ { -1 }; // the last state of the round the game told (RoundState), -1 before the first one

  float time_round_start_ {}; // time round has started
  float time_round_end_ {}; // time round ended
  float time_round_mid_ {}; // middle point timestamp of a round


  ystl::Array<ActiveGrenade> active_grenades_ {}; // holds currently active grenades on the map
  ystl::Array<InterestingEntity> interesting_entities_ {}; // holds currently interesting entities on the map

  ystl::IntervalTimer interesting_entities_update_time_ {}; // time to update interesting entities
  ystl::IntervalTimer active_grenades_update_time_ {}; // time to update active grenades

public:
  GameState () = default;
  ~GameState () = default;

public:
  float GetRoundStartTime () const {
    return time_round_start_;
  }

  float GetRoundMidTime () const {
    return time_round_mid_;
  }

  float GetRoundEndTime () const {
    return time_round_end_;
  }

  // does the map run a round timer: the rounds of the other maps are endless
  bool HasRoundTimer () const {
    return round_timed_;
  }

  // the seconds till the timer of the map runs out, the seconds since the start of an endless round
  float GetRoundClock () const {
    return round_timed_ ? time_round_end_ - Game::instance ().Time () : Game::instance ().Time () - time_round_start_;
  }

  float GetRoundTimeLeft () const {
    return round_timed_ ? time_round_end_ - Game::instance ().Time () : kInfiniteDistance;
  }

  bool IsRoundTimeLow (const float threshold = 30.0f) const {
    return round_timed_ && time_round_end_ - Game::instance ().Time () <= threshold;
  }

  bool IsRoundOver () const {
    return round_over_;
  }

  bool IsResetHud () const {
    return reset_hud_;
  }

  void SetResetHud (bool reset_hud) {
    reset_hud_ = reset_hud;
  }

  void SetRoundOver (bool round_over) {
    round_over_ = round_over;
  }

  // the state of the round the game tells: 0 the players wait, 1 running, 3 allies won, 4 axis won, 5 draw
  void SetRoundState (int state);

  // the timer of the map (dod_round_timer, para_roundtimer) tells how long the round still lasts
  void SetRoundTimer (float seconds_left);

private:
  void StartEndlessRound ();

public:

  const ystl::Array<ActiveGrenade> &GetActiveGrenades () {
    return active_grenades_;
  }

  const ystl::Array<InterestingEntity> &GetInterestingEntities () {
    return interesting_entities_;
  }

  bool HasActiveGrenades () const {
    return !active_grenades_.empty ();
  }

  bool HasInterestingEntities () const {
    return !interesting_entities_.empty ();
  }

public:
  void RoundStart ();
  void UpdateActiveGrenade ();
  void UpdateInterestingEntities ();

  bool IsEarlyRound (const float timestamp) const;
};

// owns breakable entity classification, seeding and keyvalue exclusions
class BreakableRegistry final : public ystl::Singleton<BreakableRegistry> {
private:
  ystl::HashSet<int32_t> valid_ {};
  ystl::HashSet<int32_t> invalid_ {};
  bool has_any_ {};

public:
  BreakableRegistry () = default;
  ~BreakableRegistry () = default;

public:
  // clears all state at level shutdown
  void Reset ();

  // starts a fresh seed pass, invalid entries from keyvalues are kept
  void BeginSeed ();

  // finishes a seed pass, keyvalue exclusions are no longer needed
  void EndSeed ();

  // classifies and seeds one entity during level initialization
  void Seed (edict_t *ent);

  // handles material and other keyvalue exclusions before the seed pass
  void OnKeyValue (edict_t *ent, const KeyValueData *kvd);

  // marks an entity as excluded for the current map
  void MarkInvalid (edict_t *ent);

  // refreshes the map-wide "has breakables" flag after an entity sweep
  void SetHasAny (bool has) {
    has_any_ = has;
  }

  bool IsValid (edict_t *ent) const;
  bool HasAny () const {
    return has_any_;
  }

  // checks if the entity can be shot and destroyed
  bool IsBreakable (edict_t *ent, bool initial_seed = false) const;
};

// expose globals
YSTL_EXPOSE_GLOBAL_SINGLETON (Game, game);
YSTL_EXPOSE_GLOBAL_SINGLETON (GameState, game_state);
YSTL_EXPOSE_GLOBAL_SINGLETON (BreakableRegistry, breakables);
YSTL_EXPOSE_GLOBAL_SINGLETON (LightMeasure, illum);

} // namespace bot
