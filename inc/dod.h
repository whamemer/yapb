//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// day of defeat 1.3: the weapons are numbered the way the server numbers them (the bit of pev->weapons, the id in the weapon messages)
namespace bot {

constexpr int kDodMaxWeaponId = 40; // the highest id the server uses, the bits of pev->weapons hold the first 31

// the machine guns with the bipod flags of the server: they are reloaded on the bipod, the mg42 also overheats
constexpr int kDodWeaponMg42 = 17;
constexpr int kDodWeaponCal30 = 18;
constexpr int kDodWeaponMg34 = 21;

// the stance of the player in the entvars of the server
constexpr int kDodStanceProne = 1; // pev->iuser3 of a prone player
constexpr int kDodStanceProneDeployed = 2; // pev->iuser3 of a prone player with the bipod deployed
constexpr float kDodSandbagZone = 1.0f; // pev->vuser1.x inside a sandbag zone, a machine gun can be deployed there
constexpr float kDodSandbagDeployed = 2.0f; // pev->vuser1.x with the weapon on the sandbag

// what the weapon is for, the bot picks the weapon by the role and the distance
enum class DodRole : int32_t {
  None,
  Melee, // knives and the spade
  Pistol,
  Rifle, // semi-automatic and bolt-action rifles
  Smg, // automatic weapons for short and medium range
  Machinegun, // automatic weapons with long bursts
  Sniper, // scoped rifles
  Rocket, // bazooka, panzerschreck, piat (need to be deployed, not handled yet)
  Grenade,
  Other // mortar, binoculars
};

struct DodWeaponInfo {
  int id {};
  const char *classname {};
  DodRole role {};
  bool automatic {}; // the fire button is held down
  float fire_delay {}; // seconds between two shots of a weapon that is not automatic
  bool melee_secondary {}; // the secondary fire strikes with the bayonet or the butt (reach 64 units), the knife is not needed
  float melee_delay {}; // seconds before the weapon can be used again after the strike
};

// what the weapon list message tells about the weapon
struct DodWeaponProp {
  bool known {};
  int ammo1 { -1 }; // index of the ammo of the weapon in the ammo messages, -1 if it uses none
  int ammo1_max {};
  int slot {};
  int pos {};
  int flags {};
  int max_clip {};
};

namespace dod {

// the weapon by the server id, nullptr when the id is not known
const DodWeaponInfo *FindWeapon (int id);

// the data of the last weapon list message for the id
DodWeaponProp &WeaponProp (int id);

// the counter-strike weapon the generic code of the bot takes the weapon for (zoom, shield and burst modes are avoided on purpose)
Weapon ProxyWeapon (DodRole role);

// the barrel of the mg42 cools by 6 points a second, but only after 0.1 s without a shot (every shot pushes the cooling think back)
void CoolHeat (float &heat, float &stamp, float now);

} // namespace dod
} // namespace bot
