//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

// the weapons of the server (dlls/dod_shared.cpp weaponnames), the ids above 34 are not selectable by name and are left out
static constexpr DodWeaponInfo kDodWeaponTable[] = {
  { 1, "weapon_amerknife", DodRole::Melee, false, 0.45f },
  { 2, "weapon_gerknife", DodRole::Melee, false, 0.45f },
  { 3, "weapon_colt", DodRole::Pistol, false, 0.30f },
  { 4, "weapon_luger", DodRole::Pistol, false, 0.30f },
  { 5, "weapon_garand", DodRole::Rifle, false, 0.28f, true, 1.1f },
  { 6, "weapon_scopedkar", DodRole::Sniper, false, 1.30f },
  { 7, "weapon_thompson", DodRole::Smg, true, 0.0f },
  { 8, "weapon_mp44", DodRole::Smg, true, 0.0f },
  { 9, "weapon_spring", DodRole::Sniper, false, 1.30f },
  { 10, "weapon_kar", DodRole::Rifle, false, 1.30f, true, 0.8f },
  { 11, "weapon_bar", DodRole::Machinegun, true, 0.0f },
  { 12, "weapon_mp40", DodRole::Smg, true, 0.0f },
  { 13, "weapon_handgrenade", DodRole::Grenade, false, 1.0f },
  { 14, "weapon_stickgrenade", DodRole::Grenade, false, 1.0f },
  { 15, "weapon_stickgrenade_ex", DodRole::Grenade, false, 1.0f },
  { 16, "weapon_handgrenade_ex", DodRole::Grenade, false, 1.0f },
  { 17, "weapon_mg42", DodRole::Machinegun, true, 0.0f },
  { 18, "weapon_30cal", DodRole::Machinegun, true, 0.0f },
  { 19, "weapon_spade", DodRole::Melee, false, 0.45f },
  { 20, "weapon_m1carbine", DodRole::Rifle, false, 0.22f },
  { 21, "weapon_mg34", DodRole::Machinegun, true, 0.0f },
  { 22, "weapon_greasegun", DodRole::Smg, true, 0.0f },
  { 23, "weapon_fg42", DodRole::Machinegun, true, 0.0f },
  { 24, "weapon_k43", DodRole::Rifle, false, 0.28f, true, 1.1f },
  { 25, "weapon_enfield", DodRole::Rifle, false, 1.30f, true, 1.1f },
  { 26, "weapon_sten", DodRole::Smg, true, 0.0f },
  { 27, "weapon_bren", DodRole::Machinegun, true, 0.0f },
  { 28, "weapon_webley", DodRole::Pistol, false, 0.35f },
  { 29, "weapon_bazooka", DodRole::Rocket, false, 2.0f },
  { 30, "weapon_pschreck", DodRole::Rocket, false, 2.0f },
  { 31, "weapon_piat", DodRole::Rocket, false, 2.0f },
  { 32, "weapon_mortar", DodRole::Other, false, 1.0f },
  { 33, "weapon_binoculars", DodRole::Other, false, 1.0f },
};

static DodWeaponProp dod_weapon_props[kDodMaxWeaponId + 1] {};

// the two variants with a scope: the same weapon ids as the plain rifles, other classnames, the scope on the secondary fire instead of the bayonet
// or the bipod
static constexpr DodWeaponInfo kDodScopedEnfield = { 25, "weapon_scopedenfield", DodRole::Sniper, false, 1.30f };
static constexpr DodWeaponInfo kDodScopedFg42 = { 23, "weapon_scopedfg42", DodRole::Sniper, true, 0.0f };

const DodWeaponInfo *dod::FindWeapon (int id, int playerclass) {
  if (id == 25 && playerclass == 23) {
    return &kDodScopedEnfield;
  }

  if (id == 23 && playerclass == 16) {
    return &kDodScopedFg42;
  }

  for (const auto &info : kDodWeaponTable) {
    if (info.id == id) {
      return &info;
    }
  }
  return nullptr;
}

DodWeaponProp &dod::WeaponProp (int id) {
  return dod_weapon_props[ystl::clamp (id, 0, kDodMaxWeaponId)];
}

void dod::CoolHeat (float &heat, float &stamp, float now) {
  const float idle = now - stamp - 0.1f;

  if (heat > 0.0f && idle > 0.0f) {
    heat = ystl::max (0.0f, heat - 6.0f * idle);
    stamp = now - 0.1f;
  }
}

WeaponType dod::TypeOfRole (DodRole role) {
  switch (role) {
  case DodRole::Melee:
    return WeaponType::Melee;

  case DodRole::Pistol:
    return WeaponType::Pistol;

  case DodRole::Rifle:
    return WeaponType::Rifle;

  case DodRole::Smg:
    return WeaponType::SMG;

  case DodRole::Machinegun:
  case DodRole::Rocket:
    return WeaponType::Heavy;

  case DodRole::Sniper:
    return WeaponType::Sniper;

  default:
    return WeaponType::None;
  }
}

uint32_t dod::RoleMask (DodRole role) {
  uint32_t mask = 0;

  for (const auto &info : kDodWeaponTable) {
    if (info.role == role && info.id > 0 && info.id < 32) {
      mask |= 1u << info.id;
    }
  }
  return mask;
}

uint32_t dod::GunMask () {
  return RoleMask (DodRole::Pistol) | PrimaryMask ();
}

uint32_t dod::PrimaryMask () {
  return RoleMask (DodRole::Rifle) | RoleMask (DodRole::Smg) | RoleMask (DodRole::Machinegun) | RoleMask (DodRole::Sniper) | RoleMask (DodRole::Rocket);
}

uint32_t dod::SniperMask () {
  return RoleMask (DodRole::Sniper);
}

void MessageDispatch::NetMsgDodWeaponList () {
  // the weapon list of day of defeat: no class name in front, the ids are the ones of the server

  enum args {
    ammo_index_1 = 0,
    max_ammo_1 = 1,
    slot = 4,
    slot_pos = 5,
    weapon_id = 6,
    flags = 7,
    max_clip = 8,
    min = 9
  };

  if (args_.size () < min) {
    return;
  }
  const int id = args_[weapon_id].long_;

  if (id < 1 || id > kDodMaxWeaponId) {
    return;
  }
  auto &prop = dod::WeaponProp (id);

  // an ammo index above the slots means that the weapon has no ammo of its own
  prop.ammo1 = args_[ammo_index_1].long_ < MAX_AMMO_SLOTS ? args_[ammo_index_1].long_ : -1;
  prop.ammo1_max = args_[max_ammo_1].long_;
  prop.slot = args_[slot].long_;
  prop.pos = args_[slot_pos].long_;
  prop.flags = args_[flags].long_;
  prop.max_clip = args_[max_clip].long_;
  prop.known = true;
}

void MessageDispatch::NetMsgDodCurWeapon () {
  // the weapon in the hands, the clip is 255 for the weapons that show their ammo instead

  enum args {
    state = 0,
    weapon_id = 1,
    clip = 2,
    min = 3
  };

  if (args_.size () < min || !bot_) {
    return;
  }
  const int id = args_[weapon_id].long_;

  if (args_[state].long_ == 0) {
    if (id == 0) {
      bot_->dod_weapon_ = 0;
      bot_->dod_clip_ = 0;
    }
    return;
  }
  const auto *info = dod::FindWeapon (id, bot_->pev->playerclass);

  const int prev_clip = bot_->dod_weapon_ == id ? bot_->dod_clip_ : args_[clip].long_;

  bot_->dod_weapon_ = id;
  bot_->dod_clip_ = args_[clip].long_;

  if (id == kDodWeaponMg42) {
    const float now = game.Time ();
    const int fired = prev_clip - args_[clip].long_;

    dod::CoolHeat (bot_->dod_heat_, bot_->dod_heat_time_, now);

    if (fired > 0 && fired <= 4) {
      bot_->dod_heat_ += 3.0f * static_cast<float> ((fired + 1) / 2);
      bot_->dod_heat_time_ = now;
    }
    else if (fired < 0) {
      bot_->dod_heat_ = 0.0f; // the reload changes the belt and the barrel
      bot_->dod_overheated_ = false;
    }
  }

  // a weapon that is empty with no ammo left is not worth to draw again
  if (id >= 1 && id < 32) {
    const auto &weapon_prop = dod::WeaponProp (id);
    const int reserve = (weapon_prop.known && weapon_prop.ammo1 >= 0 && weapon_prop.ammo1 < MAX_AMMO_SLOTS) ? bot_->ammo_[weapon_prop.ammo1] : 0;

    if (args_[clip].long_ == 0 && reserve <= 0) {
      bot_->dod_dry_mask_ |= (1u << id);
    }
    else if (args_[clip].long_ > 0) {
      bot_->dod_dry_mask_ &= ~(1u << id);
    }
  }

  // the generic code of the bot (aim, fight style, camping) knows the kind of the weapon in the hands
  bot_->weapon_type_ = info ? dod::TypeOfRole (info->role) : WeaponType::None;
}

