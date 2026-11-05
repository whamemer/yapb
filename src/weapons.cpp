//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

bool Bot::IsPenetrableObstacle (const ystl::Vector &dest) {
  // this function returns true if enemy can be shoot through some obstacle, false otherwise

  if (is_using_grenade_ || !rg.chance (Skill ())) {
    return false;
  }
  auto penetrate_power = conf.FindWeaponById (current_weapon_).penetrate_power;

  if (penetrate_power == 0) {
    return false;
  }
  const auto method = cv_shoots_thru_walls.As<int> ();

  // switch methods
  switch (method) {
  case 1:
    return IsPenetrableObstacle1 (dest, penetrate_power);

  case 2:
    return IsPenetrableObstacle2 (dest, penetrate_power);

  case 3:
    return IsPenetrableObstacle3 (dest, penetrate_power);

  case 4:
    // missing or broken materials list, fall back to the cheapest check that needs none
    return conf.HasMaterialTypes () ? IsPenetrableObstacle4 (dest, penetrate_power) : IsPenetrableObstacle1 (dest, penetrate_power);
  };
  return false;
}

bool Bot::IsPenetrableObstacleCached (const ystl::Vector &dest) {
  // cache wall traces until the timer lapses or the target moves

  if (penetration_check_timer_.elapsed () || penetration_check_origin_.distance_sq (dest) > ystl::sqrf (64.0f)) {
    penetration_result_ = IsPenetrableObstacle (dest);
    penetration_check_origin_ = dest;
    penetration_check_timer_.start (0.25f);
  }
  return penetration_result_;
}

bool Bot::IsPenetrableObstacle1 (const ystl::Vector &dest, int penetrate_power) const {
  Trace::Result tr {};

  trace.Line (GetEyesPos (), dest, TraceIgnore::Everything, Ent (), &tr);

  // vecendpos is unreliable when fstartsolid, skip this case
  if (tr.start_solid) {
    return false;
  }

  // trace didn't hit anything, no obstacle
  if (ystl::fequal (tr.fraction, 1.0f)) {
    return false;
  }

  // hit a wall, trace back from dest to find obstacle exit point
  const ystl::Vector wall_entry = tr.end_pos;

  trace.Line (dest, wall_entry, TraceIgnore::Everything, Ent (), &tr);

  if (ystl::fequal (tr.fraction, 1.0f)) {
    return false;
  }
  const ystl::Vector &wall_exit = tr.end_pos;

  if (wall_exit.distance_sq (dest) > ystl::sqrf (800.0f)) {
    return false;
  }

  if (wall_exit.z >= dest.z + 200.0f) {
    return false;
  }
  float obstacle_distance_sq = wall_exit.distance_sq (wall_entry);

  if (obstacle_distance_sq > 0.0f) {
    constexpr float kMaxDistanceSq = ystl::sqrf (75.0f);

    while (penetrate_power > 0) {
      if (obstacle_distance_sq > kMaxDistanceSq) {
        obstacle_distance_sq -= kMaxDistanceSq;
        penetrate_power--;

        continue;
      }
      return true;
    }
  }
  return false;
}

bool Bot::IsPenetrableObstacle2 (const ystl::Vector &dest, int penetrate_power) const {
  // this function returns if enemy can be shoot through some obstacle

  const ystl::Vector source = GetEyesPos ();
  const ystl::Vector direction = (dest - source).normalize (); // 1 unit long

  int thickness = 0;
  int num_hits = 0;

  ystl::Vector point = dest;
  Trace::Result tr {};

  const int max_thickness = penetrate_power * 24;

  trace.Line (source, dest, TraceIgnore::Everything, Ent (), &tr);

  while (!ystl::fequal (tr.fraction, 1.0f) && num_hits < penetrate_power) {
    num_hits++;
    thickness++;

    point = tr.end_pos + direction;

    while (thickness < max_thickness && engfuncs.pfnPointContents (point) == CONTENTS_SOLID) {
      point = point + direction;
      thickness++;
    }
    trace.Line (point, dest, TraceIgnore::Everything, Ent (), &tr);
  }

  if (num_hits == 0) {
    return false;
  }

  if (num_hits < penetrate_power && thickness < max_thickness) {
    if (dest.distance_sq (point) < ystl::sqrf (112.0f)) {
      return true;
    }
  }
  return false;
}

