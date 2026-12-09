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

// the roles of the classes: the composition of the team is made from them
enum class DodClassRole : int32_t {
  Rifle,
  Smg,
  Machinegun,
  Sniper,
  Rocket,
  Count
};

enum class DodFaction : int32_t {
  Us,
  Brit,
  Axis
};

// a class the bot can take: the number of the server, the command, the cvar of its limit, the role and the faction
struct DodClassEntry {
  int index {};
  const char *command {};
  const char *limit_cvar {};
  DodClassRole role {};
  DodFaction faction {};
};

// a control point of the map with the capture area that belongs to it; the keys come from the entity data while the map loads
struct DodPoint {
  edict_t *ent {};
  int index {}; // point_index, counted from 1
  ystl::String name {}; // point_name
  ystl::String target_name {}; // targetname, the capture area names it in target
  ystl::String model[2] {}; // point_allies_model and point_axis_model, the flag shows its owner by the model
  int body[2] {}; // point_allies_model_bodygroup and point_axis_model_bodygroup, a map can use one model for all the owners (dod_caen) and tell them by the body
  bool can_touch[2] { true, true }; // point_can_allies_touch and point_can_axis_touch
  edict_t *area {}; // the dod_capture_area of the point
  edict_t *charge_areas[4] {}; // the breakables a charge is set at, one after another, the biggest first (the bridge of dod_escape, then the rebar under it)
  int charge_count {};
  int area_time { 1 }; // area_time_to_cap, seconds
  int area_need[2] { 1, 1 }; // area_allies_numcap and area_axis_numcap, the players the capture needs inside the area
  bool area_can[2] { true, true }; // area_allies_cancap and area_axis_cancap
  ystl::String group {}; // area_object_group: the capture counts only for a player who carries an object of the group
  int default_owner {}; // point_default_owner
  int destroy { -1 }; // the index in the destroy objectives when a breakable fires the relay of the point
  int told_index { -1 }; // the index of the point in the messages of the server (InitObj, SetObj)
  int told_owner { -1 }; // the owner the server told last, -1 before it told one
  ystl::String master {}; // the master of the point: it is out of play while the master is off (the tanks of dod_zalec wait for the fountain)
  ystl::String area_master {}; // the master of the capture area: the area takes nobody while it is off (the fountain of dod_zalec is the first stage)
  edict_t *gate {}; // a breakable of the group in the area that gives no point: the charge blows it first, the area is behind it (the wall of the bunker of dod_glider)
  edict_t *capture_area {}; // the capture area of a point with a gate, the area is the gate while it stands
  ystl::String gate_group {}; // the group of the charge of the gate for a point with no group of its own, the point has it only while the gate stands (the bunker of dod_glider is taken by standing in it)
};

// a breakable the team has to break to get a point: it fires a relay (through a multi_manager) that gives the point to the side of the relay (dod_relay_team)
struct DodDestroy {
  edict_t *ent {};
  int point { -1 }; // the index in the points
  int side {}; // 1 allies, 2 axis
  bool sonic {}; // spawnflags 512: only the explosives (rockets, mortar shells) hurt it
  ystl::String group {}; // capobj_group: a charge of this group blows it, the carrier touches it (the bridge of dod_escape), the launchers do not shoot it
  int next { -1 }; // the next breakable of the same point: all of them are broken for the point (the four panels of the radar of dod_glider)
};

// an object a player picks up and carries to a capture area of its group (the documents of dod_jagd)
struct DodObject {
  edict_t *ent {};
  ystl::String group {}; // object_group
  int owner {}; // object_owner: the team that owns it, the other one takes it
  ystl::Vector home {}; // where the map puts it (the origin key): an object that lies elsewhere is dropped, and the touch of its owner sends it home
};

// a place where a bot stood still for five seconds and more on a walking task: the link it was on (the node it left and the node it goes to), how many times, and where it stood last
struct DodStuckLink {
  int from { -1 };
  int to { -1 };
  int count {};
  int goal { -1 };
  float time {};
  ystl::Vector at {};
  char state[256] {}; // what the bot did at the last stand (the duck, the speed key, the stance, on a ladder the view and the keys), for the report
};

// a turn back: a bot that was on its way to a goal and got another goal in the opposite direction before it came near the first one;
// the turns are counted by what the bot was doing before and after, the report lists the most frequent kinds
struct DodTurn {
  ystl::String kind {}; // the task and the purpose before and after
  int count {};
  float time {};
  ystl::Vector at {};
  ystl::String who {};
};

// the route round the shortest way from the spawn of a team to a control point: the node of it that is the farthest from the shortest way,
// how much longer the route is and how far its nodes are from the shortest way on the average
struct DodFlank {
  static constexpr int kMaxWays = 3;