bool Bot::HasPrimaryWeapon () const {
  return (static_cast<uint32_t> (pev->weapons) & dod::PrimaryMask ()) != 0;
}

bool Bot::HasSecondaryWeapon () const {
  return (static_cast<uint32_t> (pev->weapons) & dod::RoleMask (DodRole::Pistol)) != 0;
}

bool Bot::HasAnyWeapons () const {
  return (static_cast<uint32_t> (pev->weapons) & dod::GunMask ()) != 0;
}

bool Bot::HasAnyAmmo () {
  // a gun the bot carries and has not seen empty with no ammo left (the clip is known only for the weapon in the hands)
  const uint32_t owned = static_cast<uint32_t> (pev->weapons) & dod::GunMask ();

  for (int id = 1; id < 32; ++id) {
    if (!(owned & (1u << id))) {
      continue;
    }
    const bool usable = id == dod_weapon_ ? (dod_clip_ > 0 || DodAmmoReserve (id) > 0) : (!(dod_dry_mask_ & (1u << id)) || DodAmmoReserve (id) > 0);

    if (usable) {
      return true;
    }
  }
  return false;
}

bool Bot::IsLowOnAmmo (float factor) const {
  // the clip is 255 for the weapons that show their ammo instead
  const int max_clip = dod::WeaponProp (dod_weapon_).max_clip;

  return dod_clip_ != 255 && max_clip > 0 && static_cast<float> (dod_clip_) < static_cast<float> (max_clip) * factor;
}

bool Bot::IsDodMgDeployed () const {
  // prone on the bipod or on a sandbag
  return pev->iuser3 == kDodStanceProneDeployed || ystl::fequal (pev->vuser1.x, kDodSandbagDeployed);
}

bool Bot::IsDodScoped () const {
  // the scope of the sniper rifles sets the fov of the player to 20, without it the fov is 0
  return pev->fov > 1.0f && pev->fov < 80.0f;
}

bool Bot::DodCanReload (int id) const {
  // the machine guns with the bipod flags (30cal, mg34, mg42) are reloaded on the bipod only: deployed, in a sandbag zone where it can be, or
  // anywhere the bot can lie down (DodProne does it)
  if (id == kDodWeaponMg42 || id == kDodWeaponCal30 || id == kDodWeaponMg34) {
    return IsDodMgDeployed () || ystl::fequal (pev->vuser1.x, kDodSandbagZone) || pev->iuser3 == 0 || pev->iuser3 == kDodStanceProne;
  }
  return true;
}

bool Bot::IsDodRocketRaised () const {
  // the server slows the player to 42-50 while the launcher is on the shoulder, nothing else slows a standing bot that much
  return pev->maxspeed > 2.0f && pev->maxspeed < 80.0f && !IsDodMgDeployed ();
}

bool Bot::IsDodHipMachinegun () const {
  // the machine guns the client slows down when fired from the hip (mg42, 30cal, mg34)
  return dod_weapon_ == 17 || dod_weapon_ == 18 || dod_weapon_ == 21;
}

void Bot::DodReload () {
  // 30cal, mg34 and mg42 are reloaded on the bipod only: in a sandbag zone it is deployed first, anywhere else there is nothing to do and the
  // choice of the weapon takes another one; the bar, the bren and the fg42 are reloaded anywhere
  if (!DodCanReload (dod_weapon_)) {
    return;
  }

  if ((dod_weapon_ == kDodWeaponMg42 || dod_weapon_ == kDodWeaponCal30 || dod_weapon_ == kDodWeaponMg34) && !IsDodMgDeployed ()) {
    dod_secondary_ = true;
    pev->button |= IN_ATTACK2;
    return;
  }
  pev->button |= IN_RELOAD;
}

int Bot::DodAmmoReserve (int id) const {
  const auto &prop = dod::WeaponProp (id);

  if (!prop.known || prop.ammo1 < 0 || prop.ammo1 >= MAX_AMMO_SLOTS) {
    return 0;
  }
  return ammo_[prop.ammo1];
}

int Bot::DodOwnedOfRole (DodRole role) const {
  // the first weapon of the role the bot carries (pev->weapons holds the ids up to 31)
  for (int id = 1; id < 32; ++id) {
    if (!(static_cast<uint32_t> (pev->weapons) & (1u << id))) {
      continue;
    }
    const auto *info = dod::FindWeapon (id, pev->playerclass);

    if (info && info->role == role) {
      return id;
    }
  }
  return 0;
}

int Bot::DodChooseWeapon (float distance) const {
  // the weapon for the distance: the roles in the order the bot prefers them there, the first one with ammo wins
  static constexpr DodRole kClose[] = { DodRole::Smg, DodRole::Machinegun, DodRole::Rifle, DodRole::Pistol, DodRole::Sniper, DodRole::Rocket };
  static constexpr DodRole kMiddle[] = { DodRole::Rocket, DodRole::Rifle, DodRole::Smg, DodRole::Machinegun, DodRole::Sniper, DodRole::Pistol };
  static constexpr DodRole kFar[] = { DodRole::Rocket, DodRole::Sniper, DodRole::Rifle, DodRole::Machinegun, DodRole::Smg, DodRole::Pistol };

  const DodRole *order = distance < 250.0f ? kClose : (distance < 900.0f ? kMiddle : kFar);

  for (int i = 0; i < 6; ++i) {
    const int id = DodOwnedOfRole (order[i]);

    // a launcher is neither raised nor fired in the water above the waist (the server plays the empty sound): a gunner in the river of dod_vicenza
    // held it in a fight for minutes
    if (id == 0 || (order[i] == DodRole::Rocket && pev->waterlevel > 1)) {
      continue;
    }

    // the clip is known only for the weapon in the hands, the others are loaded unless the bot saw them dry with no ammo left
    const bool usable = id == dod_weapon_ ? (dod_clip_ > 0 || (DodAmmoReserve (id) > 0 && DodCanReload (id) && distance >= 450.0f))
                                          : (!(dod_dry_mask_ & (1u << id)) || DodAmmoReserve (id) > 0);

    if (usable) {
      return id;
    }
  }
  return 0;
}

void Bot::SelectDodWeapon (int id) {
  const auto *info = dod::FindWeapon (id, pev->playerclass);

  if (!info) {
    return;
  }
  IssueCommand ("%s", info->classname);
  last_weapon_switch_timer_.start ();
}

void Bot::SelectBestWeapon () {
  if (dod_gren_state_ != 0) {
    return; // the grenade is being thrown
  }
  // called by the tasks at their start: take the weapon for the middle distance, or for the enemy when there is one
  const float distance = game.IsNullEntity (enemy_) ? 600.0f : pev->origin.distance (enemy_->v.origin);
  const int wanted = DodChooseWeapon (distance);

  if (wanted != 0 && wanted != dod_weapon_ && !last_weapon_switch_timer_.less_than (1.2f)) {
    SelectDodWeapon (wanted);
  }
}

void Bot::DodTrackDamage () {
  // day of defeat sends no damage message to the player: the loss of health and the inflictor in the entvars tell the same, and the
  // bot turns to the shooter, gets angry or afraid
  const float health = pev->health;

  if (dod_health_ > 0.0f && health > 0.0f && health < dod_health_) {
    dod_hurt_time_ = game.Time ();
    TakeDamage (pev->dmg_inflictor, static_cast<int> (dod_health_ - health), 0, 1 << 1);
  }
  dod_health_ = health;
}

int Bot::DodGrenadeId () const {
  // the grenade the bot carries and has ammo for: the hand grenade (13) or the stick grenade (14)
  for (const int id : { 13, 14 }) {
    if ((static_cast<uint32_t> (pev->weapons) & (1u << id)) && DodAmmoReserve (id) > 0) {
      return id;
    }
  }
  return 0;
}