bool Bot::IsPenetrableObstacle3 (const ystl::Vector &dest, int penetrate_power) const {
  // this function returns if enemy can be shoot through some obstacle

  Trace::Result tr {};

  ystl::Vector source = GetEyesPos ();
  const ystl::Vector dir = (dest - source).normalize () * 8.0f;

  float max_thickness = static_cast<float> (penetrate_power) * 75.0f;

  for (int iter = 0; iter < 64; ++iter) {
    trace.Line (source, dest, TraceIgnore::Everything, Ent (), &tr);

    if (tr.start_solid) {
      if (tr.all_solid) {
        return false;
      }
      source += dir;
      max_thickness -= 8.0f;

      if (max_thickness <= 0.0f) {
        return false;
      }
    }
    else {
      // check if line hit anything
      if (ystl::fequal (tr.fraction, 1.0f)) {
        return true;
      }

      if (--penetrate_power == 0) {
        return false;
      }
      source = tr.end_pos + dir;
    }
  }
  return false;
}

bool Bot::IsPenetrableObstacle4 (const ystl::Vector &dest, [[maybe_unused]] int penetrate_power) const {
  // game-faithful wallbang check, mirrors FireBullets3 penetration: every wall
  // eats penetration counts by its thickness over the current power, power
  // shrinks per surface material, walls past the weapon's range stop the bullet

  // per-weapon (penetration count, power, range), buckshot and blades never punch
  struct BulletParams {
    Weapon id {};
    int count {};
    float power {};
    float distance {};
  };

  static constexpr BulletParams kBulletParams[] = {
    { Weapon::Glock18,   1, 21.0f, 800.0f  },
    { Weapon::USP,       1, 15.0f, 500.0f  },
    { Weapon::P228,      1, 25.0f, 800.0f  },
    { Weapon::Deagle,    2, 30.0f, 1000.0f },
    { Weapon::Elite,     1, 21.0f, 800.0f  },
    { Weapon::FiveSeven, 1, 30.0f, 2000.0f },
    { Weapon::MAC10,     1, 15.0f, 500.0f  },
    { Weapon::UMP45,     1, 15.0f, 500.0f  },
    { Weapon::MP5,       1, 21.0f, 800.0f  },
    { Weapon::TMP,       1, 21.0f, 800.0f  },
    { Weapon::P90,       1, 30.0f, 2000.0f },
    { Weapon::AK47,      2, 39.0f, 5000.0f },
    { Weapon::SG552,     2, 35.0f, 4000.0f },
    { Weapon::M4A1,      2, 35.0f, 4000.0f },
    { Weapon::Galil,     2, 35.0f, 4000.0f },
    { Weapon::Famas,     2, 35.0f, 4000.0f },
    { Weapon::AUG,       2, 35.0f, 4000.0f },
    { Weapon::Scout,     3, 39.0f, 5000.0f },
    { Weapon::AWP,       3, 45.0f, 8000.0f },
    { Weapon::G3SG1,     3, 39.0f, 5000.0f },
    { Weapon::SG550,     2, 35.0f, 4000.0f },
    { Weapon::M249,      2, 35.0f, 4000.0f },
  };

  // power multiplier per surface material, mirrors FireBullets3
  auto power_mult = [] (char type) {
    switch (type) {
    case 'M':
      return 0.15f;
    case 'C':
      return 0.25f;
    case 'G':
      return 0.5f;
    case 'V':
      return 0.5f;
    case 'T':
      return 0.65f;
    case 'P':
      return 0.4f;
    default:
      return 1.0f; // wood, dirt and the rest punch at full power
    }
  };

  const BulletParams *params = ystl::find_if (kBulletParams, [&] (const auto &entry) {
    return entry.id == current_weapon_;
  });

  if (params == nullptr || params->count <= 0) {
    return false;
  }
  constexpr float kMarchStep = 4.0f;
  constexpr int kMaxWalls = 8;

  const ystl::Vector source = GetEyesPos ();
  const ystl::Vector direction = (dest - source).normalize ();

  float power = params->power;
  int walls = 0;

  ystl::Vector cursor = source;

  for (int wall = 0; wall < kMaxWalls; ++wall) {
    Trace::Result tr {};

    trace.Line (cursor, dest, TraceIgnore::Everything, Ent (), &tr);

    if (tr.start_solid) {
      if (tr.all_solid || wall == 0) {
        return false;
      }

      // jump landed inside solid, grind one power forward like the game does
      if (walls >= params->count) {
        return false;
      }
      ++walls;
      cursor = cursor + direction * power;
      continue;
    }

    // open air: punch-through only if at least one wall was spent
    if (ystl::fequal (tr.fraction, 1.0f)) {
      return walls > 0;
    }
    const ystl::Vector entry = tr.end_pos;

    // walls past the weapon's penetration range stop the bullet
    if (source.distance_sq (entry) > ystl::sqrf (params->distance)) {
      return false;
    }

    // measure the wall marching forward from the entry face, walls can't
    // hide past the enemy
    const float max_march = entry.distance (dest);
    float thickness = 1.0f;
    ystl::Vector point = entry + direction;

    while (thickness < max_march && engfuncs.pfnPointContents (point) == CONTENTS_SOLID) {
      point = point + direction * kMarchStep;
      thickness += kMarchStep;
    }

    if (thickness >= max_march) {
      return false; // solid all the way into the enemy
    }
    // old engines may not export TraceTexture, then everything counts as concrete
    const char *texture = nullptr;

    if (engfuncs.pfnTraceTexture != nullptr) {
      texture = engfuncs.pfnTraceTexture (tr.hit != nullptr ? tr.hit : game.GetStartEntity (), cursor, entry);
    }
    power *= power_mult (conf.GetMaterialType (texture));

    // grinding a thick wall eats one count per power of thickness
    const int steps = static_cast<int> (ystl::ceilf (thickness / power));

    if (walls + steps > params->count) {
      return false;
    }
    walls += steps;
    cursor = point + direction;
  }
  return false;
}

