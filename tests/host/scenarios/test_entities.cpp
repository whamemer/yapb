//
// YaPB test host: unit/entities_forward.
//
// SPDX-License-Identifier: Unlicense
//
// Per-file coverage for entities.cpp (included into linkage.cpp under
// LINKENT_STATIC): the ForwardEntityHelper resolve/call-through legs and
// every LINK_ENTITY forwarder (unresolvable in-harness, must no-op safely).
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

// entities.cpp has no header declaration (test-only accessor, no production code)
void ForwardEntityHelper (EntityProto &addr, const char *name, entvars_t *pev);

// linkents carry C linkage via YSTL_EXPORT, namespace is irrelevant for linkage
extern "C" {

void DelayedUse (entvars_t *pev);
void aiscripted_sequence (entvars_t *pev);
void ambient_generic (entvars_t *pev);
void ammo_30cal (entvars_t *pev);
void ammo_bar (entvars_t *pev);
void ammo_bazooka (entvars_t *pev);
void ammo_bren (entvars_t *pev);
void ammo_colt (entvars_t *pev);
void ammo_enfield (entvars_t *pev);
void ammo_fg42 (entvars_t *pev);
void ammo_garand (entvars_t *pev);
void ammo_generic_american (entvars_t *pev);
void ammo_generic_british (entvars_t *pev);
void ammo_generic_german (entvars_t *pev);
void ammo_greasegun (entvars_t *pev);
void ammo_k43 (entvars_t *pev);
void ammo_kar (entvars_t *pev);
void ammo_luger (entvars_t *pev);
void ammo_m1carbine (entvars_t *pev);
void ammo_mg34 (entvars_t *pev);
void ammo_mg42 (entvars_t *pev);
void ammo_mp40 (entvars_t *pev);
void ammo_mp44 (entvars_t *pev);
void ammo_piat (entvars_t *pev);
void ammo_pschreck (entvars_t *pev);
void ammo_scopedkar (entvars_t *pev);
void ammo_spring (entvars_t *pev);
void ammo_sten (entvars_t *pev);
void ammo_thompson (entvars_t *pev);
void ammo_webley (entvars_t *pev);
void beam (entvars_t *pev);
void button_target (entvars_t *pev);
void cine_blood (entvars_t *pev);
void controller_energy_ball (entvars_t *pev);
void controller_head_ball (entvars_t *pev);
void cycler (entvars_t *pev);
void cycler_prdroid (entvars_t *pev);
void cycler_sprite (entvars_t *pev);
void cycler_weapon (entvars_t *pev);
void cycler_wreckage (entvars_t *pev);
void dod_ammo (entvars_t *pev);
void dod_camera (entvars_t *pev);
void dod_capture_area (entvars_t *pev);
void dod_control_point (entvars_t *pev);
void dod_control_point_master (entvars_t *pev);
void dod_location (entvars_t *pev);
void dod_mapmarker (entvars_t *pev);
void dod_object (entvars_t *pev);
void dod_object_goal (entvars_t *pev);
void dod_point_relay (entvars_t *pev);
void dod_preround (entvars_t *pev);
void dod_round_timer (entvars_t *pev);
void dod_score_ent (entvars_t *pev);
void dod_stats (entvars_t *pev);
void dod_trigger_sandbag (entvars_t *pev);
void env_beam (entvars_t *pev);
void env_beverage (entvars_t *pev);
void env_blood (entvars_t *pev);
void env_bubbles (entvars_t *pev);
void env_customize (entvars_t *pev);
void env_debris (entvars_t *pev);
void env_explosion (entvars_t *pev);
void env_fade (entvars_t *pev);
void env_funnel (entvars_t *pev);
void env_global (entvars_t *pev);
void env_glow (entvars_t *pev);
void env_laser (entvars_t *pev);
void env_lightning (entvars_t *pev);
void env_message (entvars_t *pev);
void env_model (entvars_t *pev);
void env_rain (entvars_t *pev);
void env_render (entvars_t *pev);
void env_rocketshooter (entvars_t *pev);
void env_shake (entvars_t *pev);
void env_shooter (entvars_t *pev);
void env_sound (entvars_t *pev);
void env_spark (entvars_t *pev);
void env_sprite (entvars_t *pev);
void env_state (entvars_t *pev);
void env_warpball (entvars_t *pev);
void fireanddie (entvars_t *pev);
void func_breakable (entvars_t *pev);
void func_button (entvars_t *pev);
void func_conveyor (entvars_t *pev);
void func_door (entvars_t *pev);
void func_door_rotating (entvars_t *pev);
void func_friction (entvars_t *pev);
void func_guntarget (entvars_t *pev);
void func_illusionary (entvars_t *pev);
void func_ladder (entvars_t *pev);
void func_monsterclip (entvars_t *pev);
void func_mortar_field (entvars_t *pev);
void func_pendulum (entvars_t *pev);
void func_plat (entvars_t *pev);
void func_platrot (entvars_t *pev);
void func_pushable (entvars_t *pev);
void func_rot_button (entvars_t *pev);
void func_rotating (entvars_t *pev);
void func_tank (entvars_t *pev);
void func_tankcontrols (entvars_t *pev);
void func_tanklaser (entvars_t *pev);
void func_tankmortar (entvars_t *pev);
void func_tankrocket (entvars_t *pev);
void func_trackautochange (entvars_t *pev);
void func_trackchange (entvars_t *pev);
void func_tracktrain (entvars_t *pev);
void func_train (entvars_t *pev);
void func_traincontrols (entvars_t *pev);
void func_wall (entvars_t *pev);
void func_wall_toggle (entvars_t *pev);
void func_water (entvars_t *pev);
void game_counter (entvars_t *pev);
void game_counter_set (entvars_t *pev);
void game_end (entvars_t *pev);
void game_player_equip (entvars_t *pev);
void game_player_hurt (entvars_t *pev);
void game_player_team (entvars_t *pev);
void game_score (entvars_t *pev);
void game_team_master (entvars_t *pev);
void game_team_set (entvars_t *pev);
void game_text (entvars_t *pev);
void game_zone_player (entvars_t *pev);
void gibshooter (entvars_t *pev);
void grenade (entvars_t *pev);
void info_alias (entvars_t *pev);
void info_doddetect (entvars_t *pev);
void info_group (entvars_t *pev);
void info_initial_player_allies (entvars_t *pev);
void info_initial_player_axis (entvars_t *pev);
void info_intermission (entvars_t *pev);
void info_landmark (entvars_t *pev);
void info_node (entvars_t *pev);
void info_node_air (entvars_t *pev);
void info_null (entvars_t *pev);
void info_player_allies (entvars_t *pev);
void info_player_axis (entvars_t *pev);
void info_player_deathmatch (entvars_t *pev);
void info_player_observer (entvars_t *pev);
void info_player_start (entvars_t *pev);
void info_target (entvars_t *pev);
void info_teleport_destination (entvars_t *pev);
void infodecal (entvars_t *pev);
void item_sodacan (entvars_t *pev);
void light (entvars_t *pev);
void light_environment (entvars_t *pev);
void light_spot (entvars_t *pev);
void momentary_door (entvars_t *pev);
void momentary_rot_button (entvars_t *pev);
void monster_alien_controller (entvars_t *pev);
void monster_allied_barney (entvars_t *pev);
void monster_allied_grunt (entvars_t *pev);
void monster_alliedgrunt_dead (entvars_t *pev);
void monster_axis_grunt (entvars_t *pev);
void monster_axisgrunt_dead (entvars_t *pev);
void monster_cine2_hvyweapons (entvars_t *pev);
void monster_cine2_scientist (entvars_t *pev);
void monster_cine2_slave (entvars_t *pev);
void monster_cine3_barney (entvars_t *pev);
void monster_cine3_scientist (entvars_t *pev);
void monster_cine_barney (entvars_t *pev);
void monster_cine_panther (entvars_t *pev);
void monster_cine_scientist (entvars_t *pev);
void monster_cockroach (entvars_t *pev);
void monster_furniture (entvars_t *pev);
void monster_generic (entvars_t *pev);
void monster_hevsuit_dead (entvars_t *pev);
void monster_miniturret (entvars_t *pev);
void monster_mortar (entvars_t *pev);
void monster_rat (entvars_t *pev);
void monster_sarge_allies (entvars_t *pev);
void monster_sentry (entvars_t *pev);
void monster_turret (entvars_t *pev);
void multi_alias (entvars_t *pev);
void multi_manager (entvars_t *pev);
void multi_watcher (entvars_t *pev);
void multisource (entvars_t *pev);
void node_viewer (entvars_t *pev);
void node_viewer_fly (entvars_t *pev);
void node_viewer_human (entvars_t *pev);
void node_viewer_large (entvars_t *pev);
void para_roundtimer (entvars_t *pev);
void particle_shooter (entvars_t *pev);
void path_corner (entvars_t *pev);
void path_track (entvars_t *pev);
void player (entvars_t *pev);
void player_loadsaved (entvars_t *pev);
void player_weaponstrip (entvars_t *pev);
void scripted_action (entvars_t *pev);
void scripted_sentence (entvars_t *pev);
void scripted_sequence (entvars_t *pev);
void shell_bazooka (entvars_t *pev);
void shell_piat (entvars_t *pev);
void shell_pschreck (entvars_t *pev);
void soundent (entvars_t *pev);
void spark_shower (entvars_t *pev);
void speaker (entvars_t *pev);
void target_cdaudio (entvars_t *pev);
void test_effect (entvars_t *pev);
void testhull (entvars_t *pev);
void trigger (entvars_t *pev);
void trigger_auto (entvars_t *pev);
void trigger_autosave (entvars_t *pev);
void trigger_camera (entvars_t *pev);
void trigger_cdaudio (entvars_t *pev);
void trigger_changealias (entvars_t *pev);
void trigger_changelevel (entvars_t *pev);
void trigger_changetarget (entvars_t *pev);
void trigger_counter (entvars_t *pev);
void trigger_endsection (entvars_t *pev);
void trigger_gravity (entvars_t *pev);
void trigger_hurt (entvars_t *pev);
void trigger_lightstyle (entvars_t *pev);
void trigger_monsterjump (entvars_t *pev);
void trigger_multiple (entvars_t *pev);
void trigger_once (entvars_t *pev);
void trigger_push (entvars_t *pev);
void trigger_relay (entvars_t *pev);
void trigger_startpatrol (entvars_t *pev);
void trigger_teleport (entvars_t *pev);
void trigger_transition (entvars_t *pev);
void trip_beam (entvars_t *pev);
void watcher (entvars_t *pev);
void weapon_30cal (entvars_t *pev);
void weapon_amerknife (entvars_t *pev);
void weapon_bar (entvars_t *pev);
void weapon_bazooka (entvars_t *pev);
void weapon_bren (entvars_t *pev);
void weapon_colt (entvars_t *pev);
void weapon_enfield (entvars_t *pev);
void weapon_fg42 (entvars_t *pev);
void weapon_garand (entvars_t *pev);
void weapon_gerknife (entvars_t *pev);
void weapon_greasegun (entvars_t *pev);
void weapon_handgrenade (entvars_t *pev);
void weapon_handgrenade_ex (entvars_t *pev);
void weapon_k43 (entvars_t *pev);
void weapon_kar (entvars_t *pev);
void weapon_luger (entvars_t *pev);
void weapon_m1carbine (entvars_t *pev);
void weapon_mg34 (entvars_t *pev);
void weapon_mg42 (entvars_t *pev);
void weapon_mp40 (entvars_t *pev);
void weapon_mp44 (entvars_t *pev);
void weapon_piat (entvars_t *pev);
void weapon_pschreck (entvars_t *pev);
void weapon_scopedenfield (entvars_t *pev);
void weapon_scopedfg42 (entvars_t *pev);
void weapon_scopedkar (entvars_t *pev);
void weapon_spade (entvars_t *pev);
void weapon_spring (entvars_t *pev);
void weapon_sten (entvars_t *pev);
void weapon_stickgrenade (entvars_t *pev);
void weapon_stickgrenade_ex (entvars_t *pev);
void weapon_thompson (entvars_t *pev);
void weapon_webley (entvars_t *pev);
void weaponbox (entvars_t *pev);
void world_items (entvars_t *pev);
void worldspawn (entvars_t *pev);

} // extern "C"

