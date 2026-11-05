//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// defines for pickup items
namespace bot {

// what a player asks of the bots with a voice command of the game (day of defeat); the server only plays the voice (CBasePlayer::VoiceCom), the meaning is the bots' to give
enum class DodOrder : int32_t {
  None,
  Follow, // stick together: the bot goes near the player and stays with him
  Backup, // I need backup: the bot goes to the player (or to the friend who called) and stays there for a while
  Hold, // hold this position: the bot stays near the place and watches the way the player looked
  Fallback, // fall back: the bot goes back to the spawn of its side
  Count
};

enum class Pickup : int32_t {
  None = 0,
  Weapon,
  DroppedC4,
  PlantedC4,
  Hostage,
  Button,
  Shield,
  DefusalKit,
  Items,
  AmmoAndKits
};

// famas/glock burst mode status + m4a1/usp silencer
enum class BurstMode : int32_t {
  On = ystl::bit (0),
  Off = ystl::bit (1)
};

// counter-strike weapon id's
enum class Weapon : int32_t {
  P228 = 1,
  Shield = 2,
  Scout = 3,
  Explosive = 4,
  XM1014 = 5,
  C4 = 6,
  MAC10 = 7,
  AUG = 8,
  Smoke = 9,
  Elite = 10,
  FiveSeven = 11,
  UMP45 = 12,
  SG550 = 13,
  Galil = 14,
  Famas = 15,
  USP = 16,
  Glock18 = 17,
  AWP = 18,
  MP5 = 19,
  M249 = 20,
  M3 = 21,
  M4A1 = 22,
  TMP = 23,
  G3SG1 = 24,
  Flashbang = 25,
  Deagle = 26,
  SG552 = 27,
  AK47 = 28,
  Knife = 29,
  P90 = 30,
  Armor = 31,
  ArmorHelm = 32,
  Defuser = 33,
  Invalid = 0
};
YSTL_ENABLE_ENUM_FLAGS (Weapon);

// counter strike weapon classes (types)
enum class WeaponType : int32_t {
  None,
  Melee,
  Pistol,
  Shotgun,
  ZoomRifle,
  Rifle,
  SMG,
  Sniper,
  Heavy
};

// reload state
enum class Reload : int32_t {
  None = 0, // no reload state currently
  Primary, // primary weapon reload state
  Secondary // secondary weapon reload state
};
YSTL_ENABLE_ENUM_ARITHMETIC (Reload);

// weapon team availability (for weapon mode settings)
enum class WeaponTeam : int32_t {
  None = -1, // not available for any team
  Terrorist = 0, // available for terrorist team only
  CT = 1, // available for ct team only
  Both = 2 // available for both teams
};

// weapon masks
constexpr auto kPrimaryWeaponMask =
  (ystl::bit (Weapon::XM1014) | ystl::bit (Weapon::M3) | ystl::bit (Weapon::MAC10) | ystl::bit (Weapon::UMP45) | ystl::bit (Weapon::MP5) |
    ystl::bit (Weapon::TMP) | ystl::bit (Weapon::P90) | ystl::bit (Weapon::AUG) | ystl::bit (Weapon::M4A1) | ystl::bit (Weapon::SG552) |
    ystl::bit (Weapon::AK47) | ystl::bit (Weapon::Scout) | ystl::bit (Weapon::SG550) | ystl::bit (Weapon::AWP) | ystl::bit (Weapon::G3SG1) |
    ystl::bit (Weapon::M249) | ystl::bit (Weapon::Famas) | ystl::bit (Weapon::Galil));

constexpr auto kSecondaryWeaponMask = (ystl::bit (Weapon::P228) | ystl::bit (Weapon::Elite) | ystl::bit (Weapon::USP) |
                                       ystl::bit (Weapon::Glock18) | ystl::bit (Weapon::Deagle) | ystl::bit (Weapon::FiveSeven));

constexpr auto kSniperWeaponMask = (ystl::bit (Weapon::Scout) | ystl::bit (Weapon::SG550) | ystl::bit (Weapon::AWP) | ystl::bit (Weapon::G3SG1));

// weapons < 7 are secondary
constexpr auto kPrimaryWeaponMinIndex = 7;

// grenade model names
inline constexpr ystl::StringRef kExplosiveModelName = "hegrenade.mdl";
inline constexpr ystl::StringRef kFlashbangModelName = "flashbang.mdl";
inline constexpr ystl::StringRef kSmokeModelName = "smokegrenade.mdl";

// weapon properties structure
struct WeaponProp {
  ystl::String classname {};
  int ammo1 {}; // ammo index for primary ammo
  int ammo1_max {}; // max primary ammo
  int slot {}; // hud slot (0 based)
  int pos {}; // slot position
  Weapon id {}; // weapon id
  int flags {}; // flags???
};

// weapon info structure
struct WeaponInfo {
  Weapon id {}; // the weapon id value
  ystl::StringRef name {}; // name of the weapon when selecting it
  ystl::StringRef model {}; // model name to separate cs weapons
  ystl::StringRef alias {}; // buy-menu alias of the weapon (ie. "usp", used by weapon restrictions)
  ystl::StringRef full_name {}; // full weapon name for display (ie. "hk usp .45 tactical")
  int price {}; // price when buying
  int min_primary_ammo {}; // minimum primary ammo
  WeaponTeam team_standard {}; // used by team (number) (standard map)
  WeaponTeam team_as {}; // used by team (as map)
  int buy_group {}; // group in buy menu (standard map)
  int buy_select {}; // select item in buy menu (standard map)
  int buy_select_t {}; // for counter-strike v1.6
  int buy_select_ct {}; // for counter-strike v1.6
  int penetrate_power {}; // penetrate power
  int max_clip {}; // max ammo in clip
  WeaponType type {}; // weapon class
  bool primary_fire_hold {}; // hold down primary fire button to use?
};

// bot reload data
struct ReloadData {
  Reload state {}; // current reload state
  bool is_reloading {}; // bot is reloading a gun
  ystl::CountdownTimer check_timer {}; // cooldown before next reload check