bool Bot::NeedToPauseFiring (float distance) {
  // returns true if bot needs to pause between firing to compensate for punchangle & weapon spread

  // validate inputs
  if (distance <= 0.0f || !pev) {
    return false;
  }

  // special cases where we never pause firing
  if (UsesSniper () || is_using_grenade_ || (has_flag (states_, Sense::SuspectEnemy) && distance < 400.0f)) {
    return false;
  }

  // currently simulating humans firing few bullets at dead corpses
  if (!shoot_at_dead_timer_.elapsed ()) {
    return false;
  }

  if (fire_pause_ > game.Time ()) {
    return true;
  }

  // prevent negative or zero pausing
  auto normalize_fire_pause = [] (const float calc, const float delay) -> float {
    return calc <= game.Time () ? game.Time () + delay : calc;
  };

  // check for shielded enemy, pause briefly to avoid wasting ammo
  if (has_flag (aim_flags_, AimFlags::Enemy) && !enemy_origin_.empty ()) {
    if (util.ViewDot (Ent (), enemy_origin_) > 0.92f && IsEnemyBehindShield (enemy_)) {

      float shield_pause_duration = rg (0.3f, 0.7f);
      fire_pause_ = normalize_fire_pause (game.Time () + shield_pause_duration - frame_interval_, 0.3f);

      return true;
    }
  }

  // close range, never pause, just spray
  if (distance < kSprayDistance) {
    return false;
  }

  // calculate base offset and pause time based on distance
  float base_offset = 3.0f;
  float base_pause_time = 0.55f;

  if (distance < kSprayDistanceX2) {

    // suspect enemies keep spraying without pausing
    if (has_flag (states_, Sense::SuspectEnemy)) {
      return false;
    }
    base_offset = 2.0f;
    base_pause_time = 0.38f;
  }

  // pistols recover faster, so use shorter pauses for them
  if (UsesPistol ()) {
    base_pause_time = distance < kSprayDistanceX2 ? 0.18f : 0.25f;
  }
  constexpr float kToleranceExpert = 0.0f;
  constexpr float kToleranceNoob = 1.0f;

  const float vertical_rad = ystl::deg2rad (pev->punchangle.x);
  const float horizontal_rad = ystl::deg2rad (pev->punchangle.y);

  const float total_angle_rad = ystl::sqrtf (ystl::sqrf (vertical_rad) + ystl::sqrf (horizontal_rad));
  const float recoil_deviation = ystl::tanf (total_angle_rad) * distance;

  const auto clamped_difficulty = static_cast<float> (ystl::clamp (ystl::to_underlying (difficulty_), 0, 4));
  const auto max_allowed_recoil = static_cast<float> (difficulty_data_->max_recoil);

  const float t = static_cast<float> (clamped_difficulty) / 4.0f;
  const float tolerance = kToleranceNoob * (1.0f - t) + kToleranceExpert * t;

  // threshold = base allowance + recoil tolerance + difficulty adjustment
  const float threshold = base_offset + max_allowed_recoil + tolerance;

  // check if recoil has exceeded threshold
  if (recoil_deviation > threshold) {
    const float additional_pause = max_allowed_recoil * 0.01f * tolerance;
    const float pause_duration = rg (base_pause_time, base_pause_time + additional_pause);

    // safety check ensure we don't schedule a zero or negative pause
    fire_pause_ = normalize_fire_pause (game.Time () + pause_duration - frame_interval_, base_pause_time);
    return true;
  }
  return false;
}

