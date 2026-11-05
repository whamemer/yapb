//
// YaPB test host: unit/weapons_{fire,arms,pickup}.
//
// SPDX-License-Identifier: Unlicense
//
// Per-file coverage for weapons.cpp through a test-only hook (friend, no
// production behavior changes): penetration methods, firing pauses, zoom
// and burst selectors, weapon bookkeeping, the reload machine and the
// pickup pipeline. Randomness is pinned via exact modes and extreme
// chances, never asserted on.
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

struct WeaponsHook {
  static void SetStates (Bot &bot, Sense states) {
    bot.states_ = states;
  }
  static void SetReloading (Bot &bot, bool value) {
    bot.reload_data_.is_reloading = value;
  }
  static void SetReloadState (Bot &bot, Reload state) {
    bot.reload_data_.state = state;
  }
  static Reload ReloadState (Bot &bot) {
    return bot.reload_data_.state;
  }
  static float ShootTime (Bot &bot) {
    return bot.shoot_time_;
  }
  static void SetShootTime (Bot &bot, float value) {
    bot.shoot_time_ = value;
  }
  static void SetWantsFire (Bot &bot, bool value) {
    bot.wants_to_fire_ = value;
  }
  static void SetUsingGrenade (Bot &bot, bool value) {
    bot.is_using_grenade_ = value;
  }
  static ystl::RWrand &Rng (Bot &bot) {
    return bot.rg;
  }
  static bool Penetrable (Bot &bot, const ystl::Vector &dest) {
    return bot.IsPenetrableObstacle (dest);
  }
  static bool PenetrableCached (Bot &bot, const ystl::Vector &dest) {
    return bot.IsPenetrableObstacleCached (dest);
  }
  static bool PauseFiring (Bot &bot, float distance) {
    return bot.NeedToPauseFiring (distance);
  }
  static void DoFire (Bot &bot) {
    bot.DoFireWeapons ();
  }
  static void Fire (Bot &bot) {
    bot.FireWeapons ();
  }
  static int BestPrimary (Bot &bot) {
    return bot.GetBestPrimaryCarriedIndex ();
  }
  static int BestOwned (Bot &bot) {
    return bot.GetBestOwnedWeaponIndex ();
  }
  static int BestPistol (Bot &bot) {
    return bot.GetBestOwnedPistolIndex ();
  }
  static bool LowAmmo (Bot &bot, Weapon id, float factor) {
    return bot.IsLowOnAmmo (id, factor);
  }
  static bool AnyAmmo (Bot &bot) {
    return bot.HasAnyAmmo ();
  }
  static void SelectBest (Bot &bot) {
    bot.SelectBestWeapon ();
  }
  static int GetAmmo (Bot &bot, Weapon id) {
    return bot.GetAmmo (id);
  }
  static void SelectByIndex (Bot &bot, int index) {
    bot.SelectWeaponByIndex (index);
  }
  static void CheckReload (Bot &bot) {
    bot.CheckReload ();
  }
  static void Pickups (Bot &bot) {
    bot.UpdatePickups ();
  }
  static bool PickupBlocked (Bot &bot) {
    return bot.IsPickupBlocked ();
  }
  static bool ValidateType (Bot &bot, edict_t *ent, Pickup type) {
    return bot.ValidatePickupByType (ent, type);
  }
  static void Finalize (Bot &bot) {
    bot.FinalizePickup ();
  }
  static void EnsureClear (Bot &bot) {
    bot.EnsurePickupEntitiesClear ();
  }
  static bool SmokeBlocked (Bot &bot, const ystl::Vector &from, const ystl::Vector &to) {
    return bot.IsLineBlockedBySmoke (from, to);
  }
  static ystl::Twin<bool, Pickup> Classify (Bot &bot, edict_t *ent) {
    return bot.ClassifyPickupType (ent);
  }
  static bool HasPrimary (Bot &bot) {
    return bot.HasPrimaryWeapon ();
  }
  static bool HasSecondary (Bot &bot) {
    return bot.HasSecondaryWeapon ();
  }
  static bool HasShield (Bot &bot) {
    return bot.HasShield ();
  }
  static bool ShieldDrawn (Bot &bot) {
    return bot.IsShieldDrawn ();
  }
  static bool EnemyShield (Bot &bot, edict_t *enemy) {
    return bot.IsEnemyBehindShield (enemy);
  }
  static int BestSecondary (Bot &bot) {
    return bot.GetBestSecondaryCarriedIndex ();
  }
  static bool RateGround (Bot &bot, edict_t *ent) {
    return bot.RateGroundWeapon (ent);
  }
  static bool HasAnyWeapons (Bot &bot) {
    return bot.HasAnyWeapons ();
  }
  static bool HasAnyAmmoInClip (Bot &bot) {
    return bot.HasAnyAmmoInClip ();
  }
  static void Silencer (Bot &bot) {
    bot.CheckSilencer ();
  }
  static Pickup CheckAmmo (Bot &bot, ystl::StringRef model) {
    return bot.CheckAmmoAndKitsPickup (model);
  }
  static bool ValidateExisting (Bot &bot, float radius_sq) {
    return bot.ValidateExistingPickup (game_state.GetInterestingEntities (), radius_sq);
  }
  static void SetLook (Bot &bot, const ystl::Vector &value) {
    bot.look_at_ = value;
  }
  static void SetEnemy (Bot &bot, edict_t *value) {
    bot.enemy_ = value;
  }
  static void SetEnemyOrigin (Bot &bot, const ystl::Vector &value) {
    bot.enemy_origin_ = value;
  }
  static void SetAimFlags (Bot &bot, AimFlags value) {
    bot.aim_flags_ = value;
  }
  static void SetOldButtons (Bot &bot, int value) {
    bot.old_buttons_ = value;
  }
  static void SetFirePause (Bot &bot, float value) {
    bot.fire_pause_ = value;
  }
  static void SetHealth (Bot &bot, float value) {
    bot.health_value_ = value;
  }
  static void SetProgress (Bot &bot, bool value) {
    bot.has_progress_bar_ = value;
  }
  static void SetStabUnaware (Bot &bot, bool value) {
    bot.stab_unaware_ = value;
  }
  static void SetStabEnemy (Bot &bot, edict_t *value) {
    bot.stab_unaware_enemy_ = value;
  }
  static void StartBlind (Bot &bot, float duration) {
    bot.blind_timer_.start (duration);
  }
  static void ClearBlind (Bot &bot) {
    bot.blind_timer_.invalidate ();
  }
  static void StartShootDead (Bot &bot, float duration) {
    bot.shoot_at_dead_timer_.start (duration);
  }
  static void ClearShootDead (Bot &bot) {
    bot.shoot_at_dead_timer_.invalidate ();
  }
  static void StartStabTimer (Bot &bot, float duration) {
    bot.stab_unaware_timer_.start (duration);
  }
  static void ClearNoAmmo (Bot &bot) {
    bot.no_ammo_pickup_timer_.invalidate ();
  }
  static void StartNoAmmo (Bot &bot, float duration) {
    bot.no_ammo_pickup_timer_.start (duration);
  }
};