bool Bot::DodGrenadeAim (const ystl::Vector &target, ystl::Vector &point) const {
  // the throw of the server (CHandGrenade::WeaponIdle): the elevation of the throw is the angle that the view pitch is bent to, the speed
  // is (90 + elevation) * 4 up to 600; the elevation that puts the grenade on the target by the plain flight under gravity is taken
  const auto eyes = GetEyesPos ();
  const float distance = (target - eyes).length2d ();
  const float height = target.z - eyes.z;
  const float gravity = sv_gravity.As<float> ();

  float best_error = kInfiniteDistance;
  int best_angle = -1;

  for (int angle = 10; angle <= 65; ++angle) {
    const float theta = ystl::deg2rad (static_cast<float> (angle));
    const float speed = ystl::min ((90.0f + static_cast<float> (angle)) * 4.0f, 600.0f);
    const float forward = speed * ystl::cosf (theta);

    if (forward < 1.0f) {
      continue;
    }
    const float time = distance / forward;
    const float error = ystl::abs (speed * ystl::sinf (theta) * time - 0.5f * gravity * time * time - height);

    if (error < best_error) {
      best_error = error;
      best_angle = angle;
    }
  }

  // too far or too near for any throw
  if (best_angle < 0 || best_error > 40.0f) {
    return false;
  }

  // the view pitch that the server bends to the elevation (negative looks up)
  const float pitch = ystl::deg2rad ((10.0f - static_cast<float> (best_angle)) * (best_angle > 10 ? 1.125f : 0.9f));
  const auto direction = (target - eyes).normalize2d ();

  point = eyes + ystl::Vector (direction.x * ystl::cosf (pitch) * 200.0f, direction.y * ystl::cosf (pitch) * 200.0f, -ystl::sinf (pitch) * 200.0f);
  return true;
}

void Bot::DodGrenade () {
  // the throw of a grenade: draw it, hold the button (the pin is pulled), let it go (the throw comes half a second later), put it away
  const float now = game.Time ();

  if (dod_gren_state_ != 0) {
    // the bot died, or the throw does not come out
    if (!IsAlive () || now > dod_gren_deadline_) {
      dod_gren_state_ = 0;
      dod_gren_time_ = now + 6.0f;
      return;
    }
    const int held = dod_weapon_;
    const bool in_hands = held == 13 || held == 14;

    // the bot stands still and looks where the throw goes while the grenade is in the hands
    is_using_grenade_ = true;
    move_speed_ = 0.0f;
    strafe_speed_ = 0.0f;
    move_to_goal_ = false;

    if (!game.IsNullEntity (enemy_)) {
      ystl::Vector point {};

      if (DodGrenadeAim (enemy_->v.origin + dod_gren_miss_, point)) {
        aim_flags_ |= AimFlags::Override;
        look_at_safe_ = point;
      }
    }

    switch (dod_gren_state_) {
    case 1: // drawing: wait until the game puts the grenade in the hands, then the draw takes about a second
      if (in_hands) {
        dod_gren_state_ = 2;
        dod_gren_time_ = now + 1.0f;
      }
      break;

    case 2:
      if (now >= dod_gren_time_) {
        dod_gren_state_ = 3;
        dod_gren_time_ = now + 0.4f;

        // the pin is pulled: the friends near are told, the way a player does (not when nobody is near)
        if (NumFriendsNear (pev->origin, 700.0f) > 0) {
          DodVoice ("voice_fireinhole", 2.0f, false);
        }
      }
      break;

    case 3: // the button down pulls the pin
      pev->button |= IN_ATTACK;

      if (now >= dod_gren_time_) {
        dod_gren_state_ = 4;
        dod_gren_time_ = now + 1.0f; // the throw comes with the idle after the release, then the arm goes back
      }
      break;

    case 4: // released: the grenade flies, then the bot goes back to the main weapon
      if (now >= dod_gren_time_) {
        dod_gren_state_ = 0;
        dod_gren_time_ = now + 9.0f;
        SelectBestWeapon ();
      }
      break;
    }
    return;
  }

  // a chance to throw: the enemy is in view, not too near (the blast hurts the thrower) and not too far (the throw does not reach)
  if (now < dod_gren_time_ || game.IsNullEntity (enemy_) || !has_flag (states_, Sense::SeeingEnemy) || !IsAlive ()) {
    return;
  }

  if (IsDodRocketRaised () || IsDodScoped () || IsDodMgDeployed () || reload_data_.is_reloading) {
    return;
  }
  const int id = DodGrenadeId ();

  if (id == 0) {
    return;
  }
  const float distance = pev->origin.distance (enemy_->v.origin);

  if (distance < 230.0f || distance > 420.0f) {
    return;
  }

  // not every chance is used; a machine gunner on the bipod or the sandbags does not move and is the one the grenade is for
  dod_gren_time_ = now + 1.0f;

  // the difficulty: a noob throws less often and further off the mark (up to 120 units), an expert throws at every gunner and puts the grenade at his feet
  const int skill = DodSkill ();

  if (!rg.chance (dod::IsDeployedGunner (enemy_) ? 55 + skill * 8 : 15 + skill * 6)) {
    return;
  }
  const float miss = static_cast<float> (4 - skill) * 30.0f;
  dod_gren_miss_ = ystl::Vector (rg (-miss, miss), rg (-miss, miss), 0.0f);

  ystl::Vector point {};

  if (!DodGrenadeAim (enemy_->v.origin + dod_gren_miss_, point)) {
    return;
  }
  SelectDodWeapon (id);

  dod_gren_state_ = 1;
  dod_gren_deadline_ = now + 6.0f;
}

void Bot::DodAvoidGrenade () {
  // a live grenade near the bot: in day of defeat the fuse is 5 seconds and the grenade lies where it fell, so there is time to run; the
  // way out is the direction with the most free space that leads away from the grenade, kept until the blast
  const float now = game.Time ();

  if (!IsAlive () || dod_gren_state_ != 0) {
    dod_flee_until_ = 0.0f;
    return;
  }

  if (now >= dod_flee_until_) {
    if (!game_state.HasActiveGrenades ()) {
      return;
    }
    edict_t *threat = nullptr;
    float threat_distance = kInfiniteDistance;

    // the difficulty: a noob sees the grenade at his feet later (the fuse is 5 seconds, he notices it up to 1.6 s late), an expert at once
    const float notice = 5.0f - static_cast<float> (4 - DodSkill ()) * 0.4f;

    for (const auto &grenade : game_state.GetActiveGrenades ()) {
      if (grenade.kind != GrenadeKind::Explosive || (grenade.ent->v.effects & EF_NODRAW)) {
        continue;
      }
      const float left = grenade.ent->v.dmgtime - now;
      const float distance = grenade.ent->v.origin.distance (pev->origin);

      // too late to run when less than 0.4 s is left, the blast reaches about 300 units
      if (left > 0.4f && left < notice && distance < 300.0f && distance < threat_distance) {
        threat = grenade.ent;
        threat_distance = distance;
      }
    }

    if (!threat) {
      return;
    }

    // a live grenade of the enemy at the feet: the friends near are warned
    if (NumFriendsNear (pev->origin, 500.0f) > 0) {
      DodVoice ("voice_grenade", 3.0f, false);
    }
    const auto away = (pev->origin - threat->v.origin).normalize2d ();

    float best_score = -kInfiniteDistance;
    ystl::Vector best_dir = away;

    // twelve directions around the way straight away, the free space counts as much as the direction
    for (int i = 0; i < 12; ++i) {
      const float angle = ystl::deg2rad (30.0f * static_cast<float> (i));
      const ystl::Vector dir (away.x * ystl::cosf (angle) - away.y * ystl::sinf (angle), away.x * ystl::sinf (angle) + away.y * ystl::cosf (angle), 0.0f);

      Trace::Result tr {};
      trace.Hull (pev->origin, pev->origin + dir * 320.0f, TraceIgnore::Monsters, head_hull, Ent (), &tr);

      const float free_space = 320.0f * tr.fraction;
      const float score = free_space + 160.0f * (dir | away);

      if (score > best_score && free_space > 120.0f) {
        best_score = score;
        best_dir = dir;
      }
    }
    dod_flee_dir_ = best_dir;
    dod_flee_until_ = now + ystl::min (threat->v.dmgtime - now - 0.2f, 3.0f);
  }

  // run: the destination is ahead on the chosen way, the speed key goes with it
  dest_origin_ = pev->origin + dod_flee_dir_ * 300.0f;
  move_to_goal_ = true;
  move_speed_ = MaxSpeed ();
  pev->button &= ~IN_DUCK;
}

void Bot::DodLimitJump () {
  // a player has no stamina to hop on and on: the jump of the bot is let through when the way needs it (a link of the graph, the way off a ladder or out of the water) or
  // when a collision calls for it and the bot is fresh, and the jumps are spaced out; lying, with the weapon on the sandbags or in the air there is nothing to jump from
  const bool planned = dod_jump_planned_;

  dod_jump_planned_ = false;

  if (!(pev->button & IN_JUMP)) {
    return;
  }
  const float now = game.Time ();
  const bool leaving = IsOnLadder () || IsInWater ();

  bool allowed = (leaving || IsOnFloor ()) && pev->iuser3 == 0 && !IsDodMgDeployed ();

  if (allowed) {
    float gap = 3.0f; // the answer to a collision

    if (leaving) {
      gap = 0.5f;
    }
    else if (planned) {
      gap = 0.8f;
    }
    else if (pev->fuser4 < 50.0f) {
      allowed = false; // tired: the height of the jump follows the stamina
    }
    allowed = allowed && now - dod_jump_time_ >= gap;
  }

  if (!allowed) {
    pev->button &= ~IN_JUMP;
    return;
  }
  dod_jump_time_ = now;
}