void Bot::DoFireWeapons () {
  // the bots wants to fire at something?

  DodTrackDamage ();
  DodTrackObjects ();
  DodTrackProgress ();
  DodIdleWeapon ();
  DodOrderTick ();
  DodCallouts ();
  DodNestWatch ();
  DodSpotTick ();

  if (!shoot_at_dead_timer_.elapsed () || (wants_to_fire_ && !is_using_grenade_ && shoot_time_ <= game.Time ())) {
    FireWeapons (); // if bot didn't fire a bullet try again next frame
  }
}

bool Bot::HasPrimaryWeapon () const {
  // this function returns returns true, if bot has a primary weapon

  return (pev->weapons & kPrimaryWeaponMask) != 0;
}

bool Bot::HasSecondaryWeapon () const {
  // this function returns returns true, if bot has a secondary weapon

  return (pev->weapons & kSecondaryWeaponMask) != 0;
}

bool Bot::HasShield () {
  // this function returns true, if bot has a tactical shield

  return pev->viewmodel.str (14).starts_with ("v_shield_");
}

bool Bot::IsShieldDrawn () {
  // this function returns true, is the tactical shield is drawn

  if (!HasShield ()) {
    return false;
  }
  return pev->weaponanim == 6 || pev->weaponanim == 7;
}

bool Bot::IsEnemyBehindShield (edict_t *enemy) {
  // this function returns true, if enemy protected by the shield

  if (game.IsNullEntity (enemy) || IsShieldDrawn ()) {
    return false;
  }

  // check if enemy has shield and this shield is drawn
  if ((enemy->v.weaponanim == 6 || enemy->v.weaponanim == 7) && enemy->v.viewmodel.str (14).starts_with ("v_shield_")) {
    if (util.IsInViewCone (pev->origin, enemy)) {
      return true;
    }
  }
  return false;
}

int Bot::GetBestPrimaryCarriedIndex () {
  // return the config index of the best carried primary weapon

  const auto &pref = conf.GetWeaponPrefs (personality_);

  int weapon_index = 0;
  int weapons = pev->weapons;

  const auto &tab = conf.GetWeapons ();

  // take the shield in account
  if (HasShield ()) {
    weapons |= ystl::bit (Weapon::Shield);
  }

  for (int i = 0; i < kNumWeapons; ++i) {
    if (has_flag (weapons, ystl::bit (tab[pref[i]].id))) {
      weapon_index = i;
    }
  }
  return weapon_index;
}

int Bot::GetBestSecondaryCarriedIndex () {
  // return the config index of the best carried secondary weapon

  const auto &pref = conf.GetWeaponPrefs (personality_);

  int weapon_index = 0;
  int weapons = pev->weapons;

  // take the shield in account
  if (HasShield ()) {
    weapons |= ystl::bit (Weapon::Shield);
  }
  const auto &tab = conf.GetWeapons ();

  for (int i = 0; i < kNumWeapons; ++i) {
    const auto id = tab[pref[i]].id;

    if (has_flag (weapons, ystl::bit (id)) && conf.GetWeaponType (id) == WeaponType::Pistol) {
      weapon_index = i;
      break;
    }
  }
  return weapon_index;
}

bool Bot::RateGroundWeapon (edict_t *ent) {
  // this function compares weapons on the ground to the one the bot is using

  int ground_index = 0;
  int ground_table_index = 0;

  const auto &pref = conf.GetWeaponPrefs (personality_);
  const auto &tab = conf.GetWeapons ();

  for (int i = 0; i < kNumWeapons; ++i) {
    if (ent->v.model.str (9) == tab[pref[i]].model) {
      ground_index = i;
      ground_table_index = pref[i];
      break;
    }
  }
  int has_weapon = 0;

  if (ground_table_index < kPrimaryWeaponMinIndex) {
    has_weapon = GetBestSecondaryCarriedIndex ();
  }
  else {
    has_weapon = GetBestPrimaryCarriedIndex ();
  }

  // never re-pick a weapon dropped dry in favor of the current one
  if (has_flag (dropped_dry_weapons_mask_, ystl::bit (tab[ground_table_index].id))) {
    return false;
  }

  if (ground_index > has_weapon) {
    return true;
  }

  // pick up anything if fully out of ammo and off cooldown
  if (no_ammo_pickup_timer_.elapsed ()) {
    bool completely_out_of_ammo = true;

    for (int i = 1; i < kMaxWeapons; ++i) {
      if (pev->weapons & ystl::bit (i)) {
        if (ammo_in_clip_[i] > 0 || GetAmmo (static_cast<Weapon> (i)) > 0) {
          completely_out_of_ammo = false;
          break;
        }
      }
    }

    // if completely out of ammo, pick up any weapon regardless of rating
    if (completely_out_of_ammo) {
      return true;
    }
  }
  return false;
}