namespace {

// eight-node chain for node-backed paths
void BuildWeaponsGraph () {
  graph.Reset ();

  for (int i = 0; i < 8; ++i) {
    Path path {};
    path.origin = ystl::Vector (100.0f * i, 0.0f, 0.0f);
    path.number = i;
    path.light = kInvalidLightLevel;

    for (auto &link : path.links) {
      link.index = kInvalidNodeIndex;
    }
    graph.paths_.push (path);
  }

  auto link = [] (int from, int to) {
    for (auto &slot : graph.paths_[static_cast<size_t> (from)].links) {
      if (slot.index == kInvalidNodeIndex) {
        slot.index = static_cast<int16_t> (to);
        slot.distance = 100;
        return;
      }
    }
    HOST_REQUIRE (false);
  };

  for (int i = 0; i < 7; ++i) {
    link (i, i + 1);
    link (i + 1, i);
  }
  graph.PopulateNodes ();
  planner.Init ();
}

void BootWeapons (testhost::FakeEngine &engine, testhost::FakeCSApi &cs) {
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  HOST_REQUIRE (testhost::ResolveFakeCs (YAPB_TEST_GAMEDLL, cs));
  cs.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (cs.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }
  BuildWeaponsGraph ();

  HOST_REQUIRE (!graph.HasChanged ());
  HOST_REQUIRE (!analyzer.IsAnalyzing ());

  bots.InitQuota ();
  cv_quota.Set (10);
  practice.Load ();
}

// config index of a weapon id, -1 when absent
int ConfIndexOf (Weapon id) {
  const auto &tab = conf.GetWeapons ();

  for (int i = 0; i < tab.size<int32_t> (); ++i) {
    if (tab[i].id == id) {
      return i;
    }
  }
  return -1;
}

} // namespace

TEST_CASE ("unit/weapons_materials") {
  ::remove ("sound/materials.txt");

  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootWeapons (engine, cs);

  bots.Addbot ("MatA", Difficulty::Expert, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *bot = testhost::FindBot ("MatA");
  HOST_REQUIRE (bot != nullptr);
  bot->pev->origin = ystl::Vector (100.0f, 0.0f, 0.0f);
  bot->pev->view_ofs = ystl::Vector (0.0f, 0.0f, 28.0f);
  bot->pev->v_angle = ystl::Vector (0.0f, 0.0f, 0.0f);
  bot->team_ = Team::Terrorist;
  bot->current_weapon_ = Weapon::AK47;

  // no materials list: everything counts as concrete and method four delegates
  // to the cheapest check, so the staged entry/exit wall still punches through
  CHECK (!conf.HasMaterialTypes ());
  CHECK (conf.GetMaterialType ("WOOD") == 'C');

  int calls = 0;
  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([&calls] (const float *, const float *, int, edict_t *, TraceResult *out) {
    ++calls;

    out->flFraction = 0.5f;
    out->vecEndPos[0] = calls == 1 ? 250.0f : 325.0f;
    out->vecEndPos[1] = 0.0f;
    out->vecEndPos[2] = 28.0f;
  });
  engine.SetPointContentsHook ([] (const float *v) {
    return (v[0] >= 250.0f && v[0] <= 325.0f) ? CONTENTS_SOLID : CONTENTS_EMPTY;
  });
  cv_shoots_thru_walls.Set (4);
  CHECK (WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));
  CHECK (calls == 2);

  engine.SetTraceLineHook (nullptr);
  engine.SetPointContentsHook (nullptr);
  cv_shoots_thru_walls.Set (2);

  bots.Destroy ();
}

} // namespace bot