uint16_t Bot::DodFilterButtons (uint16_t buttons) {
  // the client of the game does not pass some keys on to the server (DoDHandleButtons, the weapon is hidden in the same cases), the bot writes the buttons itself and keeps
  // the same rules: no shot while sprinting, in a jump, crawling, on a ladder or right after the stance change; no jump or duck with the weapon on the sandbags;
  // the speed key is not held with the duck, with a deployed machine gun or with a scope
  constexpr uint16_t kMove = IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT;
  constexpr uint16_t kFire = IN_ATTACK | IN_ATTACK2 | IN_RELOAD;

  const float now = game.Time ();

  // the carrier walks into the breakable its charge is set at (see DodObjectiveReached), the charge leaves its hands at the touch
  if (now < dod_plant_until_) {
    if (!dod_carry_) {
      dod_plant_until_ = 0.0f;
    }
    else {
      const ystl::Vector to = dod_plant_at_ - pev->origin;

      move_angles_ = { 0.0f, ystl::wrap_angle (ystl::rad2deg (ystl::atan2f (to.y, to.x))), 0.0f };
      move_speed_ = 150.0f;
      strafe_speed_ = 0.0f;

      // down onto a breakable under the feet: the duck brings the body to it
      if (to.z < -24.0f && to.length2d () < 32.0f) {
        buttons |= IN_DUCK;
      }
    }
  }

  // the view of a deployed machine gun is held in the window of the client, and a target out of the window is not shot at
  if (DodLimitDeployedView ()) {
    buttons &= static_cast<uint16_t> (~IN_ATTACK);
  }

  if (ystl::fequal (pev->vuser1.x, kDodSandbagDeployed)) {
    buttons &= static_cast<uint16_t> (~(IN_JUMP | IN_DUCK));
  }

  if ((buttons & IN_RUN) && ((buttons & IN_DUCK) || IsDodMgDeployed () || IsDodScoped ())) {
    buttons &= static_cast<uint16_t> (~IN_RUN);
    dod_sprint_ = false;

    // the speed of a walk now, not of the sprint
    const float cap = MaxSpeed ();

    move_speed_ = ystl::clamp (move_speed_, -cap, cap);
    strafe_speed_ = ystl::clamp (strafe_speed_, -cap, cap);
  }

  if (!(buttons & kFire)) {
    return buttons;
  }
  const bool moving = (buttons & kMove) != 0;
  const bool in_air = !IsOnFloor () && !IsOnLadder () && !IsInWater ();
  const bool jumping = now - dod_jump_time_ < 0.15f || (in_air && now - dod_jump_time_ < 1.5f);

  if (((buttons & IN_RUN) && moving) || jumping || IsOnLadder () || now < dod_fire_lock_) {
    buttons &= static_cast<uint16_t> (~kFire);
  }
  else if (moving && (pev->iuser3 != 0 || ((buttons & IN_ATTACK2) && ystl::fequal (pev->vuser1.x, kDodSandbagZone)))) {
    // lying, or about to set the weapon on the sandbags, the player does not move and shoot: the bot stops first
    buttons &= static_cast<uint16_t> (~kMove);

    move_speed_ = 0.0f;
    strafe_speed_ = 0.0f;
  }
  return buttons;
}

bool Bot::DodLimitDeployedView () {
  // the client of the game holds the view of a machine gun on the bipod or on the sandbags in a window round the angles it was deployed at:
  // 45 degrees to the sides, 20 up and down (IN_DoDLimitView); a player cannot turn the gun further, and neither can the bot. Tells whether
  // the bot wants to look out of the window (its target is not in the field of fire)
  constexpr float kYawWindow = 45.0f;
  constexpr float kPitchWindow = 20.0f;

  if (!IsDodMgDeployed ()) {
    dod_deploy_set_ = false;
    dod_deploy_out_ = 0.0f;

    return false;
  }

  if (!dod_deploy_set_) {
    dod_deploy_set_ = true;
    dod_deploy_yaw_ = pev->v_angle.y;
    dod_deploy_pitch_ = ystl::max (pev->v_angle.x, -10.0f);
  }
  const float yaw_off = ystl::wrap_angle (pev->v_angle.y - dod_deploy_yaw_);
  const float pitch_off = pev->v_angle.x - dod_deploy_pitch_;

  const float yaw_in = ystl::clamp (yaw_off, -kYawWindow, kYawWindow);
  const float pitch_in = ystl::clamp (pitch_off, -kPitchWindow, kPitchWindow);

  const bool outside = ystl::abs (yaw_off - yaw_in) > 2.0f || ystl::abs (pitch_off - pitch_in) > 2.0f;

  if (!ystl::fequal (yaw_off, yaw_in) || !ystl::fequal (pitch_off, pitch_in)) {
    pev->v_angle.y = ystl::wrap_angle (dod_deploy_yaw_ + yaw_in);
    pev->v_angle.x = dod_deploy_pitch_ + pitch_in;

    pev->angles.y = pev->v_angle.y;
    pev->angles.x = -pev->v_angle.x / 3.0f;
  }

  // how long the target has been out of the field of fire (DodProne packs the gun up for it)
  if (outside && !game.IsNullEntity (enemy_)) {
    if (dod_deploy_out_ <= 0.0f) {
      dod_deploy_out_ = game.Time ();
    }
  }
  else {
    dod_deploy_out_ = 0.0f;
  }
  return outside;
}

const DodSpot *Bot::DodHeldZone () {
  // the sandbag zone the bot holds now (the spot it was sent to is a zone), nullptr for any other spot
  const auto &spots = dod::Spots ();

  if (dod_spot_ < 0 || dod_spot_ >= spots.size<int> () || spots[dod_spot_].kind != DodSpotKind::Sandbag) {
    return nullptr;
  }
  return &spots[dod_spot_];
}