bool Bot::HasAnyWeapons () const {
  return has_flag (pev->weapons, kPrimaryWeaponMask | kSecondaryWeaponMask);
}

bool Bot::IsLowOnAmmo (const Weapon id, const float factor) const {
  return static_cast<float> (ammo_in_clip_[id]) < static_cast<float> (conf.FindWeaponById (id).max_clip) * factor;
}

bool Bot::HasAnyAmmoInClip () {
  bool has_ammo = false;

  if (!HasAnyWeapons ()) {
    return false;
  }
  const auto pri = GetBestOwnedWeaponIndex ();
  const auto sec = GetBestOwnedPistolIndex ();

  if (pri > 0 || sec > 0) {
    const auto &tab = conf.GetWeapons ();

    has_ammo = (pri > 0 && ammo_in_clip_[tab[pri].id] > 0) || (sec > 0 && ammo_in_clip_[tab[sec].id] > 0);
  }
  return has_ammo;
}

bool Bot::HasAnyAmmo () {
  if (!HasAnyWeapons ()) {
    return false;
  }
  const auto pri = GetBestOwnedWeaponIndex ();
  const auto sec = GetBestOwnedPistolIndex ();
  const auto &tab = conf.GetWeapons ();

  return (pri > 0 && GetAmmo (tab[pri].id) > 0) || (sec > 0 && GetAmmo (tab[sec].id) > 0);
}

int Bot::GetBestOwnedWeaponIndex () const {
  // returns best owned weapon config index (0-25), not weapon id

  const auto &tab = conf.GetWeapons ();
  int idx = 0;

  // loop through all the weapons
  for (int i = 0; i < tab.size<int32_t> (); ++i) {
    // is the bot carrying this weapon?
    if (has_flag (pev->weapons, ystl::bit (tab[i].id))) {
      idx = i;
    }
  }
  return idx;
}

int Bot::GetBestOwnedPistolIndex () const {
  // returns best owned pistol config index (0-25), not weapon id

  const auto &tab = conf.GetWeapons ();
  int idx = 0;

  // loop through all the weapons
  for (int i = 0; i < tab.size<int32_t> () && i < kPrimaryWeaponMinIndex; ++i) {
    // is the bot carrying this weapon?
    if (has_flag (pev->weapons, ystl::bit (tab[i].id))) {
      idx = i;
    }
  }
  return idx;
}

int Bot::GetAmmo () const {
  return GetAmmo (current_weapon_);
}

int Bot::GetAmmo (Weapon id) const {
  const auto &prop = conf.GetWeaponProp (id);

  if (prop.ammo1 == -1 || prop.ammo1 > kMaxWeapons - 1) {
    return -1;
  }
  return ammo_[prop.ammo1];
}

void Bot::SelectWeaponByIndex (int index) {
  const auto &tab = conf.GetWeapons ();
  IssueCommand (tab[index].name.chars ());
}

void Bot::CheckSilencer () {
  if ((current_weapon_ == Weapon::USP || current_weapon_ == Weapon::M4A1) && !HasShield () && game.IsNullEntity (enemy_)) {
    const int prob = (personality_ == Personality::Rusher ? 35 : 65);

    // aggressive bots don't like the silencer
    if (rg.chance (current_weapon_ == Weapon::USP ? prob / 2 : prob)) {
      // is the silencer not attached
      if (pev->weaponanim > 6) {
        pev->button |= IN_ATTACK2; // attach the silencer
      }
    }
    else {

      // is the silencer attached
      if (pev->weaponanim <= 6) {
        pev->button |= IN_ATTACK2; // detach the silencer
      }
    }
  }
}