  int count {}; // the ways round found, each one is another corridor than the shortest way and the ways found before it
  int via[kMaxWays] { -1, -1, -1 };
  float ratio[kMaxWays] {};
  float spread[kMaxWays] {};
};

// the kinds of the spots of the annotation of a map (conf/ann/<map>.ann, made from the facts in the waypoints of Sturmbot)
enum class DodSpotKind : int32_t {
  Sniper,
  Guard,
  Prone,
  Crouch,
  Break,
  Bazooka,
  Object,
  ObjCap,
  CapArea,
  Flag,
  Button,
  Walk, // a place of the way of the author of the waypoints, no special task: it only seeds the analysis of the graph
  Aim, // the point a sniper or a guard looks at from the spot next to it (within 64 units of it); not a place to walk to, nothing is seeded from it
  Sandbag, // a dod_trigger_sandbag of the map (not of the annotation): standing inside it, facing the way of its yaw, a machine gun is set up on the sandbags
  Count
};

// a spot of the annotation and the node of the graph it is bound to
struct DodSpot {
  DodSpotKind kind {};
  int side {}; // 0 both teams, 1 allies, 2 axis
  ystl::Vector origin {};
  int node { -1 }; // the node of the graph near the spot, -1 when there is none
  float gap {}; // distance to the node

  // a sandbag zone: the box of the trigger, the yaw the weapon faces (the server takes the zone only when the player looks within the range of it, in degrees)
  ystl::Vector lo {};
  ystl::Vector hi {};
  int yaw {};
  int range { 5 };
  ystl::Vector stand {}; // where a bot stands to set the weapon up: on the floor inside the box (touched with the box of the player), room for the standing hull
};

// how far the bots that went to a sandbag zone got, and why they gave it up
enum class DodZoneEvent : int32_t {
  Arrived, // the bot came to the node of a zone and holds it
  Taken, // the server took the zone for the bot (vuser1.x is 1) or the weapon is on the sandbags
  Deployed, // the weapon was set on the sandbags
  Outside, // given up: the bot never got into the box of the trigger
  Ducking, // given up inside the box: the bot was ducking (the server does not take the zone from a ducking player)
  Weapon, // given up inside the box: no machine gun in the hands
  Turn, // given up inside the box: the face is not within the range of the yaw of the zone
  Other, // given up inside the box for another reason
  Count
};

// what the bots learn about the spots of the roles (a sniper rifle, a machine gun or a launcher sits at a spot): the time a bot has held it, the enemies it saw there, the kills and
// the deaths; the spots where the enemy comes and the kills are made are chosen more often, the empty ones and the deadly ones less
enum class DodSpotEvent : int32_t {
  Hold, // ten seconds of a bot at the spot
  Contact, // a bot at the spot saw an enemy within 1500 units (not more often than every ten seconds)
  Kill, // a bot at the spot (within 300 units) killed an enemy
  Death, // a bot that held the spot was killed within 300 units of it
  Count
};

// the numbers of the voice commands in the table of the server (s_VoiceCommands, dlls/dod_shared.cpp): the voice menus give the same number as S + 9 * (menu - 1)
constexpr int kDodVoiceAttack = 1;
constexpr int kDodVoiceHold = 2;
constexpr int kDodVoiceFallback = 3;
constexpr int kDodVoiceStickTogether = 6;
constexpr int kDodVoiceBackup = 12;
constexpr int kDodVoiceGoGoGo = 19;
constexpr int kDodVoiceDisplace = 20;