void Bot::DodProne () {
  // the machine guns are fired from the bipod (the spread of the shots drops and the 30cal, mg34 and mg42 are reloaded only there): the bot lies
  // down for an enemy that is far enough, sets the bipod up with the secondary fire, and when the fight is over, or the enemy is near, packs it
  // up and gets up; the server lets the stance change once a second and not while the fire button is held
  if (!IsAlive ()) {
    return;
  }
  const float now = game.Time ();

  if (now < dod_prone_time_) {
    return;
  }
  const auto *held = dod::FindWeapon (dod_weapon_, pev->playerclass);
  const bool machinegun = held && held->role == DodRole::Machinegun;
  const bool prone = pev->iuser3 == kDodStanceProne;
  const bool deployed = IsDodMgDeployed ();
  const bool in_zone = ystl::fequal (pev->vuser1.x, kDodSandbagZone);

  // the bot stands among the sandbags (inside the box of a zone): it does not lie down on top of them, the weapon is set on the sandbags
  const bool on_bags = dod::SandbagAt (pev->origin) != nullptr;

  const bool has_enemy = !game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy) && !dod_dash_;
  const float distance = has_enemy ? pev->origin.distance (enemy_->v.origin) : 0.0f;

  // an empty 30cal, mg34 or mg42 with ammo left is reloaded on the bipod only
  const bool bipod_gun = dod_weapon_ == kDodWeaponMg42 || dod_weapon_ == kDodWeaponCal30 || dod_weapon_ == kDodWeaponMg34;
  const bool dry_here = bipod_gun && dod_clip_ <= 0 && DodAmmoReserve (dod_weapon_) > 0;

  if (deployed && dry_here) {
    pev->button |= IN_RELOAD;
    dod_prone_time_ = now + 1.0f;
    return;
  }

  // the zone the bot holds: the weapon is set on the sandbags as soon as the bot stands in the zone (standing, the secondary fire; the client does not pass it while the
  // bot moves), and stays there as long as the bot holds the zone
  // (in a fight too: the zone is the place to fight from; and near the zone the bot does not lie down in the open on the way, see DodObjectivePriority); only in the zone the
  // bot holds: any other zone it passes on the way is none of its business, and a bot that left its zone packs up like any other (the code below)
  const auto *zone = DodHeldZone ();

  if (machinegun && zone != nullptr && dod::InSandbagBox (*zone, pev->origin) && !prone) {
    // an enemy out of the field of fire for a second: the gun is taken off the sandbags to turn (it is set again facing him)
    if (deployed && dod_deploy_out_ > 0.0f && now - dod_deploy_out_ > 1.0f) {
      dod_secondary_ = true;
      pev->button |= IN_ATTACK2;
      dod_prone_time_ = now + 1.2f;

      return;
    }

    // the gun goes on the sandbags when there is somebody to shoot at: the enemy in the field of the zone, a fresh contact of the team near, or an empty
    // gun to reload; an enemy off the field of the zone is shot standing (the gun set again faced the yaw of the zone, away from him, and the bot twitched and
    // did not shoot)
    bool reason = dry_here;

    if (has_enemy) {
      const auto to = enemy_->v.origin - pev->origin;
      const float off = ystl::abs (ystl::wrap_angle (ystl::rad2deg (ystl::atan2f (to.y, to.x)) - static_cast<float> (zone->yaw)));

      reason = reason || off < 40.0f;
    }
    else {
      edict_t *contact = nullptr;
      ystl::Vector contact_origin {};

      reason = reason || now - dod_last_shot_ < 10.0f ||
               (bots.GetNearestTeamContact (team_, pev->origin, contact, contact_origin, 15.0f) && pev->origin.distance2d (contact_origin) <= 1500.0f);
    }

    if (!deployed && in_zone && reason && dod_gren_state_ == 0 && !reload_data_.is_reloading) {
      dod_secondary_ = true;
      pev->button |= IN_ATTACK2;
      dod_prone_time_ = now + 1.2f;
    }
    return;
  }

  if (machinegun && ((has_enemy && distance > 450.0f) || (dry_here && (!has_enemy || distance > 450.0f))) && !dod_dash_ && dod_gren_state_ == 0 &&
      !IsOnLadder () && !IsInWater ()) {
    if (pev->iuser3 == 0 && !deployed && !in_zone && !on_bags) {
      if (!IsDucking ()) {
        IssueCommand ("sprone");
        dod_prone_time_ = now + 1.2f;
        dod_fire_lock_ = now + 1.5f; // the client hides the weapon for the stance change
      }
    }
    else if (!deployed && (prone || in_zone)) {
      dod_secondary_ = true;
      pev->button |= IN_ATTACK2;
      dod_prone_time_ = now + 1.2f;
    }
    return;
  }

  // a rifleman or a sniper shoots a far enemy lying (the stance does not change the spread in the server, but the bot is steady and a small
  // target), and stays down while the enemy is in view at more than 600
  const bool marksman = held && (held->role == DodRole::Rifle || held->role == DodRole::Sniper);

  if (marksman && has_enemy && distance > 900.0f && pev->iuser3 == 0 && !on_bags && !IsDucking () && dod_gren_state_ == 0 && !IsOnLadder () && !IsInWater ()) {
    IssueCommand ("sprone");
    dod_prone_time_ = now + 1.2f;
    dod_fire_lock_ = now + 1.5f;
    return;
  }
  const bool stays_down = machinegun || (marksman && has_enemy && distance > 600.0f);

  // the fight is over (nobody in view for 3 s), the enemy is near or the weapon does not call for the stance any more: pack up and get up
  const bool calm = dod_dash_ || (!has_enemy && now - dod_last_shot_ > 3.0f);
  const bool near_enemy = has_enemy && distance < 250.0f;

  // the enemy has been out of the field of fire of the deployed gun for a second: the gun is packed up to turn
  const bool out_of_window = deployed && dod_deploy_out_ > 0.0f && now - dod_deploy_out_ > 1.0f;

  if (deployed && (calm || near_enemy || !stays_down || out_of_window)) {
    dod_secondary_ = true;
    pev->button |= IN_ATTACK2;
    dod_prone_time_ = now + 1.2f;
  }
  else if (prone && !deployed && (calm || near_enemy || !stays_down)) {
    IssueCommand ("sprone");
    dod_prone_time_ = now + 1.2f;
    dod_fire_lock_ = now + 1.5f;
  }
}

void Bot::DodSprint () {
  // the speed key of the client is the run button of the server: 330 instead of 220, and 30 stamina points go every second; the bot uses it
  // for the long ways when nobody is around (from 75 points of stamina down to 30) and to run away from a grenade
  const float now = game.Time ();
  const float stamina = pev->fuser4;

  // a sprint broken off for a moment (a duck under a beam, a step, a slow turn at a node, a prop on the way) goes on when the way is clear again: the 75 points of a new
  // start were asked after every such moment, and with 30 points spent a second the bot did not sprint again until the stamina grew back (it sprinted on the straights only)
  const bool running = dod_sprint_ || now < dod_sprint_grace_;
  const bool fleeing = game.Time () < dod_flee_until_;
  bool want = false;

  if (IsAlive () && move_to_goal_ && move_speed_ > 150.0f && !IsDucking () && !IsOnLadder () && !IsInWater () && !IsDodMgDeployed () &&
      !IsDodScoped () && !IsDodRocketRaised () && dod_gren_state_ == 0) {

    if (fleeing) {
      want = stamina > 15.0f;
    }
    else if (game.IsNullEntity (enemy_) && !has_flag (states_, Sense::SeeingEnemy) && !has_flag (states_, Sense::SuspectEnemy)) {
      want = running ? stamina > 30.0f : stamina > 75.0f;
    }
    else if (dod_dash_ && !game.IsNullEntity (enemy_) && pev->origin.distance (enemy_->v.origin) > 450.0f) {
      want = running ? stamina > 20.0f : stamina > 50.0f; // the dash to a control point past the far enemies
    }
  }

  if (want) {
    dod_sprint_grace_ = now + 1.5f;
  }
  dod_sprint_ = want;

  if (want) {
    pev->button |= IN_RUN;
    move_speed_ = MaxSpeed ();
  }
}

void Bot::DodIdleWeapon () {
  // the scope of a sniper rifle and the launcher on the shoulder hold the player at the speed of 42-50 (CheckPlayerSpeed of the server),
  // so both are put away as soon as there is nobody to shoot at
  const float now = game.Time ();

  // a breakable the bot aims its launcher at is somebody to shoot at too
  if (now < dod_scope_time_ || now - dod_last_shot_ < 2.0f || now - dod_destroy_aim_ < 1.0f) {
    return;
  }

  if (!game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy)) {
    return;
  }
  const auto *held = dod::FindWeapon (dod_weapon_, pev->playerclass);

  if (!held) {
    return;
  }

  if ((held->role == DodRole::Sniper && IsDodScoped ()) || (held->role == DodRole::Rocket && IsDodRocketRaised ())) {
    dod_secondary_ = true;
    pev->button |= IN_ATTACK2;
    dod_scope_time_ = now + 1.5f;
  }
}

void Bot::CheckReload () {
  // reload the weapon in the hands when it is low and the bot is not fighting

  reload_data_.check_timer.start (3.0f);

  if (dod_gren_state_ != 0) {
    return; // the grenade is being thrown
  }

  const auto *info = dod::FindWeapon (dod_weapon_, pev->playerclass);

  if (!info) {
    return;
  }
  const bool fighting = !game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy);

  if (!fighting) {
    // a launcher on the shoulder holds the bot at the speed of 50, it is put down when there is nobody to shoot at (a breakable the bot
    // aims at is somebody: the launcher raised for it was put down at once, and the tanks of dod_jagd and the radar of dod_glider stood)
    if (info->role == DodRole::Rocket && IsDodRocketRaised () && game.Time () - dod_destroy_aim_ > 1.0f) {
      dod_secondary_ = true;
      pev->button |= IN_ATTACK2;
      return;
    }

    // after a fight in the face (the knife) the bot goes back to the weapon it carries for the middle distance
    if (info->role == DodRole::Melee || info->role == DodRole::Grenade || info->role == DodRole::Other) {
      const int wanted = DodChooseWeapon (600.0f);

      if (wanted != 0 && wanted != dod_weapon_ && !last_weapon_switch_timer_.less_than (1.2f)) {
        SelectDodWeapon (wanted);
      }
      return;
    }
  }

  if (info->role == DodRole::Melee || info->role == DodRole::Grenade || info->role == DodRole::Other) {
    return;
  }

  // a launcher is reloaded only when it is down
  if (info->role == DodRole::Rocket && IsDodRocketRaised ()) {
    return;
  }

  // a clip of 255 means the weapon shows its ammo instead of a clip
  if (dod_clip_ == 255 || DodAmmoReserve (dod_weapon_) <= 0) {
    return;
  }
  const int max_clip = dod::WeaponProp (dod_weapon_).max_clip;

  if (dod_clip_ <= 0 || (max_clip > 0 && dod_clip_ < max_clip / 3)) {
    DodReload ();
  }
}