void Bot::UpdatePickups () {
  // this function finds items to collect or use in the near of a bot

  // we're not allowed to run now
  if (IsPickupBlocked ()) {
    pickup_item_ = nullptr;
    pickup_type_ = Pickup::None;
    return;
  }

  const auto &interesting = game_state.GetInterestingEntities ();
  const float radius_sq = ystl::sqrf (cv_object_pickup_radius.As<float> ());

  // validate existing pickup if we have one
  if (ValidateExistingPickup (interesting, radius_sq)) {
    return;
  }

  // clear previous pickup state
  pickup_item_ = nullptr;
  pickup_type_ = Pickup::None;

  // iterate through interesting entities to find best pickup
  for (const auto &item : interesting) {
    const auto ent = item.ent;

    // entity may have been freed since the cache was built (round restart), skip before touching strings
    if (game.IsNullEntity (ent)) {
      continue;
    }
    const ystl::Vector origin = game.GetEntityOrigin (ent);

    // skip invalid or ignored items
    if ((ent->v.effects & EF_NODRAW) || IsIgnoredItem (ent) || ystl::abs (origin.z - pev->origin.z) > 96.0f) {
      continue;
    }

    // too far from us?
    if (pev->origin.distance_sq (origin) > radius_sq) {
      continue;
    }

    // check if line of sight to object is not blocked (i.e. visible)
    if (!SeesItem (origin, ent->v.classname.str ())) {
      continue;
    }

    // classify and validate pickup type
    auto [allowPickup, pickupType] = ClassifyPickupType (ent);

    if (!allowPickup) {
      continue;
    }

    // apply additional validation based on pickup type
    if (!ValidatePickupByType (ent, pickupType)) {
      continue;
    }

    // found valid pickup, store and exit loop
    pickup_item_ = ent;
    pickup_type_ = pickupType;

    // reset the navigation timer once a pickup target is acquired
    nav_timer_.start ();
    break;
  }

  // finalize pickup selection
  FinalizePickup ();
}

bool Bot::IsPickupBlocked () {
  // check if pickup logic is currently not allowed to run

  // seeing enemy now, not good time to pickup anything
  if (has_flag (states_, Sense::SeeingEnemy)) {
    return true;
  }

  // bots on ladder don't have to search anything
  if (IsOnLadder ()) {
    return true;
  }

  // no interesting entities, how?
  if (!game_state.HasInterestingEntities ()) {
    return true;
  }
  return false;
}

bool Bot::ValidateExistingPickup (const ystl::Array<InterestingEntity> &interesting, float radius_sq) {
  // check if current pickup item is still valid and reachable

  if (game.IsNullEntity (pickup_item_)) {
    return false;
  }
  auto pickup_item = pickup_item_;

  // door and lift triggers open on touch and are not in the interesting sweep
  if (pickup_type_ == Pickup::Button && pickup_item->v.classname.str ().starts_with ("trigger_")) {
    return true;
  }

  for (const auto &item : interesting) {
    const auto ent = item.ent;

    // in the periods of updating interesting entities we can get fake ones, that already were picked up
    if ((ent->v.effects & EF_NODRAW) || game.IsPlayerEntity (ent->v.owner)) {
      continue;
    }
    const ystl::Vector origin = game.GetEntityOrigin (ent);

    // too far from us?
    if (pev->origin.distance_sq (origin) > radius_sq) {
      continue;
    }

    if (ent == pickup_item && SeesItem (origin, ent->v.classname.str ())) {
      // item still exists and is visible
      return true;
    }
  }

  // item no longer valid, clear it
  pickup_item_ = nullptr;
  pickup_type_ = Pickup::None;

  return false;
}

ystl::Twin<bool, Pickup> Bot::ClassifyPickupType (edict_t *ent) {
  // determine what type of pickup an entity represents

  auto classname = ent->v.classname.str ();
  auto model = ent->v.model.str (9);

  const bool is_weapon_box = classname.starts_with ("weaponbox");

  // weapons and armoury entities
  if ((is_weapon_box || classname.starts_with ("armoury_entity")) && !is_using_grenade_) {
    auto pickup_type = Pickup::Weapon;

    if (cv_pickup_ammo_and_kits) {
      pickup_type = CheckAmmoAndKitsPickup (model);
    }

    // weapon replacement is not allowed
    if (!cv_pickup_best) {
      return { false, Pickup::None };
    }
    return { true, pickup_type };
  }

  // shield pickup
  if (classname.starts_with ("weapon_shield") && !is_using_grenade_) {
    if (!cv_pickup_best) {
      return { false, Pickup::None };
    }
    return { true, Pickup::Shield };
  }

  // custom items
  if (cv_pickup_custom_items && game.IsItemEntity (ent) && !classname.starts_with ("item_thighpack")) {
    return { true, Pickup::Items };
  }
  return { false, Pickup::None };
}