  // reset reload state
  void Reset () {
    Clear ();
    check_timer.invalidate ();
  }

  // clear state and flag
  void Clear () {
    state = Reload::None;
    is_reloading = false;
  }
};

// bot weapons data mixin
class WeaponsData {
  friend struct TestHook;
  friend struct BuyHook;
  friend struct CombatHook;
  friend struct VisionHook;
  friend struct TasksHook;
  friend struct BehaviorHook;
  friend struct WeaponsHook;

protected:
  // reload
  ReloadData reload_data_ {};

  // firing (except timelastfired)
  bool wants_to_fire_ {}; // bot needs consider firing
  float fire_pause_ {}; // time to pause firing
  float shoot_time_ {}; // time to shoot

  // weapon switching
  bool check_knife_switch_ {}; // is time to check switch to knife
  bool check_weapon_switch_ {}; // is time to check weapon switch
  ystl::IntervalTimer last_weapon_switch_timer_ {}; // time of last weapon switch to prevent rapid switching

  // zoom/shield
  ystl::CountdownTimer zoom_check_timer_ {}; // time to check zoom
  ystl::CountdownTimer shield_check_timer_ {}; // time to check shield drawing
  ystl::CountdownTimer sniper_stop_timer_ {}; // bot switched to other weapon

  // grenade
  ystl::CountdownTimer grenade_check_timer_ {}; // time to check grenade usage
  bool is_using_grenade_ {}; // bot currently using grenade
  ystl::Vector grenade_ {}; // calculated vector for grenades
  ystl::Vector throw_ {}; // origin of node to throw grenades