namespace dod {

// the number of a voice command by its name (voice_backup is 12), 0 when it is not one; the name of the number the other way round, nullptr when there is none
int VoiceIndex (ystl::StringRef command);
const char *VoiceName (int index);

// the class by the number of the server, nullptr for the ones the bot does not take (mortars, the scoped variants)
const DodClassEntry *FindClass (int index);

// the weapon by the server id, nullptr when the id is not known; the scoped enfield (class 23) and the scoped fg42 (class 16) are the weapons
// 25 and 23 of the server as well, so the class of the player is needed to tell them from the plain ones
const DodWeaponInfo *FindWeapon (int id, int playerclass = 0);

// the data of the last weapon list message for the id
DodWeaponProp &WeaponProp (int id);

// the kind of a weapon as the generic code of the bot (aim, fight style, camping) knows it
WeaponType TypeOfRole (DodRole role);

// the bits of pev->weapons (the ids of the server, up to 31) of the weapons of a role, of all the guns, of the primary ones (all but the pistols), of the sniper rifles
uint32_t RoleMask (DodRole role);
uint32_t GunMask ();
uint32_t PrimaryMask ();
uint32_t SniperMask ();

// the keys of the entity data of the map (every key of every entity while it loads), the points are collected from them
void OnObjectiveKeyValue (edict_t *ent, const KeyValueData *kvd);

// the dense client props of the map (env_model with no targetname: drawn by the client only, the traces of the server go through them), they stop the sight of the bots
void LoadProps ();
void AddProp (const ystl::Vector &origin, float yaw, const ystl::Vector &mins, const ystl::Vector &maxs); // the box in the axes of the model
void ClearProps ();
int PropCount ();
bool PropBlocks (const ystl::Vector &from, const ystl::Vector &to);

// the points of the map are made when the entities exist (the level initialization)
void BuildObjectives ();
const ystl::Array<DodPoint> &Points ();

// does the team own more points of the map than the enemy does
bool HoldsMorePoints (Team team);

// the side holds the point (a delivery area of its own with objects of the enemy left to bring is not held, it is to be taken)
bool PointHeld (const DodPoint &point, int side);

// who owns the point now: 0 nobody, 1 allies, 2 axis
int PointOwner (const DodPoint &point);
bool PointCanCapture (const DodPoint &point, int side);

// the owner of a point the server tells (InitObj names the entity of the point and its index, SetObj the index only: entity -1)
void TellPointOwner (int entity, int index, int owner);

// a point a breakable gives away that the side may take by hand too: an area of an object group (the radar of dod_glider falls to the four
// panels shot by the launchers, or to a charge set in the area at its foot)
bool PointByHand (const DodPoint &point, int side);

// the breakable a charge is set at now, for a point blown by charges: the first of them that stands (the area of the point follows it)
void UpdateChargeAreas ();

// the breakable of the point the launchers shoot now (the first of its breakables that stands), -1 when none stands
int PointDestroyTarget (const DodPoint &point);

// the breakable gives a point (it is one of the objectives of the map)
bool IsObjectiveBreakable (edict_t *ent);

// the center of the capture area (the flag when the point has no area) and whether a position is inside the area
ystl::Vector PointCenter (const DodPoint &point);
bool InPointArea (const DodPoint &point, const ystl::Vector &position);

// the breakables that give a point and the objects that are carried to the areas
const ystl::Array<DodDestroy> &Destroys ();
const ystl::Array<DodObject> &Objects ();

// the breakable stands (not broken yet), the middle of it, whether the point is out of play (its breakable is broken: the relay has given it away for good)
bool DestroyAlive (const DodDestroy &destroy);
ystl::Vector DestroyCenter (const DodDestroy &destroy);
bool PointLocked (const DodPoint &point);
bool GateStands (const DodPoint &point);

// the master of a point or of an area is on (UTIL_IsMasterTriggered of the server, a name with '~' is inverted): the state is read from a wall toggle of the name, which the map
// toggles together with its env_state (the server keeps the state of an env_state to itself); a master with no such wall counts as on
bool MasterOn (const ystl::String &master);

// the point is in play: its master and the master of its area are on
bool PointActive (const DodPoint &point);

// the object of the group of the point (index in the objects, -1 for none) and whether somebody carries it (it is not drawn then)
int ObjectOf (const DodPoint &point);
bool ObjectCarried (const DodObject &object);

// the object lies away from its place and nobody carries it
bool ObjectDropped (const DodObject &object);

// who took the objects: made from the moment the object stops being drawn (the closest living player of the side that takes it), the entity index of the carrier, 0 for nobody
void UpdateObjects ();
int ObjectCarrier (int object);
void ForgetCarrier (int object);

// the side has a breakable to break on the map (the team takes launchers for it)
bool NeedsLaunchers (int side);

// the nodes to shoot the breakable from, the best first (the sight of the center, 270..800 units, the places of the annotation first)
// the trace hit the breakable or another breakable that gives the same point (the two breakables of a tank of dod_zalec lie in one place, the sight of one hits the other)
bool HitsDestroy (const DodDestroy &destroy, edict_t *hit);

int DestroyCandidates (int destroy, int *nodes, int capacity);

// the stands of the bots (bots that stood still for five seconds and more on the way): the places are counted by the link of the graph, the report lists the worst ones
void NoteStuck (int from, int to, const ystl::Vector &at, int goal, const char *state = "");
const ystl::Array<DodStuckLink> &StuckLinks ();
int StuckTotal ();

// the planner adds this many units to a link the bots stood still on: 250 for a stand, four stands at most (almost every link costs nothing extra); the stands are kept between
// the sessions of the map in dod_stands_<map>.txt of the logs folder (by the origins of the nodes, so a new graph keeps them), and the counts are halved when they are read:
// a place that does not hold the bots any more is forgotten
float StandPenalty (int from, int to);
void SaveStands ();

// the turns back of the bots (see DodTurn) and the number of the goals the bots were given since the map started
void NoteTrip ();
void NoteTurn (ystl::StringRef kind, const ystl::Vector &at, ystl::StringRef who);
const ystl::Array<DodTurn> &Turns ();
int TurnTotal ();
int TripTotal ();

// the machine gun nests of the enemy: a gunner with the bipod or the sandbag deployed that a bot of the other side has seen (the bots shout "machine gun ahead", so the whole side knows),
// remembered for 45 seconds after the last sight; at most eight. A node in the field of fire (50 degrees to both sides of the way the gunner looks, up to 1100 units, in the sight of the
// gun when the table of the sights is there) costs the planner 1.5 times the length of the link that leads to it, the closer to the gun the more (x0.5 at the limit of the range, x1.5 at the
// gun), so the bots take the way round when there is one
void NoteNest (int owner, int side, const ystl::Vector &origin, float yaw);
void ForgetNest (int owner);
void ResetNests ();
float NestPenalty (int side, int node, int distance);

// the number that grows when a nest appears or moves (the bots on their way look for another one), how many nests are known now and how many were seen since the round started
int NestVersion ();
int NestCount ();
int NestsSeen ();

// a nest of the enemy of the side (1 allies, 2 axis) within the range of the origin
bool NestNear (int side, const ystl::Vector &origin, float range);

// the gunner has a machine gun and it is deployed (the bipod of the prone player or the weapon on the sandbag)
bool IsDeployedGunner (const edict_t *ent);

// the flank route to the point for the side (1 allies, 2 axis), nullptr when the map has no real way round; made at the first call, when the
// graph is there
const DodFlank *Flank (int side, int point);

// the decisions on the way round of the bots that have just come from the spawn, for the report: 0 decided, 1 an errand at the point,
// 2 no way round to the point, 3 away from the spawn, 4 near the point, 5 the shortest way by the load, 6 a way round
void NoteFlank (int what);

// the bots wedged in the map that gave up their lives, for the report
void NoteLastResort (const ystl::Vector &where);
int LastResorts ();

// the still bots with the body in the solid moved out of it, for the report
void NoteUnduck (const ystl::Vector &where);
int Unducks ();
const ystl::Array<ystl::Vector> &UnduckPlaces ();

// the waits for the wave of the attack, for the report: the ones that ended with the wave and the ones that ran out of time
void NoteWave (bool gathered);
const int *Waves ();
const ystl::Array<ystl::Vector> &LastResortPlaces ();
const int *FlankNotes ();

// the annotation of the map: read when the level starts, bound to the nodes of the graph when the graph is there
void LoadSpots ();
const ystl::Array<DodSpot> &Spots ();

// the spots as they were read, no binding to the graph (the analysis of the map takes its seeds from them while the graph is made)
const ystl::Array<DodSpot> &RawSpots ();

// the counts of the spots by the side of the bot that held them (1 allies, 2 axis; the same spot of an annotation is held by both): the choice of a spot (DodRoleGoal) takes
// the cost of it from the rates of the counts, and they are kept between the sessions of the map in dod_spots_<map>.txt of the logs folder (by the origin of the spot, and the counts
// are halved when they are read, so a spot that changes is forgotten). With less than 30 seconds held there is no cost either way; the rest is
// (contacts + 3 * kills - 3 * deaths) / (holds + 3) - 0.3, cut to -0.6..1.0 and taken times -300: from +180 (nobody comes, or the bots die there) to -300 (the enemy comes and dies)
void NoteSpot (int spot, int side, DodSpotEvent event);
float SpotValueCost (int spot, int side);
int SpotCount (int spot, int side, DodSpotEvent event);
void SaveSpotValues ();
void ResetSpotValues ();

// the sandbag zone whose box a player standing at the origin touches (the box of the player is 16 units round the center), nullptr when there is none
const DodSpot *SandbagAt (const ystl::Vector &origin);
bool InSandbagBox (const DodSpot &zone, const ystl::Vector &origin);

// the node is the one of a guard spot of the annotation for the side (a place the author chose to hold from)
bool GuardSpotAt (int node, int side);

// the holds of the sandbag zones are counted since the map started (yb dodspots prints them)
void NoteZone (DodZoneEvent event);
int ZoneCount (DodZoneEvent event);

// the middle of the spawns of the side (the allies are 1)
const ystl::Vector &SpawnCenter (int side);

// the nodes of the graph inside the area and the node the bots go to for the point
int NodesInArea (const DodPoint &point);

// the nodes a bot can go to for the point, the nearest to the middle of the capture area first; the nearest to the flag when the area has none
int PointCandidates (const DodPoint &point, int *nodes, int capacity);
int PointNode (const DodPoint &point, bool spread = false);

// the barrel of the mg42 cools by 6 points a second, but only after 0.1 s without a shot (every shot pushes the cooling think back)
void CoolHeat (float &heat, float &stamp, float now);

} // namespace dod
} // namespace bot
