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

const DodWeaponInfo *dod::FindWeapon (int id) {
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

Weapon dod::ProxyWeapon (DodRole role) {
  switch (role) {
  case DodRole::Melee:
    return Weapon::Knife;

  case DodRole::Pistol:
    return Weapon::P228;

  case DodRole::Rifle:
    return Weapon::Galil;

  case DodRole::Smg:
    return Weapon::MP5;

  case DodRole::Machinegun:
    return Weapon::M249;

  case DodRole::Sniper:
    return Weapon::G3SG1;

  default:
    return Weapon::Invalid;
  }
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
  const auto *info = dod::FindWeapon (id);
  const auto proxy = info ? dod::ProxyWeapon (info->role) : Weapon::Invalid;

  bot_->dod_weapon_ = id;
  bot_->dod_clip_ = args_[clip].long_;

  // the generic code of the bot knows the kind of the weapon in the hands by the counter-strike weapon of the same kind
  bot_->current_weapon_ = proxy;
  bot_->weapon_type_ = proxy != Weapon::Invalid ? conf.GetWeaponType (proxy) : WeaponType::None;

  if (proxy != Weapon::Invalid) {
    bot_->ammo_in_clip_[ystl::to_underlying (proxy)] = args_[clip].long_;
  }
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
    const auto *info = dod::FindWeapon (id);

    if (info && info->role == role) {
      return id;
    }
  }
  return 0;
}

int Bot::DodChooseWeapon (float distance) const {
  // the weapon for the distance: the roles in the order the bot prefers them there, the first one with ammo wins
  static constexpr DodRole kClose[] = { DodRole::Smg, DodRole::Machinegun, DodRole::Rifle, DodRole::Pistol, DodRole::Sniper };
  static constexpr DodRole kMiddle[] = { DodRole::Rifle, DodRole::Smg, DodRole::Machinegun, DodRole::Sniper, DodRole::Pistol };
  static constexpr DodRole kFar[] = { DodRole::Sniper, DodRole::Rifle, DodRole::Machinegun, DodRole::Smg, DodRole::Pistol };

  const DodRole *order = distance < 250.0f ? kClose : (distance < 900.0f ? kMiddle : kFar);

  for (int i = 0; i < 5; ++i) {
    const int id = DodOwnedOfRole (order[i]);

    if (id == 0) {
      continue;
    }

    // the clip is known only for the weapon in the hands, the others are taken for loaded
    const bool usable = id == dod_weapon_ ? (dod_clip_ > 0 || DodAmmoReserve (id) > 0) : true;

    if (usable) {
      return id;
    }
  }
  return 0;
}

void Bot::SelectDodWeapon (int id) {
  const auto *info = dod::FindWeapon (id);

  if (!info) {
    return;
  }
  IssueCommand ("%s", info->classname);
  last_weapon_switch_timer_.start ();
}

void Bot::SelectBestWeaponDod () {
  // called by the tasks at their start: take the weapon for the middle distance, or for the enemy when there is one
  const float distance = game.IsNullEntity (enemy_) ? 600.0f : pev->origin.distance (enemy_->v.origin);
  const int wanted = DodChooseWeapon (distance);

  if (wanted != 0 && wanted != dod_weapon_ && !last_weapon_switch_timer_.less_than (1.2f)) {
    SelectDodWeapon (wanted);
  }
}

void Bot::SelectWeaponByIdDod (Weapon id) {
  // the tasks of counter-strike ask for the knife, the grenades and the bomb by their counter-strike weapons
  if (id == Weapon::Knife) {
    const int melee = DodOwnedOfRole (DodRole::Melee);

    if (melee != 0 && melee != dod_weapon_) {
      SelectDodWeapon (melee);
    }
  }
}

void Bot::CheckReloadDod () {
  // reload the weapon in the hands when it is low and the bot is not fighting

  reload_data_.check_timer.start (3.0f);

  const auto *info = dod::FindWeapon (dod_weapon_);

  if (!info || info->role == DodRole::Melee || info->role == DodRole::Grenade || info->role == DodRole::Rocket || info->role == DodRole::Other) {
    return;
  }

  // a clip of 255 means the weapon shows its ammo instead of a clip
  if (dod_clip_ == 255 || DodAmmoReserve (dod_weapon_) <= 0) {
    return;
  }
  const int max_clip = dod::WeaponProp (dod_weapon_).max_clip;

  if (dod_clip_ <= 0 || (max_clip > 0 && dod_clip_ < max_clip / 3)) {
    pev->button |= IN_RELOAD;
  }
}

void Bot::FireWeaponsDod () {
  // the firing of the bot: the weapon for the distance, the reload of an empty clip and the trigger

  if (is_using_grenade_) {
    return;
  }
  const float distance = look_at_.distance (GetEyesPos ());

  // friend in the line of fire: stop but do not update the shoot time
  if (IsFriendInLineOfFire (distance)) {
    fire_hurts_friend_ = true;
    return;
  }
  fire_hurts_friend_ = false;

  const auto *held = dod::FindWeapon (dod_weapon_);
  int wanted = DodChooseWeapon (distance);

  // in the face of the enemy the weapon in the hands deals with it when it can (a rifle with a bayonet or a butt strikes with the
  // secondary fire, an automatic weapon with rounds in the clip shoots), the knife is drawn only for the weapons that cannot
  if (distance < 70.0f && DodOwnedOfRole (DodRole::Melee) != 0) {
    const bool deals_with_it = held && (held->melee_secondary || (held->automatic && dod_clip_ > 0));

    if (!deals_with_it) {
      wanted = DodOwnedOfRole (DodRole::Melee);
    }
  }

  if (wanted != 0 && wanted != dod_weapon_) {
    if (!last_weapon_switch_timer_.less_than (1.2f)) {
      SelectDodWeapon (wanted);
    }
    shoot_time_ = game.Time () + 0.3f;
    return;
  }

  if (!held) {
    return;
  }

  switch (held->role) {
  case DodRole::Melee:
    if (distance < 80.0f && (old_buttons_ & IN_ATTACK) == 0) {
      pev->button |= IN_ATTACK;
    }
    shoot_time_ = game.Time () + held->fire_delay;
    return;

  case DodRole::Rocket:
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
    pev->button |= IN_RELOAD;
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

} // namespace bot