void Bot::FireWeapons () {
  // the firing of the bot: the weapon for the distance, the reload of an empty clip and the trigger

  if (is_using_grenade_) {
    return;
  }
  const float distance = look_at_.distance (GetEyesPos ());

  // friend in the line of fire: stop but do not update the shoot time
  if (IsFriendInLineOfFire (distance)) {
    fire_hurts_friend_ = true;
    dod_fire_why_ = "friend in the line";

    if (game.Time () - dod_destroy_aim_ < 0.5f && cv_dod_report_interval.As<float> () > 0.0f && game.Time () > dod_destroy_log_) {
      dod_destroy_log_ = game.Time () + 4.0f;
      ctrl.Msg ("Bot %s holds the rocket at breakable %d: a friend in the line of fire.", pev->netname.chars (), dod_destroy_);
    }
    return;
  }
  fire_hurts_friend_ = false;

  const auto *held = dod::FindWeapon (dod_weapon_, pev->playerclass);

  // the dash to a control point passes the enemies that are far: no shots wasted on them, and the scope and the launcher that hold the
  // bot at 42-50 units a second are put away
  if (dod_dash_ && distance > 450.0f) {
    const float now = game.Time ();

    if (held && now >= dod_scope_time_ && ((held->role == DodRole::Sniper && IsDodScoped ()) || (held->role == DodRole::Rocket && IsDodRocketRaised ()))) {
      dod_secondary_ = true;
      pev->button |= IN_ATTACK2;
      dod_scope_time_ = now + 1.5f;
    }
    shoot_time_ = now + 0.3f;
    dod_fire_why_ = "dash past";
    return;
  }
  int wanted = DodChooseWeapon (distance);

  // a breakable the launcher aims at is shot with it at any distance (the weapon for the distance of 200 to a tank of dod_jagd was another one,
  // the rocket was never fired)
  if (held && held->role == DodRole::Rocket && game.Time () - dod_destroy_aim_ < 0.5f) {
    wanted = dod_weapon_;
  }

  // in the face of the enemy the weapon in the hands deals with it when it can (a rifle with a bayonet or a butt strikes with the
  // secondary fire, an automatic weapon with rounds in the clip shoots), the knife is drawn only for the weapons that cannot
  if (distance < 70.0f && DodOwnedOfRole (DodRole::Melee) != 0) {
    const bool deals_with_it = held && (held->melee_secondary || (held->automatic && dod_clip_ > 0));

    if (!deals_with_it) {
      wanted = DodOwnedOfRole (DodRole::Melee);
    }
  }

  if (wanted != 0 && wanted != dod_weapon_) {
    // a launcher on the shoulder is not put away by the server (CanHolster): it is lowered first, the switch comes after (the bot asked for the other gun for a
    // whole fight with the launcher up and never shot)
    if (held && held->role == DodRole::Rocket && IsDodRocketRaised ()) {
      if (game.Time () >= dod_scope_time_) {
        dod_secondary_ = true;
        pev->button |= IN_ATTACK2;
        dod_scope_time_ = game.Time () + 1.5f;
      }
      shoot_time_ = game.Time () + 0.3f;
      dod_fire_why_ = "lower the launcher";
      return;
    }

    if (!last_weapon_switch_timer_.less_than (1.2f)) {
      SelectDodWeapon (wanted);
    }
    shoot_time_ = game.Time () + 0.3f;
    dod_fire_why_ = "switch";
    return;
  }

  if (!held) {
    dod_fire_why_ = "no weapon";
    return;
  }
  dod_fire_why_ = "fired";

  switch (held->role) {
  case DodRole::Melee:
    if (distance < 80.0f && (old_buttons_ & IN_ATTACK) == 0) {
      pev->button |= IN_ATTACK;
    }
    shoot_time_ = game.Time () + held->fire_delay;
    return;

  case DodRole::Rocket: {
    // a launcher fires only from the shoulder (the secondary fire raises and lowers it) and is reloaded only down
    const float now = game.Time ();
    const bool raised = IsDodRocketRaised ();

    if (dod_clip_ <= 0) {
      if (raised) {
        dod_secondary_ = true;
        pev->button |= IN_ATTACK2;
        shoot_time_ = now + 1.0f;
      }
      else {
        pev->button |= IN_RELOAD;
        shoot_time_ = now + 1.5f;
      }
      dod_fire_why_ = "launcher empty";
      return;
    }

    if (!raised) {
      dod_fire_why_ = "raise";
      if (now >= dod_rocket_time_) {
        dod_secondary_ = true;
        pev->button |= IN_ATTACK2;
        dod_rocket_time_ = now + 2.0f; // the raise takes about as long
      }
      shoot_time_ = now + 0.3f;
      return;
    }

    if (now < dod_rocket_time_) {
      shoot_time_ = now + 0.2f;
      dod_fire_why_ = "on the shoulder soon";
      return;
    }
    pev->button |= IN_ATTACK;

    // the difficulty: a noob takes longer between the rockets (up to 0.8 s more), the aim at a breakable is checked before, so the shot itself is not worse
    shoot_time_ = now + held->fire_delay + rg (0.0f, 0.5f) + static_cast<float> (4 - DodSkill ()) * 0.2f;
    dod_last_shot_ = now;

    // the matches of the tests tell the rockets fired at the breakables
    if (now - dod_destroy_aim_ < 0.5f && cv_dod_report_interval.As<float> () > 0.0f) {
      ctrl.Msg ("Bot %s fires a rocket at breakable %d (clip %d before the shot, ammo %d).", pev->netname.chars (), dod_destroy_, dod_clip_, DodAmmoReserve (dod_weapon_));
    }
    return;
  }

  case DodRole::Grenade:
  case DodRole::Other:
    // not handled yet: the bot holds something it cannot use, take a gun
    if (wanted != 0 && !last_weapon_switch_timer_.less_than (1.2f)) {
      SelectDodWeapon (wanted);
    }
    shoot_time_ = game.Time () + 0.5f;
    return;

  default:
    break;
  }

  // the sniper rifles: scope in for the far target and out for the near one (the secondary fire toggles it, the game zooms out by itself after
  // the shot), and stand still, the spread of a moving shooter is 25 times the one of a scoped one that stands
  if (held->role == DodRole::Sniper) {
    const float now = game.Time ();
    const bool far_target = distance > 600.0f;

    if (IsDodScoped () != far_target) {
      if (now >= dod_scope_time_) {
        dod_secondary_ = true;
        pev->button |= IN_ATTACK2;
        dod_scope_time_ = now + 1.3f;
      }
      shoot_time_ = now + 0.2f;
      return;
    }

    if (far_target && pev->velocity.length2d () > 40.0f) {
      move_speed_ = 0.0f;
      strafe_speed_ = 0.0f;
      shoot_time_ = now + 0.15f;
      return;
    }

    // crouch up to 900 units, farther the bot lies down (DodProne); a crouch blocks the prone, so there is none beyond that
    if (far_target && distance < 900.0f && pev->iuser3 == 0) {
      pev->button |= IN_DUCK;
    }
  }
  else if (held->role == DodRole::Rifle && distance > 600.0f) {
    // the same for the riflemen: the strafing of the fight spoils the shot (the spread grows above 45 units a second), so the bot stops
    if (pev->velocity.length2d () > 40.0f) {
      move_speed_ = 0.0f;
      strafe_speed_ = 0.0f;
      shoot_time_ = game.Time () + 0.15f;
      return;
    }

    if (distance < 900.0f && pev->iuser3 == 0) {
      pev->button |= IN_DUCK;
    }
  }

  // the mg42 overheats: the trigger is released at 85 and pulled again at 35 (the server stops the gun at 99 and needs a released trigger)
  if (dod_weapon_ == kDodWeaponMg42) {
    const float now = game.Time ();

    dod::CoolHeat (dod_heat_, dod_heat_time_, now);

    if (dod_heat_ >= 85.0f) {
      dod_overheated_ = true;
    }
    else if (dod_heat_ <= 35.0f) {
      dod_overheated_ = false;
    }

    if (dod_overheated_) {
      shoot_time_ = now + 0.3f;
      return;
    }
  }

  // the bayonet or the butt of the rifle in reach (64 units from the gun): when the clip is empty or the shot has just been fired, since the
  // strike is quicker than the next round of a bolt or the reload under the face of the enemy
  if (held->melee_secondary && distance < 60.0f && (dod_clip_ <= 0 || game.Time () - dod_last_shot_ < 1.0f)) {
    dod_secondary_ = true;
    pev->button |= IN_ATTACK2;
    shoot_time_ = game.Time () + held->melee_delay;
    return;
  }

  // an empty clip: the reload, then the trigger again
  if (dod_clip_ <= 0) {
    DodReload ();
    shoot_time_ = game.Time () + 1.0f;
    return;
  }

  if (held->automatic) {
    pev->button |= IN_ATTACK;
    shoot_time_ = game.Time ();
    dod_last_shot_ = game.Time ();
  }
  else if ((old_buttons_ & IN_ATTACK) == 0) {
    pev->button |= IN_ATTACK;
    shoot_time_ = game.Time () + held->fire_delay + rg (0.0f, 0.15f);
    dod_last_shot_ = game.Time ();
  }
}