Pickup Bot::CheckAmmoAndKitsPickup (ystl::StringRef model) {
  // check if ammo/kits should be picked up based on current loadout

  const int primary_weapon_carried = GetBestOwnedWeaponIndex ();
  const int secondary_weapon_carried = GetBestOwnedPistolIndex ();

  const auto &tab = conf.GetWeapons ();
  const auto &primary = tab[primary_weapon_carried];
  const auto &secondary = tab[secondary_weapon_carried];

  const auto &primary_prop = conf.GetWeaponProp (primary.id);
  const auto &secondary_prop = conf.GetWeaponProp (secondary.id);

  // check secondary ammo pickup
  if (secondary_weapon_carried < kPrimaryWeaponMinIndex &&
      (static_cast<float> (GetAmmo (secondary.id)) > 0.3f * static_cast<float> (secondary_prop.ammo1_max)) && model == "357ammobox.mdl") {
    return Pickup::Weapon; // don't change type, skip pickup
  }

  // check primary ammo types
  if (primary_weapon_carried >= kPrimaryWeaponMinIndex &&
      (static_cast<float> (GetAmmo (primary.id)) > 0.3f * static_cast<float> (primary_prop.ammo1_max)) && !is_using_grenade_ && !HasShield ()) {

    auto weapon_type = conf.GetWeaponType (primary.id);

    const bool is_sniper_rifle = weapon_type == WeaponType::Sniper;
    const bool is_submachine = weapon_type == WeaponType::SMG;
    const bool is_shotgun = weapon_type == WeaponType::Shotgun;
    const bool is_rifle = weapon_type == WeaponType::Rifle || weapon_type == WeaponType::ZoomRifle;
    const bool is_heavy = weapon_type == WeaponType::Heavy;

    if ((!is_rifle && model == "9mmarclip.mdl") || (!is_shotgun && model == "shotbox.mdl") || (!is_submachine && model == "9mmclip.mdl") ||
        (!is_sniper_rifle && model == "crossbow_clip.mdl") || (!is_heavy && model == "chainammo.mdl")) {
      return Pickup::Weapon; // don't change type, skip pickup
    }
  }

  // check health and armor pickups
  if (health_value_ >= 100.0f && model == "medkit.mdl") {
    return Pickup::Weapon;
  }

  if (pev->armorvalue >= 100.0f && (model == "kevlar.mdl" || model == "battery.mdl" || model == "assault.mdl")) {
    return Pickup::Weapon;
  }

  // check grenade pickups
  if (has_flag (pev->weapons, ystl::bit (Weapon::Flashbang)) && model == kFlashbangModelName) {
    return Pickup::Weapon;
  }
  if (has_flag (pev->weapons, ystl::bit (Weapon::Explosive)) && model == kExplosiveModelName) {
    return Pickup::Weapon;
  }
  if (has_flag (pev->weapons, ystl::bit (Weapon::Smoke)) && model == kSmokeModelName) {
    return Pickup::Weapon;
  }

  // all checks passed, this is an ammo/kits pickup
  return Pickup::AmmoAndKits;
}

bool Bot::ValidatePickupByType (edict_t *ent, Pickup pickup_type) {
  // apply additional validation based on pickup type

  // weapon or ammo/kits pickup
  if (pickup_type == Pickup::Weapon || pickup_type == Pickup::AmmoAndKits) {
    if (!no_ammo_pickup_timer_.elapsed ()) {
      return false; // cooldown after ammo-motivated pickup to prevent repick loops
    }

    if (!RateGroundWeapon (ent)) {
      // double check if it's ammo/kits by verifying model is not a weapon
      if (pickup_type == Pickup::AmmoAndKits) {
        auto model = ent->v.model.str (9);
        const auto &tab = conf.GetWeapons ();

        // not found in weapon list, allow ammo pickup
        return ystl::find_if (tab, [&] (const auto &rw) {
          return rw.model == model;
        }) == nullptr;
      }
      return false;
    }

    if (!HasAnyAmmoInClip () && !HasAnyAmmo ()) {
      no_ammo_pickup_timer_.start (15.0f); // pickup was ammo-motivated, set cooldown
    }
    return true;
  }

  // shield pickup
  if (pickup_type == Pickup::Shield) {
    if (has_flag (pev->weapons, ystl::bit (Weapon::Elite)) || HasShield ()) {
      return false;
    }

    if (HasPrimaryWeapon () && !RateGroundWeapon (ent)) {
      return false;
    }
    return true;
  }
  return true;
}