namespace {

void BootEntities (testhost::FakeEngine &engine, testhost::FakeGameApi &gamedll) {
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDLL, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }
}

bool g_forward_hit = false;

void ForwardProbe (entvars_t *) {
  g_forward_hit = true;
}

} // namespace

TEST_CASE ("unit/entities_forward") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootEntities (engine, gamedll);

  // ...unresolvable names leave the slot null and never call...
  {
    EntityProto addr = nullptr;
    ForwardEntityHelper (addr, "no_such_entity_xyz_123", nullptr);
    CHECK (addr == nullptr);
  }

  // ...a preset address skips the resolve and calls straight through...
  {
    EntityProto addr = &ForwardProbe;
    g_forward_hit = false;
    ForwardEntityHelper (addr, "no_such_entity_xyz_123", nullptr);
    CHECK (g_forward_hit);
    CHECK (addr == &ForwardProbe);
  }

  // ...every linkent forwarder is callable with a null pev and no-ops
  // ...when the gamedll has no such symbol (harness has none)...
  DelayedUse (nullptr);
  aiscripted_sequence (nullptr);
  ambient_generic (nullptr);
  ammo_30cal (nullptr);
  ammo_bar (nullptr);
  ammo_bazooka (nullptr);
  ammo_bren (nullptr);
  ammo_colt (nullptr);
  ammo_enfield (nullptr);
  ammo_fg42 (nullptr);
  ammo_garand (nullptr);
  ammo_generic_american (nullptr);
  ammo_generic_british (nullptr);
  ammo_generic_german (nullptr);
  ammo_greasegun (nullptr);
  ammo_k43 (nullptr);
  ammo_kar (nullptr);
  ammo_luger (nullptr);
  ammo_m1carbine (nullptr);
  ammo_mg34 (nullptr);
  ammo_mg42 (nullptr);
  ammo_mp40 (nullptr);
  ammo_mp44 (nullptr);
  ammo_piat (nullptr);
  ammo_pschreck (nullptr);
  ammo_scopedkar (nullptr);
  ammo_spring (nullptr);
  ammo_sten (nullptr);
  ammo_thompson (nullptr);
  ammo_webley (nullptr);
  beam (nullptr);
  button_target (nullptr);
  cine_blood (nullptr);
  controller_energy_ball (nullptr);
  controller_head_ball (nullptr);
  cycler (nullptr);
  cycler_prdroid (nullptr);
  cycler_sprite (nullptr);
  cycler_weapon (nullptr);
  cycler_wreckage (nullptr);
  dod_ammo (nullptr);
  dod_camera (nullptr);
  dod_capture_area (nullptr);
  dod_control_point (nullptr);
  dod_control_point_master (nullptr);
  dod_location (nullptr);
  dod_mapmarker (nullptr);
  dod_object (nullptr);
  dod_object_goal (nullptr);
  dod_point_relay (nullptr);
  dod_preround (nullptr);
  dod_round_timer (nullptr);
  dod_score_ent (nullptr);
  dod_stats (nullptr);
  dod_trigger_sandbag (nullptr);
  env_beam (nullptr);
  env_beverage (nullptr);
  env_blood (nullptr);
  env_bubbles (nullptr);
  env_customize (nullptr);
  env_debris (nullptr);
  env_explosion (nullptr);
  env_fade (nullptr);
  env_funnel (nullptr);
  env_global (nullptr);
  env_glow (nullptr);
  env_laser (nullptr);
  env_lightning (nullptr);
  env_message (nullptr);
  env_model (nullptr);
  env_rain (nullptr);
  env_render (nullptr);
  env_rocketshooter (nullptr);
  env_shake (nullptr);
  env_shooter (nullptr);
  env_sound (nullptr);
  env_spark (nullptr);
  env_sprite (nullptr);
  env_state (nullptr);
  env_warpball (nullptr);
  fireanddie (nullptr);
  func_breakable (nullptr);
  func_button (nullptr);
  func_conveyor (nullptr);
  func_door (nullptr);
  func_door_rotating (nullptr);
  func_friction (nullptr);
  func_guntarget (nullptr);
  func_illusionary (nullptr);
  func_ladder (nullptr);
  func_monsterclip (nullptr);
  func_mortar_field (nullptr);
  func_pendulum (nullptr);
  func_plat (nullptr);
  func_platrot (nullptr);
  func_pushable (nullptr);
  func_rot_button (nullptr);
  func_rotating (nullptr);
  func_tank (nullptr);
  func_tankcontrols (nullptr);
  func_tanklaser (nullptr);
  func_tankmortar (nullptr);
  func_tankrocket (nullptr);
  func_trackautochange (nullptr);
  func_trackchange (nullptr);
  func_tracktrain (nullptr);
  func_train (nullptr);
  func_traincontrols (nullptr);
  func_wall (nullptr);
  func_wall_toggle (nullptr);
  func_water (nullptr);
  game_counter (nullptr);
  game_counter_set (nullptr);
  game_end (nullptr);
  game_player_equip (nullptr);
  game_player_hurt (nullptr);
  game_player_team (nullptr);
  game_score (nullptr);
  game_team_master (nullptr);
  game_team_set (nullptr);
  game_text (nullptr);
  game_zone_player (nullptr);
  gibshooter (nullptr);
  grenade (nullptr);
  info_alias (nullptr);
  info_doddetect (nullptr);
  info_group (nullptr);
  info_initial_player_allies (nullptr);
  info_initial_player_axis (nullptr);
  info_intermission (nullptr);
  info_landmark (nullptr);
  info_node (nullptr);
  info_node_air (nullptr);
  info_null (nullptr);
  info_player_allies (nullptr);
  info_player_axis (nullptr);
  info_player_deathmatch (nullptr);
  info_player_observer (nullptr);
  info_player_start (nullptr);
  info_target (nullptr);
  info_teleport_destination (nullptr);
  infodecal (nullptr);
  item_sodacan (nullptr);
  light (nullptr);
  light_environment (nullptr);
  light_spot (nullptr);
  momentary_door (nullptr);
  momentary_rot_button (nullptr);
  monster_alien_controller (nullptr);
  monster_allied_barney (nullptr);
  monster_allied_grunt (nullptr);
  monster_alliedgrunt_dead (nullptr);
  monster_axis_grunt (nullptr);
  monster_axisgrunt_dead (nullptr);
  monster_cine2_hvyweapons (nullptr);
  monster_cine2_scientist (nullptr);
  monster_cine2_slave (nullptr);
  monster_cine3_barney (nullptr);
  monster_cine3_scientist (nullptr);
  monster_cine_barney (nullptr);
  monster_cine_panther (nullptr);
  monster_cine_scientist (nullptr);
  monster_cockroach (nullptr);
  monster_furniture (nullptr);
  monster_generic (nullptr);
  monster_hevsuit_dead (nullptr);
  monster_miniturret (nullptr);
  monster_mortar (nullptr);
  monster_rat (nullptr);
  monster_sarge_allies (nullptr);
  monster_sentry (nullptr);
  monster_turret (nullptr);
  multi_alias (nullptr);
  multi_manager (nullptr);
  multi_watcher (nullptr);
  multisource (nullptr);
  node_viewer (nullptr);
  node_viewer_fly (nullptr);
  node_viewer_human (nullptr);
  node_viewer_large (nullptr);
  para_roundtimer (nullptr);
  particle_shooter (nullptr);
  path_corner (nullptr);
  path_track (nullptr);
  player (nullptr);
  player_loadsaved (nullptr);
  player_weaponstrip (nullptr);
  scripted_action (nullptr);
  scripted_sentence (nullptr);
  scripted_sequence (nullptr);
  shell_bazooka (nullptr);
  shell_piat (nullptr);
  shell_pschreck (nullptr);
  soundent (nullptr);
  spark_shower (nullptr);
  speaker (nullptr);
  target_cdaudio (nullptr);
  test_effect (nullptr);
  testhull (nullptr);
  trigger (nullptr);
  trigger_auto (nullptr);
  trigger_autosave (nullptr);
  trigger_camera (nullptr);
  trigger_cdaudio (nullptr);
  trigger_changealias (nullptr);
  trigger_changelevel (nullptr);
  trigger_changetarget (nullptr);
  trigger_counter (nullptr);
  trigger_endsection (nullptr);
  trigger_gravity (nullptr);
  trigger_hurt (nullptr);
  trigger_lightstyle (nullptr);
  trigger_monsterjump (nullptr);
  trigger_multiple (nullptr);
  trigger_once (nullptr);
  trigger_push (nullptr);
  trigger_relay (nullptr);
  trigger_startpatrol (nullptr);
  trigger_teleport (nullptr);
  trigger_transition (nullptr);
  trip_beam (nullptr);
  watcher (nullptr);
  weapon_30cal (nullptr);
  weapon_amerknife (nullptr);
  weapon_bar (nullptr);
  weapon_bazooka (nullptr);
  weapon_bren (nullptr);
  weapon_colt (nullptr);
  weapon_enfield (nullptr);
  weapon_fg42 (nullptr);
  weapon_garand (nullptr);
  weapon_gerknife (nullptr);
  weapon_greasegun (nullptr);
  weapon_handgrenade (nullptr);
  weapon_handgrenade_ex (nullptr);
  weapon_k43 (nullptr);
  weapon_kar (nullptr);
  weapon_luger (nullptr);
  weapon_m1carbine (nullptr);
  weapon_mg34 (nullptr);
  weapon_mg42 (nullptr);
  weapon_mp40 (nullptr);
  weapon_mp44 (nullptr);
  weapon_piat (nullptr);
  weapon_pschreck (nullptr);
  weapon_scopedenfield (nullptr);
  weapon_scopedfg42 (nullptr);
  weapon_scopedkar (nullptr);
  weapon_spade (nullptr);
  weapon_spring (nullptr);
  weapon_sten (nullptr);
  weapon_stickgrenade (nullptr);
  weapon_stickgrenade_ex (nullptr);
  weapon_thompson (nullptr);
  weapon_webley (nullptr);
  weaponbox (nullptr);
  world_items (nullptr);
  worldspawn (nullptr);

  CHECK (true);
}

} // namespace bot