  // ammo pickup
  ystl::CountdownTimer no_ammo_pickup_timer_ {}; // cooldown to prevent weapon repick loop

public:
  // fields accessed from external code (message.cpp, control.cpp) weapon state
  Weapon current_weapon_ {}; // current weapon for each bot
  WeaponType weapon_type_ {}; // current weapon type
  BurstMode weapon_burst_mode_ {}; // burst mode (famas/glock18, silencer)

  Pickup pickup_type_ {}; // type of entity which needs to be used/picked up
  edict_t *pickup_item_ {}; // pointer to entity of item to use/pickup
  ystl::Array<edict_t *> ignored_items_ {}; // list of pointers to entity to ignore for pickup
  uint32_t dropped_dry_weapons_mask_ {}; // dry weapons swapped away, never worth re-picking

  // ammo
  ystl::FixedArray<int32_t, kMaxWeapons> ammo_in_clip_ {}; // ammo in clip for each weapons
  ystl::FixedArray<int32_t, MAX_AMMO_SLOTS> ammo_ {}; // total ammo amounts

  // day of defeat: the weapon in the hands by the id of the server and the ammo in its clip (255 when it shows no clip)
  int dod_weapon_ {};
  int dod_clip_ {};
  bool dod_secondary_ {}; // the secondary fire is wanted on purpose (the strike of a rifle), it is masked out otherwise
  float dod_last_shot_ {}; // time of the last trigger pull
  float dod_rocket_time_ {}; // time when the launcher is on the shoulder and can fire
  float dod_heat_ {}; // heat of the barrel of the mg42 as the server counts it: 3 a shot, 99 stops the gun
  float dod_heat_time_ {}; // time of the last change of the heat
  bool dod_overheated_ {}; // the trigger is released until the barrel has cooled down
  int dod_gren_state_ {}; // the throw of a grenade: 0 none, 1 drawing, 2 waiting for the draw, 3 holding the button, 4 released
  float dod_gren_time_ {}; // the next throw is allowed after it, in the states of the throw the time of the next step
  float dod_gren_deadline_ {}; // the throw is given up after it
  bool dod_sprint_ {}; // the speed key is held: 330 instead of 220, at the cost of the stamina
  float dod_flee_until_ {}; // the bot runs away from a live grenade until this time
  ystl::Vector dod_flee_dir_ {}; // direction of the escape
  float dod_prone_time_ {}; // the prone and the bipod change no faster than once in 1.2 s (the server holds the prone for a second)
  int dod_allies_code_ {}; // the GameRules message: 1 paratroopers, 2 infinite lives, 4 british
  int dod_axis_code_ {}; // 1 paratroopers, 2 infinite lives, 4 clan warmup
  int dod_class_ {}; // the class the bot asked for last
  float dod_class_time_ {}; // when it asked
  bool dod_class_chosen_ {}; // the class of the join is asked for
  bool dod_class_refused_ {}; // the server said the class is full
  int dod_class_tries_ {}; // the asks since the last spawn
  int dod_deaths_row_ {}; // the deaths in a row without a kill (the tilt)
  int dod_tilt_limit_ {3}; // the deaths in a row after which the bot changes its class
  float dod_health_ {}; // health of the last think, a loss of it is the damage (the game sends no damage message)
  float dod_scope_time_ {}; // time when the scope of a sniper rifle can be toggled again
  uint32_t dod_dry_mask_ {}; // the weapons the bot saw empty with no ammo left (bit = id of the server)
  int dod_point_ { -1 }; // the control point the bot goes to or holds, the number in dod::Points ()
  bool dod_defend_ {}; // the point is the team's own, the bot guards it instead of taking it
  bool dod_dash_ {}; // the bot runs to the point past the enemies that are far and have not hurt it
  int dod_flank_ {}; // the way round to the point: 0 not decided yet, 1 on the way to dod_via_, 2 straight (decided or done)
  int dod_via_ { -1 }; // the node of the flank route the bot goes through
  int dod_flank_point_ { -1 }; // the point the flank was made for
  float dod_flank_until_ {}; // the flank is given up after it
  float dod_hurt_time_ {}; // when the bot lost health last
  int dod_destroy_ { -1 }; // the breakable the bot shoots at, the number in dod::Destroys ()
  float dod_destroy_pause_ {}; // the breakables are left alone until this time (no clear sight of it from the node)
  int dod_object_ { -1 }; // the object the bot fetches or carries, the number in dod::Objects ()
  bool dod_carry_ {}; // the bot carries the object
  bool dod_recover_ {}; // the object of the bot's side lies dropped, the bot goes to touch it (the game sends it home)
  int dod_spot_ { -1 }; // the spot of the annotation the bot goes to or holds (a sniper rifle, a machine gun, a launcher), the number in dod::Spots ()
  int dod_spot_last_ { -1 }; // the spot it held last, another one is chosen after the hold
  ystl::Vector dod_watch_ {}; // the point the bot on a spot covers, it looks at it while it holds the spot
  ystl::Vector dod_mark_ {}; // where the bot was when it last made progress on the way
  float dod_mark_time_ {}; // and when
  float dod_idle_ {}; // how long it has stood still on a walking task
  bool dod_idle_noted_ {}; // the stand was written down already (once for a stand)
  float dod_object_pause_ {}; // the object is left alone until this time (the touch did not take it)
  float dod_jump_time_ {}; // when the last jump was let through: a player has no stamina to hop on and on, so the jumps are spaced out
  bool dod_jump_planned_ {}; // the jump button of this think comes from a link of the graph (not from the answer to a collision)
  float dod_fire_lock_ {}; // the weapon is hidden (the client of the game hides it for 1.5 s after the stance change), the fire buttons are held back until this time
  float dod_zone_time_ {}; // when the bot came to the sandbag zone it holds, it gives the zone up when it is not inside after a few seconds
  int dod_zone_flags_ {}; // what the hold of the zone has counted already: 1 the zone was taken, 2 the weapon was set on the sandbags