void Bot::FinalizePickup () {
  // finalize pickup selection by checking conflicts and reachability

  if (game.IsNullEntity (pickup_item_)) {
    return;
  }

  // check if another bot is already picking up this item
  for (const auto &other : bots) {
    if (&other != this && other.is_alive_ && other.pickup_item_ == pickup_item_) {
      pickup_item_ = nullptr;
      pickup_type_ = Pickup::None;
      return;
    }
  }

  const ystl::Vector pickup_pos = game.GetEntityOrigin (pickup_item_);

  float high_offset = 20.0f;

  if (pickup_type_ == Pickup::Weapon || pickup_type_ == Pickup::AmmoAndKits) {
    high_offset = 48.0f;
  }

  // check if item is too high to reach, or if getting the item would hurt bot
  if (pickup_pos.z > GetEyesPos ().z + high_offset || IsDeadlyMove (pickup_pos)) {
    ignored_items_.push (pickup_item_);
    pickup_item_ = nullptr;
    pickup_type_ = Pickup::None;

    return;
  }
}

void Bot::EnsurePickupEntitiesClear () {
  // called when bot appears stuck - clears pickup state to prevent being stuck indefinitely

  const auto tid = GetTaskId ();

  // only clear pickup state when a pickup was actually pursued
  if (tid != TaskId::PickupItem && !has_flag (states_, Sense::PickupItem) && game.IsNullEntity (pickup_item_)) {
    return;
  }

  // don't ignore the item while planting/defusing (progress bar is active)
  if (!game.IsNullEntity (pickup_item_) && !has_progress_bar_) {
    ignored_items_.push (pickup_item_); // ignore this item, bot is stuck getting to it

    // keep the ignore list bounded, so the bot doesn't permanently lose interest in items
    if (ignored_items_.size () > 64) {
      ignored_items_.shift ();
    }
  }

  item_check_timer_.start (5.0f);
  pickup_type_ = Pickup::None;
  pickup_item_ = nullptr;

  if (tid == TaskId::PickupItem) {
    CompleteTask ();
  }

  // clear pickup state flag
  states_ &= ~Sense::PickupItem;

  // only re-route navigation when we actually aborted a pickup task; other tasks manage their own goal
  if (tid == TaskId::PickupItem) {
    FindValidNode ();
  }
}

bool Bot::IsLineBlockedBySmoke (const ystl::Vector &from, const ystl::Vector &to) {
  if (!game_state.HasActiveGrenades ()) {
    return false;
  }
  const ystl::Vector delta = to - from;
  const float seg_length_sq = delta.length_sq ();

  if (ystl::fzero (seg_length_sq)) {
    return false;
  }
  const float smoke_radius = cv_smoke_grenade_radius.As<float> ();
  const float smoke_radius_sq = ystl::sqrf (smoke_radius);

  // sight length covered by smoke clouds
  float smoked_length = 0.0f;

  for (const auto &grenade : game_state.GetActiveGrenades ()) {
    if (grenade.kind != GrenadeKind::Smoke) {
      continue;
    }
    const auto pent = grenade.ent;

    // empty origin means it has not detonated yet, so no cloud to block sight
    if (game.IsNullEntity (pent) || grenade.origin.empty ()) {
      continue;
    }

    // need drawn models
    if (pent->v.effects & EF_NODRAW) {
      continue;
    }

    // smoke must be on a ground
    if (!(pent->v.flags & FL_ONGROUND)) {
      continue;
    }
    const auto &smoke_origin = grenade.origin;

    // chord of the sight segment inside the smoke sphere
    const ystl::Vector rel = from - smoke_origin;
    const float proj = rel | delta;
    const float disc = proj * proj - seg_length_sq * (rel.length_sq () - smoke_radius_sq);

    if (disc <= 0.0f) {
      continue;
    }
    const float root = ystl::sqrtf (disc);
    const float enter = ystl::max ((-proj - root) / seg_length_sq, 0.0f);
    const float exit = ystl::min ((-proj + root) / seg_length_sq, 1.0f);

    if (exit > enter) {
      smoked_length += (exit - enter) * ystl::sqrtf (seg_length_sq);
    }
  }

  // bots see thru a short smoked stretch
  return smoked_length > 0.7f * smoke_radius;
}

} // namespace bot
