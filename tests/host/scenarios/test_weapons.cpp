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
  static void SetJumpDrawn (Bot &bot, bool value) {
    bot.jump_knife_drawn_ = value;
  }
  static bool JumpDrawn (Bot &bot) {
    return bot.jump_knife_drawn_;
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
  static bool Zoom (Bot &bot, float distance) {
    return bot.CheckZoom (distance);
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
  static bool AnotherWithAmmo (Bot &bot, Weapon except) {
    return bot.HasAnotherWeaponWithAmmoInClip (except);
  }
  static bool AnyAmmo (Bot &bot) {
    return bot.HasAnyAmmo ();
  }
  static void SelectBest (Bot &bot) {
    bot.SelectBestWeapon ();
  }
  static void DrawKnife (Bot &bot, float dist_sq, float height) {
    bot.DrawKnifeForJump (dist_sq, height);
  }
  static void RestoreJump (Bot &bot) {
    bot.RestoreAfterJump ();
  }
  static void SelectSec (Bot &bot) {
    bot.SelectSecondary ();
  }
  static int GetAmmo (Bot &bot, Weapon id) {
    return bot.GetAmmo (id);
  }
  static void SelectByIndex (Bot &bot, int index) {
    bot.SelectWeaponByIndex (index);
  }
  static void SelectById (Bot &bot, Weapon id) {
    bot.SelectWeaponById (id);
  }
  static void Burst (Bot &bot, float distance) {
    bot.CheckBurstMode (distance);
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
  static void Handle (Bot &bot, float distance, Weapon id, int choosen) {
    bot.HandleWeapons (distance, 0, id, choosen);
  }
  static bool BadAtDistance (Bot &bot, int index, float distance) {
    return bot.IsWeaponBadAtDistance (index, distance);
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
  static Weapon BestNade (Bot &bot) {
    return bot.GetBestGrenadeCarriedId ();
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

TEST_CASE ("unit/weapons_pickup") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootWeapons (engine, cs);

  bots.Addbot ("WpnP", Difficulty::Normal, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  bots.Addbot ("WpnQ", Difficulty::Normal, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 2));

  Bot *bot = testhost::FindBot ("WpnP");
  Bot *other = testhost::FindBot ("WpnQ");
  HOST_REQUIRE (bot != nullptr && other != nullptr);
  bot->pev->origin = ystl::Vector (100.0f, 0.0f, 0.0f);
  bot->pev->view_ofs = ystl::Vector (0.0f, 0.0f, 28.0f);
  bot->team_ = Team::Terrorist;

  // pickup blocking follows creature, senses, ladder, task and mode...

  WeaponsHook::SetStates (*bot, Sense::SeeingEnemy);
  CHECK (WeaponsHook::PickupBlocked (*bot));
  WeaponsHook::SetStates (*bot, Sense::Invalid);

  bot->pev->movetype = MOVETYPE_FLY;
  CHECK (WeaponsHook::PickupBlocked (*bot));
  bot->pev->movetype = MOVETYPE_WALK;


  CHECK (WeaponsHook::PickupBlocked (*bot)); // nothing interesting yet

  // ...a custom item on the ground walks the whole pipeline, and the
  // shield on the ground is collected into the interesting list too...
  // (kit spawns first: pickup takes the first valid entity in list order)
  cv_pickup_custom_items.Set (1);
  const float shield_pos[3] = { 200.0f, 0.0f, 0.0f };

  edict_t *kit = engine.SpawnEntity ("item_healthkit");
  HOST_REQUIRE (kit != nullptr);
  kit->v.model = engine.AllocString ("models/w_medkit.mdl");
  engine.Funcs ().pfnSetOrigin (kit, shield_pos);

  edict_t *shield = engine.SpawnEntity ("weapon_shield");
  HOST_REQUIRE (shield != nullptr);
  engine.Funcs ().pfnSetOrigin (shield, shield_pos);

  engine.AdvanceTime (0.6f); // interesting-entity refresh runs every 0.5s
  game_state.UpdateInterestingEntities ();
  HOST_REQUIRE (game_state.HasInterestingEntities ());

  auto contains_ent = [] (edict_t *ent) {
    for (const auto &entry : game_state.GetInterestingEntities ()) {
      if (entry.ent == ent) {
        return true;
      }
    }
    return false;
  };

  CHECK (contains_ent (shield));
  CHECK (contains_ent (kit));
  CHECK (!WeaponsHook::PickupBlocked (*bot));

  WeaponsHook::Pickups (*bot);
  CHECK (bot->pickup_item_ == kit);
  CHECK (bot->pickup_type_ == Pickup::Items);

  // ...shield classification answers directly, gated by pickup_best...
  const auto shield_class = WeaponsHook::Classify (*bot, shield);
  CHECK (shield_class.first);
  CHECK (shield_class.second == Pickup::Shield);

  cv_pickup_best.Set (0);
  const auto shield_denied = WeaponsHook::Classify (*bot, shield);
  CHECK (!shield_denied.first);
  cv_pickup_best.Set (1);

  // ...type validation rejects elites, vips and owned primaries...
  bot->pev->weapons = ystl::to_underlying (ystl::bit (Weapon::Elite));
  CHECK (!WeaponsHook::ValidateType (*bot, shield, Pickup::Shield));
  bot->pev->weapons = 0;

  CHECK (WeaponsHook::ValidateType (*bot, shield, Pickup::Shield));

  edict_t *ammo = engine.SpawnEntity ("weaponbox");
  HOST_REQUIRE (ammo != nullptr);
  engine.Funcs ().pfnSetOrigin (ammo, shield_pos);
  ammo->v.model = engine.AllocString ("medkit.mdl");
  CHECK (WeaponsHook::ValidateType (*bot, ammo, Pickup::AmmoAndKits));

  ammo->v.model = engine.AllocString ("models/ak47.mdl");
  CHECK (!WeaponsHook::ValidateType (*bot, ammo, Pickup::AmmoAndKits));

  // ...finalizing keeps, conflicts and drops by height...
  WeaponsHook::Finalize (*bot);
  CHECK (bot->pickup_item_ == kit);

  other->is_alive_ = true;
  other->pickup_item_ = kit;
  WeaponsHook::Finalize (*bot);
  CHECK (bot->pickup_item_ == nullptr);
  CHECK (bot->pickup_type_ == Pickup::None);
  other->pickup_item_ = nullptr;
  other->is_alive_ = false;
  bot->pickup_item_ = kit;
  bot->pickup_type_ = Pickup::Items;

  bot->pickup_item_ = shield;
  bot->pickup_type_ = Pickup::Shield;
  shield->v.origin = ystl::Vector (200.0f, 0.0f, 500.0f);
  WeaponsHook::Finalize (*bot);
  CHECK (bot->pickup_item_ == nullptr);
  CHECK (bot->ignored_items_.size () == 1);
  shield->v.origin = ystl::Vector (200.0f, 0.0f, 0.0f);

  // ...stuck bots shed the pursuit, idle ones pass through...
  bot->pickup_item_ = nullptr;
  WeaponsHook::EnsureClear (*bot);
  CHECK (bot->pickup_item_ == nullptr);

  bot->pickup_item_ = shield;
  bot->pickup_type_ = Pickup::Shield;
  bot->StartTask (TaskId::PickupItem, 50.0f, kInvalidNodeIndex, 0.0f, true);
  WeaponsHook::EnsureClear (*bot);
  CHECK (bot->pickup_item_ == nullptr);
  CHECK (bot->pickup_type_ == Pickup::None);
  CHECK (bot->GetTaskId () != TaskId::PickupItem);

  // ...smoke on the sightline reads blocked, offset reads clear
  CHECK (!WeaponsHook::SmokeBlocked (*bot, ystl::Vector (0.0f, 0.0f, 0.0f), ystl::Vector (400.0f, 0.0f, 0.0f)));

  edict_t *smoke = engine.SpawnEntity ("grenade");
  HOST_REQUIRE (smoke != nullptr);
  smoke->v.model = engine.AllocString ("models/w_smokegrenade.mdl");
  smoke->v.flags |= FL_ONGROUND;
  const float smoke_pos[3] = { 200.0f, 0.0f, 0.0f };
  engine.Funcs ().pfnSetOrigin (smoke, smoke_pos);
  sounds.Acquire (smoke, "weapons/sg_explode.wav", 1.0f, 1.0f);
  engine.AdvanceTime (0.3f); // active-grenade refresh runs every 0.25s
  game_state.UpdateActiveGrenade ();
  HOST_REQUIRE (game_state.HasActiveGrenades ());
  CHECK (WeaponsHook::SmokeBlocked (*bot, ystl::Vector (0.0f, 0.0f, 0.0f), ystl::Vector (400.0f, 0.0f, 0.0f)));
  CHECK (!WeaponsHook::SmokeBlocked (*bot, ystl::Vector (0.0f, 500.0f, 0.0f), ystl::Vector (400.0f, 500.0f, 0.0f)));

  bots.Destroy ();
}

TEST_CASE ("unit/weapons_vault") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  // full material roster for the method-four multiplier table
  ystl::File::make_path ("sound");
  {
    ystl::File mat {};

    HOST_REQUIRE (mat.open ("sound/materials.txt", "wb"));

    constexpr char kMats[] = "M METAL\nC CONCRETE\nG GLASS\nV VENT\nT TILE\nP PLASTIC\nW WOOD\n";
    mat.write (kMats, sizeof (kMats) - 1);
    mat.close ();
  }
  BootWeapons (engine, cs);

  bots.Addbot ("WpnV", Difficulty::Normal, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *bot = testhost::FindBot ("WpnV");
  HOST_REQUIRE (bot != nullptr);
  bot->SetNewDifficulty (Difficulty::Expert);
  bot->pev->origin = ystl::Vector (100.0f, 0.0f, 0.0f);
  bot->pev->view_ofs = ystl::Vector (0.0f, 0.0f, 28.0f);
  bot->pev->v_angle = ystl::Vector (0.0f, 0.0f, 0.0f);
  bot->team_ = Team::Terrorist;
  bot->current_weapon_ = Weapon::AK47;

  // ...method one startsolid refuses, second-trace miss refuses...
  cv_shoots_thru_walls.Set (1);
  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *, const float *, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 1;
    out->fAllSolid = 0;
    out->pHit = nullptr;
    out->flFraction = 0.5f;
    out->vecEndPos[0] = 250.0f;
    out->vecEndPos[1] = 0.0f;
    out->vecEndPos[2] = 28.0f;
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *v1, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;

    if (v1[0] < 200.0f) {
      out->flFraction = 0.5f;
      out->vecEndPos[0] = 250.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->flFraction = 1.0f;
      out->vecEndPos[0] = v2[0];
      out->vecEndPos[1] = v2[1];
      out->vecEndPos[2] = v2[2];
    }
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  // ...far exit and high exit both refuse...
  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *, const float *, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;
    out->flFraction = 0.5f;
    out->vecEndPos[0] = 1125.0f;
    out->vecEndPos[1] = 0.0f;
    out->vecEndPos[2] = 28.0f;
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (2000.0f, 0.0f, 28.0f)));

  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *v1, const float *, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;
    out->flFraction = 0.5f;

    if (v1[0] < 200.0f) {
      out->vecEndPos[0] = 250.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->vecEndPos[0] = 325.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 400.0f;
    }
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  // ...method two thin wall near the foe punches, thick wall stops...
  cv_shoots_thru_walls.Set (2);
  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *v1, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;

    if (v1[0] < 340.0f) {
      out->flFraction = 0.5f;
      out->vecEndPos[0] = 350.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->flFraction = 1.0f;
      out->vecEndPos[0] = v2[0];
      out->vecEndPos[1] = v2[1];
      out->vecEndPos[2] = v2[2];
    }
  });
  engine.SetPointContentsHook ([] (const float *v) {
    return (v[0] >= 350.0f && v[0] <= 358.0f) ? CONTENTS_SOLID : CONTENTS_EMPTY;
  });
  CHECK (WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *v1, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;

    if (v1[0] < 140.0f) {
      out->flFraction = 0.5f;
      out->vecEndPos[0] = 150.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->flFraction = 1.0f;
      out->vecEndPos[0] = v2[0];
      out->vecEndPos[1] = v2[1];
      out->vecEndPos[2] = v2[2];
    }
  });
  engine.SetPointContentsHook ([] (const float *v) {
    return (v[0] >= 150.0f && v[0] <= 350.0f) ? CONTENTS_SOLID : CONTENTS_EMPTY;
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  // ...method three solid starts refuse, grinding refuses...
  cv_shoots_thru_walls.Set (3);
  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 1;
    out->fAllSolid = 1;
    out->pHit = nullptr;
    out->flFraction = 0.0f;
    out->vecEndPos[0] = v2[0];
    out->vecEndPos[1] = v2[1];
    out->vecEndPos[2] = v2[2];
  });
  engine.SetPointContentsHook (nullptr);
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  engine.AdvanceTime (0.2f);
  engine.SetTraceLineHook ([] (const float *, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 1;
    out->fAllSolid = 0;
    out->pHit = nullptr;
    out->flFraction = 0.0f;
    out->vecEndPos[0] = v2[0];
    out->vecEndPos[1] = v2[1];
    out->vecEndPos[2] = v2[2];
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  // ...method four each surface eats power, thin slabs punch...
  cv_shoots_thru_walls.Set (4);
  const char *kTextures[] = { "METAL", "GLASS", "VENT", "TILE", "PLASTIC" };

  for (int i = 0; i < 5; ++i) {
    const char *tex = kTextures[i];

    engine.AdvanceTime (0.3f);
    engine.SetTraceLineHook ([] (const float *v1, const float *, int, edict_t *, TraceResult *out) {
      out->fStartSolid = 0;
      out->fAllSolid = 0;
      out->pHit = nullptr;

      if (v1[0] < 240.0f) {
        out->flFraction = 0.5f;
        out->vecEndPos[0] = 240.0f;
        out->vecEndPos[1] = 0.0f;
        out->vecEndPos[2] = 28.0f;
      }
      else {
        out->flFraction = 1.0f;
        out->vecEndPos[0] = 400.0f;
        out->vecEndPos[1] = 0.0f;
        out->vecEndPos[2] = 28.0f;
      }
    });
    engine.SetPointContentsHook ([] (const float *v) {
      return (v[0] >= 240.0f && v[0] <= 248.0f) ? CONTENTS_SOLID : CONTENTS_EMPTY;
    });
    engine.SetTraceTextureHook ([tex] (edict_t *, const float *, const float *) -> const char * {
      return tex;
    });
    CHECK (WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));
  }

  // ...first-trace solid refuses, far walls and solid-to-foe refuse...
  engine.AdvanceTime (0.3f);
  engine.SetTraceLineHook ([] (const float *, const float *v2, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 1;
    out->fAllSolid = 0;
    out->pHit = nullptr;
    out->flFraction = 0.0f;
    out->vecEndPos[0] = v2[0];
    out->vecEndPos[1] = v2[1];
    out->vecEndPos[2] = v2[2];
  });
  engine.SetPointContentsHook ([] (const float *) {
    return CONTENTS_EMPTY;
  });
  engine.SetTraceTextureHook ([] (edict_t *, const float *, const float *) -> const char * {
    return "CONCRETE";
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  engine.AdvanceTime (0.3f);
  engine.SetTraceLineHook ([] (const float *v1, const float *, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;

    if (v1[0] < 610.0f) {
      out->flFraction = 0.5f;
      out->vecEndPos[0] = 610.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->flFraction = 1.0f;
      out->vecEndPos[0] = 900.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
  });
  engine.SetPointContentsHook ([] (const float *v) {
    return (v[0] >= 610.0f && v[0] <= 618.0f) ? CONTENTS_SOLID : CONTENTS_EMPTY;
  });
  bot->current_weapon_ = Weapon::USP;
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (900.0f, 0.0f, 28.0f)));
  bot->current_weapon_ = Weapon::AK47;

  engine.AdvanceTime (0.3f);
  engine.SetTraceLineHook ([] (const float *v1, const float *, int, edict_t *, TraceResult *out) {
    out->fStartSolid = 0;
    out->fAllSolid = 0;
    out->pHit = nullptr;

    if (v1[0] < 200.0f) {
      out->flFraction = 0.5f;
      out->vecEndPos[0] = 200.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
    else {
      out->flFraction = 1.0f;
      out->vecEndPos[0] = 400.0f;
      out->vecEndPos[1] = 0.0f;
      out->vecEndPos[2] = 28.0f;
    }
  });
  engine.SetPointContentsHook ([] (const float *) {
    return CONTENTS_SOLID;
  });
  CHECK (!WeaponsHook::Penetrable (*bot, ystl::Vector (400.0f, 0.0f, 28.0f)));

  engine.SetTraceLineHook (nullptr);
  engine.SetPointContentsHook (nullptr);
  engine.SetTraceTextureHook (nullptr);
  ::remove ("sound/materials.txt");
  cv_shoots_thru_walls.Set (2);

  bots.Destroy ();
}

TEST_CASE ("unit/weapons_quartz") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootWeapons (engine, cs);

  bots.Addbot ("WpnZ", Difficulty::Normal, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *bot = testhost::FindBot ("WpnZ");
  HOST_REQUIRE (bot != nullptr);
  bot->SetNewDifficulty (Difficulty::Expert);
  bot->pev->origin = ystl::Vector (100.0f, 0.0f, 0.0f);
  bot->pev->view_ofs = ystl::Vector (0.0f, 0.0f, 28.0f);
  bot->pev->v_angle = ystl::Vector (0.0f, 0.0f, 0.0f);
  bot->team_ = Team::Terrorist;
  bot->current_weapon_ = Weapon::AK47;
  bot->weapon_type_ = WeaponType::Rifle;
  bot->pev->punchangle = ystl::Vector (0.0f, 0.0f, 0.0f);
  WeaponsHook::ClearShootDead (*bot);
  WeaponsHook::SetFirePause (*bot, 0.0f);

  // ...dead-timer and pending pause short-circuit...
  WeaponsHook::StartShootDead (*bot, 5.0f);
  CHECK (!WeaponsHook::PauseFiring (*bot, 500.0f));
  WeaponsHook::ClearShootDead (*bot);

  WeaponsHook::SetFirePause (*bot, game.Time () + 1.0f);
  CHECK (WeaponsHook::PauseFiring (*bot, 500.0f));
  WeaponsHook::SetFirePause (*bot, 0.0f);

  // ...shielded foe forces a brief hold...
  edict_t *foe = game.CreateFakeClient ("WpnZoe");
  HOST_REQUIRE (!game.IsNullEntity (foe));
  foe->v.flags &= ~FL_FAKECLIENT;
  foe->v.health = 100.0f;
  foe->v.origin = ystl::Vector (400.0f, 0.0f, 0.0f);
  foe->v.weaponanim = 6;
  foe->v.viewmodel = engine.AllocString ("models/shield/v_shield_usp.mdl");
  foe->v.v_angle = ystl::Vector (0.0f, 180.0f, 0.0f);
  clients.Update ();
  testhost::SetTeam (foe, Team::CT);
  bot->pev->viewmodel = engine.AllocString ("models/w_ak47.mdl");
  bot->pev->weaponanim = 0;
  WeaponsHook::SetAimFlags (*bot, AimFlags::Enemy);
  WeaponsHook::SetEnemy (*bot, foe);
  WeaponsHook::SetEnemyOrigin (*bot, ystl::Vector (400.0f, 0.0f, 28.0f));
  CHECK (WeaponsHook::PauseFiring (*bot, 500.0f));
  WeaponsHook::SetFirePause (*bot, 0.0f);
  WeaponsHook::SetAimFlags (*bot, AimFlags::Invalid);
  WeaponsHook::SetEnemy (*bot, nullptr);

  // ...suspect mid band sprays, plain mid band re-arms...
  WeaponsHook::SetStates (*bot, Sense::SuspectEnemy);
  CHECK (!WeaponsHook::PauseFiring (*bot, 450.0f));
  WeaponsHook::SetStates (*bot, Sense::Invalid);
  CHECK (!WeaponsHook::PauseFiring (*bot, 450.0f));

  // ...pistols use the short pause table on both sides...
  bot->weapon_type_ = WeaponType::Pistol;
  CHECK (!WeaponsHook::PauseFiring (*bot, 600.0f));
  CHECK (!WeaponsHook::PauseFiring (*bot, 400.0f));
  bot->weapon_type_ = WeaponType::Rifle;

  // ...zoomable rifles zoom past 800, unzoom at rest with fov feedback...
  bot->SetNewDifficulty (Difficulty::Easy);
  bot->weapon_type_ = WeaponType::ZoomRifle;
  bot->pev->fov = 90.0f;
  bot->pev->button = 0;
  CHECK (WeaponsHook::Zoom (*bot, 900.0f));
  bot->pev->fov = 90.0f;
  bot->pev->button = 0;
  engine.AdvanceTime (0.6f);
  CHECK (!WeaponsHook::Zoom (*bot, 500.0f));
  bot->pev->fov = 40.0f;
  bot->pev->button = 0;
  engine.AdvanceTime (0.6f);
  CHECK (WeaponsHook::Zoom (*bot, 100.0f));
  bot->SetNewDifficulty (Difficulty::Expert);
  bot->weapon_type_ = WeaponType::Rifle;
  bot->pev->fov = 90.0f;
  bot->pev->button = 0;

  // ...silencers attach and detach, shields and foes gate...
  bot->current_weapon_ = Weapon::USP;
  bot->pev->viewmodel = engine.AllocString ("models/w_usp.mdl");
  WeaponsHook::SetEnemy (*bot, nullptr);
  bot->pev->weaponanim = 7;
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (true);
  WeaponsHook::Silencer (*bot);
  CHECK (!!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();

  bot->pev->weaponanim = 6;
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (false);
  WeaponsHook::Silencer (*bot);
  CHECK (!!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();

  bot->current_weapon_ = Weapon::M4A1;
  bot->pev->weaponanim = 7;
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (true);
  WeaponsHook::Silencer (*bot);
  CHECK (!!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();

  bot->pev->viewmodel = engine.AllocString ("models/shield/v_shield_usp.mdl");
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (true);
  WeaponsHook::Silencer (*bot);
  CHECK (!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();
  bot->pev->viewmodel = engine.AllocString ("models/w_m4a1.mdl");

  WeaponsHook::SetEnemy (*bot, foe);
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (true);
  WeaponsHook::Silencer (*bot);
  CHECK (!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();
  WeaponsHook::SetEnemy (*bot, nullptr);

  bot->current_weapon_ = Weapon::AK47;
  bot->pev->button = 0;
  WeaponsHook::Rng (*bot).force_chance (true);
  WeaponsHook::Silencer (*bot);
  CHECK (!(bot->pev->button & IN_ATTACK2));
  WeaponsHook::Rng (*bot).clear_forced ();

  // ...burst ignores shielded hands...
  bot->pev->viewmodel = engine.AllocString ("models/shield/v_shield_glock.mdl");
  bot->current_weapon_ = Weapon::Glock18;
  bot->weapon_burst_mode_ = BurstMode::Off;
  bot->pev->button = 0;
  WeaponsHook::Burst (*bot, 100.0f);
  CHECK (!(bot->pev->button & IN_ATTACK2));
  bot->pev->viewmodel = engine.AllocString ("models/w_glock.mdl");
  bot->current_weapon_ = Weapon::AK47;

  bots.Destroy ();
}

} // namespace bot