  // day of defeat: the order of a player the bot carries out (a voice command of the game), and the voice of the bot itself
  DodOrder dod_order_ { DodOrder::None };
  edict_t *dod_order_owner_ {}; // who gave it: the one to follow, to come to
  ystl::Vector dod_order_pos_ {}; // where it points when nobody is to follow (hold: the place, fallback: the spawn, backup: where the caller was)
  float dod_order_until_ {}; // the order ends then
  bool dod_order_fresh_ {}; // the order has just been given: the bot drops its walk and its hold at the next think
  float dod_order_regoal_ {}; // when the bot chose a new goal last because the player moved on
  ystl::Vector dod_order_watch_ {}; // hold: the point the player looked at when he gave the order, the bot watches it
  float dod_voice_time_ {}; // when the bot used a voice command last
  const char *dod_voice_said_ {}; // and which one (a name of the table of the voice commands)
  edict_t *dod_callout_enemy_ {}; // the enemy the bot called out last
  float dod_callout_time_ {}; // and when
  float dod_backup_call_time_ {}; // when the bot called for backup last
  float dod_nest_time_ {}; // when the bot looked at its enemy for a machine gun nest last
  int dod_nest_version_ {}; // the version of the nests the bot knows of (dod::NestVersion)
  float dod_spot_since_ {}; // when the ten seconds of the hold of the spot of its role began (0 when the bot is not at the spot)
  float dod_spot_contact_ {}; // when the bot saw an enemy from the spot last

  // firing
  ystl::IntervalTimer last_fired_timer_ {}; // time to last firing

  // equipment
  bool has_defuser_ {}; // does bot has defuser
  bool has_nvg_ {}; // does bot has nightvision goggles
  bool uses_nvg_ {}; // does nightvision goggles turned on
  bool has_c4_ {}; // does bot has c4 bomb
};

} // namespace bot
