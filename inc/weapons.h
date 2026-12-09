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
  Button
};

// the kinds of weapons the generic code of the bot knows (the weapons of day of defeat map to them: dod::TypeOfRole)
enum class WeaponType : int32_t {
  None,
  Melee,
  Pistol,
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
  ystl::IntervalTimer last_weapon_switch_timer_ {}; // time of last weapon switch to prevent rapid switching

  ystl::CountdownTimer sniper_stop_timer_ {}; // bot switched to other weapon

  // grenade
  bool is_using_grenade_ {}; // bot currently using grenade
  ystl::Vector throw_ {}; // origin of node to throw grenades

public:
  // fields accessed from external code (message.cpp, control.cpp) weapon state
  WeaponType weapon_type_ {}; // current weapon type

  Pickup pickup_type_ {}; // type of entity which needs to be used/picked up
  edict_t *pickup_item_ {}; // pointer to entity of item to use/pickup

  // ammo
  ystl::FixedArray<int32_t, MAX_AMMO_SLOTS> ammo_ {}; // total ammo amounts

  // day of defeat: the weapon in the hands by the id of the server and the ammo in its clip (255 when it shows no clip)
  int dod_weapon_ {};
  int dod_clip_ {};
  bool dod_secondary_ {}; // the secondary fire is wanted on purpose (the strike of a rifle), it is masked out otherwise
  float dod_last_shot_ {}; // time of the last trigger pull
  float dod_rocket_time_ {}; // time when the launcher is on the shoulder and can fire
  const char *dod_fire_why_ { "" }; // the way the last trigger pull went (the report of a fight: the weapon in the hands, the switch, the launcher not up)
  float dod_heat_ {}; // heat of the barrel of the mg42 as the server counts it: 3 a shot, 99 stops the gun
  float dod_heat_time_ {}; // time of the last change of the heat
  bool dod_overheated_ {}; // the trigger is released until the barrel has cooled down
  int dod_gren_state_ {}; // the throw of a grenade: 0 none, 1 drawing, 2 waiting for the draw, 3 holding the button, 4 released
  float dod_gren_time_ {}; // the next throw is allowed after it, in the states of the throw the time of the next step
  float dod_gren_deadline_ {}; // the throw is given up after it
  ystl::Vector dod_gren_miss_ {}; // the miss of the throw, by the difficulty (the aim point is moved by it for the whole throw)
  bool dod_sprint_ {}; // the speed key is held: 330 instead of 220, at the cost of the stamina
  float dod_sprint_grace_ {}; // a sprint broken off until this time goes on with the stamina of a sprint, not of a new start
  float dod_walk_decide_ {}; // the quiet walk near a heard enemy is decided again after this time (a roll every frame made it nearly certain)
  bool dod_walk_ {}; // the last decision: the bot walks quietly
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
  float dod_destroy_pause_ {}; // the breakables are left alone until this time (no launcher, or no clear sight from any place)
  int dod_destroy_blocked_[4] { -1, -1, -1, -1 }; // the places to shoot from the sight was blocked at (a friend, a box), not taken again for a while
  float dod_destroy_blocked_until_ {}; // they are forgotten after it
  float dod_destroy_log_ {}; // the next line about the shooting of a breakable in the log of the test matches
  const char *dod_goal_why_ { "-" }; // the way the last goal was chosen (the report of the test matches)
  float dod_destroy_aim_ {}; // the last time the bot aimed its launcher at a breakable (the launcher stays on the shoulder with no enemy then)
  int dod_object_ { -1 }; // the object the bot fetches or carries, the number in dod::Objects ()
  bool dod_carry_ {}; // the bot carries the object
  bool dod_recover_ {}; // the object of the bot's side lies dropped, the bot goes to touch it (the game sends it home)
  int dod_spot_ { -1 }; // the spot of the annotation the bot goes to or holds (a sniper rifle, a machine gun, a launcher), the number in dod::Spots ()
  int dod_spot_last_ { -1 }; // the spot it held last, another one is chosen after the hold
  ystl::Vector dod_watch_ {}; // the point the bot on a spot covers, it looks at it while it holds the spot
  ystl::Vector dod_mark_ {}; // where the bot was when it last made progress on the way
  float dod_mark_time_ {}; // and when
  int dod_node_mark_ { -1 }; // the node the bot walked to when it last reached one
  float dod_node_mark_time_ {}; // and when (a bot that runs into a wall or jumps at it moves, but reaches no node)
  bool dod_jumped_ {}; // it pressed the jump since the mark
  float dod_idle_ {}; // how long it has stood still on a walking task
  bool dod_idle_noted_ {}; // the stand was written down already (once for a stand)
  int dod_trip_goal_ { -1 }; // the goal node of the walk the bot is on (the turns back are counted against it)
  ystl::Vector dod_trip_from_ {}; // where the bot was when it got that goal
  ystl::String dod_trip_purpose_ {}; // and what it was after
  int dod_trip_before_ { -1 }; // the goal before that one (a bot sent back to it is a shuttle)
  ystl::String dod_trip_before_purpose_ {};
  float dod_object_pause_ {}; // the object is left alone until this time (the touch did not take it)
  float dod_carry_inside_ {}; // the carrier came into the area of its point at this time, 0 outside it
  float dod_jump_time_ {}; // when the last jump was let through: a player has no stamina to hop on and on, so the jumps are spaced out
  bool dod_jump_planned_ {}; // the jump button of this think comes from a link of the graph (not from the answer to a collision)
  float dod_fire_lock_ {}; // the weapon is hidden (the client of the game hides it for 1.5 s after the stance change), the fire buttons are held back until this time
  bool dod_deploy_set_ {}; // the angles the machine gun was deployed at are known
  float dod_deploy_yaw_ {}; // the view of the deployed gun stays within 45 degrees of this yaw
  float dod_deploy_pitch_ {}; // and within 20 degrees of this pitch
  float dod_deploy_out_ {}; // since when the enemy is out of that window, zero when he is in it
  float dod_level_check_ {}; // when the bot looks next whether it has dropped off the way under its node
  float dod_plant_until_ {}; // the carrier walks into the breakable its charge is set at until this time (the server takes the charge by the touch)
  ystl::Vector dod_plant_at_ {}; // the place on the surface of the breakable it walks to
  float dod_zone_time_ {}; // when the bot came to the sandbag zone it holds, it gives the zone up when it is not inside after a few seconds
  int dod_zone_flags_ {}; // what the hold of the zone has counted already: 1 the zone was taken, 2 the weapon was set on the sandbags
  ystl::Vector dod_ladder_sent_ {}; // the angles of the move the bot sent on a ladder last (the report of a stand on a ladder)
  int dod_ladder_strafe_ {}; // and the side key
  float dod_ladder_block_since_ {}; // since when the head of the bot climbing up a ladder is against the ceiling (0: it is not)
  bool dod_ladder_hop_ {}; // the bot pushes off the ladder with the jump key in this think (the hole over the ladder of dod_charlie)
  float dod_ladder_lateral_ {}; // the side offset of a free column over the ladder the bot moves to, 0 for the middle of the ladder
  float dod_ladder_pass_ {}; // the side offset the bot passes a player on the ladder in its way at
  float dod_ladder_pass_until_ {}; // until when it keeps to it
  edict_t *dod_escort_ {}; // the carrier of the side the bot goes with (near him, until he is at his area)
  float dod_escort_regoal_ {}; // when the bot chose a new goal last because the carrier moved on
  edict_t *dod_escort_last_ {}; // the carrier it went with last (it keeps to him)
  int dod_rescue_ { -1 }; // the point of the side an enemy is taking that the bot runs to
  float dod_rescue_check_ {}; // when the bot looked for such a point last
  bool dod_keeper_ {}; // the bot holds the area of the foremost point of the side, not a place in front of it
  float dod_last_resort_ {}; // the time a bot wedged in the map may give up its life again
  float dod_solid_check_ {}; // the time of the next check of the body of a still bot in the solid
  float dod_wave_check_ {}; // the next look of the bot at the wave it waits for
  float dod_wave_until_ {}; // the end of the wait for the wave, 0 when the bot does not wait
  int dod_wave_point_ { -1 }; // the point the bot has waited for its wave at (once in a life)
  bool dod_cover_ {}; // the bot goes with the launchers of its side to the place they shoot the breakable of a point from
  int dod_assault_ { -1 }; // the object of the enemy a friend goes to fetch that the bot storms the place of with him
  float dod_assault_check_ {}; // when the bot looked last for an object of the enemy nobody goes for
  float dod_reroute_at_ {}; // when a bot that stands on its way may make its way again from the nearest node it walks to
  ystl::Vector dod_door_hinge_ {}; // the hinge of the turning door the bot steps away from (it stands in the turn of the leaf)
  float dod_door_back_until_ {}; // until when it steps away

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
  float dod_spot_arrive_ {}; // when the bot came to the spot it holds (a quiet spot is given up)
  float dod_spot_contact_ {}; // when the bot saw an enemy from the spot last
  float dod_role_pause_ {}; // a gunner that left a quiet spot goes with the team until this time, no spot of its role is taken
  int dod_advance_node_ { -1 }; // the node in cover nearer to a far enemy the bot runs to in the fight (sturmbot advance)
  float dod_advance_until_ {}; // the run to it is given up after this time
  float dod_advance_next_ {}; // the next search for such a node

  // firing
  ystl::IntervalTimer last_fired_timer_ {}; // time to last firing

};

} // namespace bot