bool Bot::DodLadderAngles (ystl::Vector &angles, int &strafe) {
  // the game climbs a ladder by the keys and the angles of the move (PM_LadderMove): the speed into the face of the ladder turns into the climb, up for a view
  // level or up and down only for a view down steeper than 45 degrees; the look of the bot at its next node (some 30 degrees down on the way down) held it on
  // the ladder. The bot on a ladder faces it square and looks up or down by the end of its way, and keeps to the middle of it with the side keys (the hole
  // over the ladder of dod_charlie is narrower than the ladder, a bot at its edge hit a beam with its head); a node off the ladder at its own height is walked to
  strafe = 0;
  dod_ladder_strafe_ = 9; // (the report: the ladder move was not made in this think)
  dod_ladder_hop_ = false;

  if (!IsOnLadder () || ystl::fzero (move_speed_) || GetTaskId () == TaskId::Attack) {
    dod_ladder_block_since_ = 0.0f;
    dod_ladder_lateral_ = 0.0f;

    return false;
  }
  edict_t *ladder = nullptr;
  float nearest = kInfiniteDistance;

  // (every ladder of the map by the distance to its box: the center of a long ladder is far from the bot at its end)
  game.SearchEntities ("classname", "func_ladder", [&] (edict_t *e) {
    const ystl::Vector closest { ystl::clamp (pev->origin.x, e->v.absmin.x, e->v.absmax.x), ystl::clamp (pev->origin.y, e->v.absmin.y, e->v.absmax.y),
      ystl::clamp (pev->origin.z, e->v.absmin.z, e->v.absmax.z) };
    const float distance = pev->origin.distance_sq (closest);

    if (distance < nearest) {
      nearest = distance;
      ladder = e;
    }
    return EntitySearchResult::Continue;
  });

  if (game.IsNullEntity (ladder) || nearest > ystl::sqrf (48.0f)) {
    return false;
  }
  const auto center = ladder->v.absmin + ladder->v.size * 0.5f;

  // a ladder thick enough for the player to stand in (over the steep ramp of dod_saints): it has no face to stand square to, the bot walks it the way
  // it walks the ground
  if (pev->origin.x > ladder->v.absmin.x && pev->origin.x < ladder->v.absmax.x && pev->origin.y > ladder->v.absmin.y && pev->origin.y < ladder->v.absmax.y) {
    return false;
  }

  // the face of the ladder is across its thin side
  float yaw = 0.0f;

  if (ladder->v.size.x < ladder->v.size.y) {
    yaw = center.x > pev->origin.x ? 0.0f : 180.0f;
  }
  else {
    yaw = center.y > pev->origin.y ? 90.0f : -90.0f;
  }

  // a ladder over a block with a sloped top (the ramp of dod_saints, too steep to walk: the ladder is the block) has the slope for its face: the bot
  // faces the high end, the side keys bring it from the side of the block to the middle (it climbed the side of the block toward its thin side and hung
  // there until the last resort)
  if (ladder->v.size.x >= 24.0f && ladder->v.size.y >= 24.0f) {
    const bool long_y = ladder->v.size.x < ladder->v.size.y;

    // (the top of the block the ladder is: a brush model of the box of the ladder, not the floor of a shaft the ladder fills; no block, no slope)
    const auto top_at = [&] (float x, float y) {
      Trace::Result tr {};
      trace.Line (ystl::Vector (x, y, ladder->v.absmax.z + 4.0f), ystl::Vector (x, y, ladder->v.absmin.z - 4.0f), TraceIgnore::Monsters, Ent (), &tr);

      const bool block = tr.fraction < 1.0f && !game.IsNullEntity (tr.hit) && tr.hit != ladder && (tr.hit->v.absmin - ladder->v.absmin).length () < 6.0f &&
                         (tr.hit->v.absmax - ladder->v.absmax).length () < 6.0f;

      return block ? tr.end_pos.z : ladder->v.absmax.z;
    };
    const ystl::Vector low_end = long_y ? ystl::Vector (center.x, ladder->v.absmin.y + 8.0f, 0.0f) : ystl::Vector (ladder->v.absmin.x + 8.0f, center.y, 0.0f);
    const ystl::Vector high_end = long_y ? ystl::Vector (center.x, ladder->v.absmax.y - 8.0f, 0.0f) : ystl::Vector (ladder->v.absmax.x - 8.0f, center.y, 0.0f);

    const float z_low = top_at (low_end.x, low_end.y);
    const float z_high = top_at (high_end.x, high_end.y);

    if (ystl::abs (z_high - z_low) > 32.0f) {
      const auto &up_end = z_high > z_low ? high_end : low_end;
      yaw = ystl::rad2deg (ystl::atan2f (up_end.y - center.y, up_end.x - center.x));
    }
  }
  const float rise = dest_origin_.z - pev->origin.z;
  const float aside = dest_origin_.distance2d (pev->origin);

  // a node off to the side and a short drop below is walked to, the bot steps off the ladder and falls the rest (the ramp of dod_saints is a ladder
  // in a solid block, the bots hung on its side fifty units over the floor and climbed down into it; the top of the ladder of dod_kraftstoff by a
  // crouch hole forty units lower)
  // (with a floor under the step only: the ladder of dod_kraftstoff goes down a shaft, the bot that stepped off at its top fell in)
  bool step_off = rise < -16.0f && rise > -72.0f && aside > 48.0f;

  if (step_off) {
    const auto step = pev->origin + (dest_origin_ - pev->origin).normalize2d () * 32.0f;

    Trace::Result tr {};
    trace.Hull (step, step - ystl::Vector (0.0f, 0.0f, 96.0f), TraceIgnore::Monsters, human_hull, Ent (), &tr);

    step_off = !tr.start_solid && !tr.all_solid && tr.fraction < 1.0f;
  }
  // a node off to the side and above, within the reach of the ladder, is climbed to its height first: the walk off the ladder below it runs into the lip
  // of the hole (the top of the shaft of dod_kraftstoff: the bot 14 units under the node pushed into the rim of the floor until the last resort)
  const bool to_lip = !step_off && aside >= 40.0f && rise > 2.0f && rise <= 16.0f && pev->origin.z - 36.0f < ladder->v.absmax.z;
  const bool along = !step_off && (aside < 40.0f || ystl::abs (rise) > 16.0f || to_lip);

  if (!along) {
    // the end of the climb: the node is off the ladder at the height of the bot, it is walked to; a node across the ladder (behind the wall it hangs on,
    // dod_kalt) would turn the walk into the face into a climb, the bot goes along the ladder past its end first
    auto to = dest_origin_ - pev->origin;
    const ystl::Vector face { ystl::cosf (ystl::deg2rad (yaw)), ystl::sinf (ystl::deg2rad (yaw)), 0.0f };

    if (to.normalize2d ().dot (face) > 0.2f) {
      const bool long_y = ladder->v.size.x < ladder->v.size.y;
      const float half = (long_y ? ladder->v.size.y : ladder->v.size.x) * 0.5f + 24.0f;
      const float side = long_y ? (dest_origin_.y >= center.y ? 1.0f : -1.0f) : (dest_origin_.x >= center.x ? 1.0f : -1.0f);

      to = long_y ? ystl::Vector { 0.0f, center.y + side * half - pev->origin.y, 0.0f } : ystl::Vector { center.x + side * half - pev->origin.x, 0.0f, 0.0f };
    }
    angles = { 0.0f, ystl::rad2deg (ystl::atan2f (to.y, to.x)), 0.0f };
    dod_ladder_sent_ = angles;
    dod_ladder_strafe_ = 0;

    return true;
  }
  const bool up = to_lip || (ystl::abs (rise) > 16.0f ? rise > 0.0f : ladder_dir_ == LadderDir::Up);

  // (the pitch of the engine is down for a positive value)
  angles = { up ? -80.0f : 80.0f, yaw, 0.0f };

  // the side keys move the player along the ladder (the right of the view facing the ladder)
  const ystl::Vector right { ystl::sinf (ystl::deg2rad (yaw)), -ystl::cosf (ystl::deg2rad (yaw)), 0.0f };
  const ystl::Vector face { ystl::cosf (ystl::deg2rad (yaw)), ystl::sinf (ystl::deg2rad (yaw)), 0.0f };

  // the head against the ceiling on the way up: the hole the ladder goes through is narrower than the ladder and off its middle (dod_charlie: the body
  // passes only within a few units of one side and two units off the wall, the bot pressed to the wall in the middle stood under the beam for minutes);
  // the free column next to the bot is looked for along the ladder, two units off the wall, the bot goes there, and pushes off the ladder with the jump
  // key once to get off the wall (a move on a ladder has no way off its face, the player that grabs it again hangs at its edge, not at the wall)
  const float now = game.Time ();

  if (up && pev->velocity.z < 5.0f) {
    Trace::Result tr {};
    trace.Hull (pev->origin, pev->origin + ystl::Vector (0.0f, 0.0f, 12.0f), TraceIgnore::Monsters, human_hull, Ent (), &tr);

    // (the world is the null entity of the game)
    if (tr.fraction < 1.0f && tr.hit != ladder && (game.IsNullEntity (tr.hit) || !game.IsPlayerEntity (tr.hit))) {
      if (ystl::fzero (dod_ladder_block_since_)) {
        dod_ladder_block_since_ = now;

        // (the nearest free column along the ladder within 32 units, a few units off the wall)
        const float base = (pev->origin - center).get2d ().dot (right);
        float best = kInfiniteDistance;

        for (float shift = -32.0f; shift <= 32.0f; shift += 2.0f) {
          const auto pos = pev->origin + right * shift - face * 4.0f;
          trace.Hull (pos, pos + ystl::Vector (0.0f, 0.0f, 48.0f), TraceIgnore::Monsters, human_hull, Ent (), &tr);

          if (!tr.start_solid && !tr.all_solid && tr.fraction >= 1.0f && ystl::abs (shift) < ystl::abs (best)) {
            best = shift;
          }
        }
        dod_ladder_lateral_ = best < kInfiniteDistance ? base + best : 0.0f;
      }
      else if (now - dod_ladder_block_since_ > 0.4f && ystl::abs ((pev->origin - center).get2d ().dot (right) - dod_ladder_lateral_) <= 2.0f) {
        dod_ladder_hop_ = true;
        dod_ladder_block_since_ = 0.0f;
      }
    }
    else if (!ystl::fzero (dod_ladder_block_since_) && now - dod_ladder_block_since_ > 2.0f) {
      dod_ladder_block_since_ = 0.0f;
    }
  }
  else if (pev->velocity.z > 20.0f) {
    dod_ladder_block_since_ = 0.0f;
  }
  // a player on the ladder in the way of the bot that does not go its way (one coming down over the bot that climbs, one climbing or standing at the foot
  // under the bot that comes down): the bot passes him at the side of the ladder, its body clear of his, on its own side of him or on the other when that
  // one is in the wall (the ladder of dod_vicenza by the balcony: one bot stood on the head of the other at its foot, neither moved until the last resort)
  const float mine = (pev->origin - center).get2d ().dot (right);

  for (const auto &client : clients) {
    if (!client.IsUsedAndAlive () || client.ent == Ent ()) {
      continue;
    }
    const auto &other = client.ent->v;
    const float dz = other.origin.z - pev->origin.z;

    // (over the bot that climbs only a player on the ladder: one standing by the hole the ladder goes up through is not passed, the bot that went aside
    // of him climbed under the rim of the hole of dod_kalt until the last resort; no pass with no room for it by the ladder)
    if ((up ? dz : -dz) <= 0.0f || ystl::abs (dz) > 96.0f || other.origin.distance2d (pev->origin) > 40.0f ||
        (up ? other.velocity.z > 10.0f || other.movetype != MOVETYPE_FLY : other.velocity.z < -10.0f)) {
      continue;
    }
    const float theirs = (other.origin - center).get2d ().dot (right);
    const float side = ystl::abs (mine - theirs) > 1.0f ? (mine > theirs ? 1.0f : -1.0f) : (up ? -1.0f : 1.0f);

    const auto clear_at = [&] (float s) {
      Trace::Result tr {};
      trace.Hull (pev->origin, pev->origin + right * (theirs + s * 36.0f - mine), TraceIgnore::Monsters, human_hull, Ent (), &tr);

      return !tr.start_solid && !tr.all_solid && tr.fraction >= 1.0f;
    };

    if (clear_at (side)) {
      dod_ladder_pass_ = theirs + side * 36.0f;
      dod_ladder_pass_until_ = now + 1.5f;
    }
    else if (clear_at (-side)) {
      dod_ladder_pass_ = theirs - side * 36.0f;
      dod_ladder_pass_until_ = now + 1.5f;
    }

    break;
  }
  const float off = (now < dod_ladder_pass_until_ ? dod_ladder_pass_ : dod_ladder_lateral_) - mine;

  // (within two units on a ladder as narrow as the body: the hole in the floor of a house of dod_kalt the ladder goes down through lets the body in only
  // within a few units of its middle, a bot four units off stood on its rim; four on a wider one, the ramp of dod_saints stopped more bots with two and eight)
  const float width = ladder->v.size.x < ladder->v.size.y ? ladder->v.size.y : ladder->v.size.x;
  const float slack = width <= 40.0f ? 2.0f : 4.0f;

  if (off > slack) {
    strafe = 1;
  }
  else if (off < -slack) {
    strafe = -1;
  }
  dod_ladder_sent_ = angles;
  dod_ladder_strafe_ = strafe;

  return true;
}

bool Bot::DodAdvance (float distance_sq, int approach) {
  // sturmbot "advance": against a far enemy the bot picks a node nearer to him from which he is not seen (a wall, a corner, a wreck between them), runs to it
  // with the gun on him and fights from there; the yapb fight (strafe, stay, cover when hurt) does the rest
  const float now = game.Time ();

  auto give_up = [&] () {
    dod_advance_node_ = -1;
    dod_advance_until_ = 0.0f;
  };

  const auto *held = dod::FindWeapon (dod_weapon_, pev->playerclass);
  const bool fits = held && (held->role == DodRole::Rifle || held->role == DodRole::Smg) && !reload_data_.is_reloading &&
                    !IsDodMgDeployed () && !IsDodScoped () && !UsesKnife () && approach >= 50 && IsOnFloor () && !IsOnLadder () && !IsInWater () &&
                    distance_sq > ystl::sqrf (900.0f) && GetTaskId () != TaskId::SeekCover && pev->iuser3 == 0;

  if (!fits) {
    give_up ();
    return false;
  }

  if (dod_advance_node_ >= 0) {
    if (!graph.Exists (dod_advance_node_) || now > dod_advance_until_) {
      give_up ();
      return false;
    }
    const auto &target = graph[dod_advance_node_].origin;

    if (pev->origin.distance2d (target) < 24.0f) {
      give_up ();
      dod_advance_next_ = now + rg (3.0f, 6.0f); // the bot fights from the cover for a while

      return false;
    }

    // the run with the face on the enemy: the way to the node in the axes of the view
    ystl::Vector forward {}, right {};
    pev->v_angle.angle_vectors (&forward, &right, nullptr);

    const auto to = (target - pev->origin).normalize2d ();
    move_speed_ = (to | forward.normalize2d ()) * MaxSpeed ();
    strafe_speed_ = (to | right.normalize2d ()) * MaxSpeed ();

    return true;
  }

  if (now < dod_advance_next_) {
    return false;
  }
  dod_advance_next_ = now + 2.0f;

  const auto enemy_eyes = enemy_->v.origin + enemy_->v.view_ofs;
  const float own = pev->origin.distance2d (enemy_->v.origin);
  const auto ahead = pev->origin + (enemy_->v.origin - pev->origin).normalize2d () * 300.0f;

  int best = -1;
  float best_distance = kInfiniteDistance;
  int tests = 0;

  for (const auto node : graph.GetNearestInRadius (350.0f, ahead, 16)) {
    if (tests >= 6) {
      break;
    }
    const auto &origin = graph[node].origin;
    const float there = origin.distance2d (enemy_->v.origin);

    // nearer to the enemy by a step worth the run, and a short run
    if (there > own - 150.0f || pev->origin.distance2d (origin) > 450.0f || there >= best_distance) {
      continue;
    }

    // the enemy does not see a crouching player at the node
    Trace::Result tr {};
    trace.Line ({ origin.x, origin.y, origin.z }, enemy_eyes, TraceIgnore::Everything, nullptr, &tr);

    if (ystl::fequal (tr.fraction, 1.0f)) {
      continue;
    }
    ++tests;

    if (!graph.IsWalkable (pev->origin, origin)) {
      continue;
    }
    best = node;
    best_distance = there;
  }

  if (best >= 0) {
    dod_advance_node_ = best;
    dod_advance_until_ = now + 4.0f;
  }
  return false;
}

} // namespace bot
