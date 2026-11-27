//
// YaPB test host: unit/dod_objectives.
//
// SPDX-License-Identifier: Unlicense
//
// Day of defeat objectives made from the keys of the entities of a map (the way the server dll hands them over while the map loads): the chain
// breakable -> multi_manager -> dod_point_relay -> dod_control_point, the owner of a flag told by its model and its body, a point behind a breakable,
// the objects of a group and the capture area that names the group.
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

TEST_CASE ("unit/dod_objectives") {
  testhost::FakeEngine engine;
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  // the keys of the entity data arrive one by one, with the class of the entity
  auto feed = [] (edict_t *ent, const char *classname, const char *name, const char *value) {
    KeyValueData kvd {};

    kvd.szClassName = const_cast<char *> (classname);
    kvd.szKeyName = const_cast<char *> (name);
    kvd.szValue = const_cast<char *> (value);

    dod::OnObjectiveKeyValue (ent, &kvd);
  };

  // the tanks of dod_jagd: a breakable fires a manager, the manager names the relay in a key, the relay gives the point to the axis
  auto *tank_point = engine.SpawnEntity ("dod_control_point");
  feed (tank_point, "dod_control_point", "point_name", "POINT_TANK");
  feed (tank_point, "dod_control_point", "targetname", "tank_cap");
  feed (tank_point, "dod_control_point", "point_index", "3");
  feed (tank_point, "dod_control_point", "point_default_owner", "1");
  feed (tank_point, "dod_control_point", "point_allies_model", "models/mapmodels/null.mdl");
  feed (tank_point, "dod_control_point", "point_axis_model", "models/mapmodels/null.mdl");

  auto *relay = engine.SpawnEntity ("dod_point_relay");
  feed (relay, "dod_point_relay", "targetname", "tank_caprelay");
  feed (relay, "dod_point_relay", "target", "tank_cap");
  feed (relay, "dod_point_relay", "dod_relay_team", "2");

  auto *manager = engine.SpawnEntity ("multi_manager");
  feed (manager, "multi_manager", "targetname", "tank_offmulti");
  feed (manager, "multi_manager", "spawnflags", "1");
  feed (manager, "multi_manager", "tank_fire", "0.4");
  feed (manager, "multi_manager", "tank_caprelay#1", "0");

  auto *breakable = engine.SpawnEntity ("func_breakable");
  feed (breakable, "func_breakable", "target", "tank_offmulti");
  feed (breakable, "func_breakable", "spawnflags", "544");
  feed (breakable, "func_breakable", "capobj_group", "axisbomb"); // (dod_zalec: a group of a charge that no object of the map carries)
  breakable->v.solid = SOLID_BSP;

  // a breakable that fires something else gives no point
  auto *wall = engine.SpawnEntity ("func_breakable");
  feed (wall, "func_breakable", "target", "somewhere");
  feed (wall, "func_breakable", "spawnflags", "0");
  wall->v.solid = SOLID_BSP;

  // a flag that tells its owner by the body of one model (dod_caen), and the capture area of an object group with the object
  auto *flag_point = engine.SpawnEntity ("dod_control_point");
  feed (flag_point, "dod_control_point", "point_name", "POINT_FLAG");
  feed (flag_point, "dod_control_point", "targetname", "flag_cap");
  feed (flag_point, "dod_control_point", "point_index", "4");
  feed (flag_point, "dod_control_point", "point_default_owner", "2");
  feed (flag_point, "dod_control_point", "point_allies_model", "models/mapmodels/flags.mdl");
  feed (flag_point, "dod_control_point", "point_axis_model", "models/mapmodels/flags.mdl");
  feed (flag_point, "dod_control_point", "point_allies_model_bodygroup", "2");

  // the touch keys say the opposite of their names (dod_flugplatz): the flag in the area is taken by the area alone, the flag without an area is touched by the axis only
  feed (flag_point, "dod_control_point", "point_can_allies_touch", "1");
  feed (flag_point, "dod_control_point", "point_can_axis_touch", "1");

  auto *touch_point = engine.SpawnEntity ("dod_control_point");
  feed (touch_point, "dod_control_point", "point_name", "POINT_TOUCH");
  feed (touch_point, "dod_control_point", "point_index", "5");
  feed (touch_point, "dod_control_point", "point_can_allies_touch", "1");
  feed (touch_point, "dod_control_point", "point_can_axis_touch", "0");

  auto *area = engine.SpawnEntity ("dod_capture_area");
  feed (area, "dod_capture_area", "target", "flag_cap");
  feed (area, "dod_capture_area", "area_object_group", "documents");
  feed (area, "dod_capture_area", "area_time_to_cap", "5");

  auto *object = engine.SpawnEntity ("dod_object");
  feed (object, "dod_object", "object_group", "documents");
  feed (object, "dod_object", "object_owner", "2");
  feed (object, "dod_object", "origin", "100 200 300");
  object->v.origin = ystl::Vector (100.0f, 200.0f, 300.0f);

  // a sandbag zone: the yaw of the angles key and the range of its own key, the box of the trigger
  auto *sandbag = engine.SpawnEntity ("dod_trigger_sandbag");
  feed (sandbag, "dod_trigger_sandbag", "angles", "0 270 0");
  feed (sandbag, "dod_trigger_sandbag", "sandbag_range", "15");
  sandbag->v.absmin = ystl::Vector (500.0f, 500.0f, 0.0f);
  sandbag->v.absmax = ystl::Vector (540.0f, 560.0f, 48.0f);

  // the level starts: the world entity exists and the objectives are made from the keys the entities handed over
  testhost::FakeGameApi gamedll {};
  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDIR "/dod/dlls/" YAPB_TEST_DLLSUFFIX, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  const auto &points = dod::Points ();
  HOST_REQUIRE (points.size () == 3);

  int tank = -1, flag = -1, touch = -1;

  for (int i = 0; i < points.size<int> (); ++i) {
    if (strcmp (points[i].name.chars (), "POINT_TANK") == 0) {
      tank = i;
    }
    else if (strcmp (points[i].name.chars (), "POINT_FLAG") == 0) {
      flag = i;
    }
    else if (strcmp (points[i].name.chars (), "POINT_TOUCH") == 0) {
      touch = i;
    }
  }
  HOST_REQUIRE (tank >= 0 && flag >= 0 && touch >= 0);

  CHECK (dod::PointCanCapture (points[flag], 1));
  CHECK (dod::PointCanCapture (points[flag], 2));
  CHECK (!dod::PointCanCapture (points[touch], 1));
  CHECK (dod::PointCanCapture (points[touch], 2));

  // the chain was found through the manager (the '#' of a repeated key is cut), the wall that fires nothing of the kind gave nothing
  const auto &destroys = dod::Destroys ();
  HOST_REQUIRE (destroys.size () == 1);

  CHECK (destroys[0].ent == breakable);
  CHECK (destroys[0].point == tank);
  CHECK (destroys[0].side == 2);
  CHECK (destroys[0].sonic);
  CHECK (destroys[0].group.empty ());
  CHECK (points[tank].group.empty ());

  // a breakable that fills the place of the target (the smoke of a tank of dod_zalec) is hit as the target, the wall aside is not
  breakable->v.absmin = ystl::Vector (-100.0f, -50.0f, 0.0f);
  breakable->v.absmax = ystl::Vector (100.0f, 50.0f, 80.0f);

  auto *smoke = engine.SpawnEntity ("func_breakable");
  smoke->v.solid = SOLID_BSP;
  smoke->v.absmin = ystl::Vector (-102.0f, -52.0f, 0.0f);
  smoke->v.absmax = ystl::Vector (102.0f, 52.0f, 81.0f);

  wall->v.absmin = ystl::Vector (300.0f, 300.0f, 0.0f);
  wall->v.absmax = ystl::Vector (310.0f, 400.0f, 100.0f);

  CHECK (dod::HitsDestroy (destroys[0], breakable));
  CHECK (dod::HitsDestroy (destroys[0], smoke));
  CHECK (!dod::HitsDestroy (destroys[0], wall));
  CHECK (!dod::HitsDestroy (destroys[0], nullptr));

  // the master of a point is read from the wall toggle of its name (dod_zalec: the fountain while it stands, the tanks after it is gone), a master with no wall is on
  auto *stage = engine.SpawnEntity ("func_wall_toggle");
  stage->v.targetname = string_t (engine.Funcs ().pfnAllocString ("spawn_state"));
  stage->v.solid = SOLID_BSP;

  CHECK (dod::MasterOn (ystl::String ("spawn_state")));
  CHECK (!dod::MasterOn (ystl::String ("~spawn_state")));
  CHECK (dod::MasterOn (ystl::String ("")));
  CHECK (dod::MasterOn (ystl::String ("no_such_master")));

  stage->v.solid = SOLID_NOT;

  CHECK (!dod::MasterOn (ystl::String ("spawn_state")));
  CHECK (dod::MasterOn (ystl::String ("~spawn_state")));
  CHECK (points[tank].destroy == 0);
  CHECK (points[flag].destroy == -1);
  CHECK (points[tank].default_owner == 1);

  // the point is the default owner's while the breakable stands, the side of the relay's after it is broken, and out of play then
  CHECK (dod::DestroyAlive (destroys[0]));
  CHECK (dod::PointOwner (points[tank]) == 1);
  CHECK (!dod::PointLocked (points[tank]));
  CHECK (!dod::PointCanCapture (points[tank], 2));
  CHECK (dod::NeedsLaunchers (2));
  CHECK (!dod::NeedsLaunchers (1));

  breakable->v.solid = SOLID_NOT;

  CHECK (!dod::DestroyAlive (destroys[0]));
  CHECK (dod::PointOwner (points[tank]) == 2);
  CHECK (dod::PointLocked (points[tank]));
  CHECK (!dod::NeedsLaunchers (2));

  // the flag: one model for every owner, the body tells (allies 2, axis 0 by the default, anything else is nobody)
  flag_point->v.model = engine.Funcs ().pfnAllocString ("models/mapmodels/flags.mdl");

  flag_point->v.body = 2;
  CHECK (dod::PointOwner (points[flag]) == 1);

  flag_point->v.body = 0;
  CHECK (dod::PointOwner (points[flag]) == 2);

  flag_point->v.body = 3;
  CHECK (dod::PointOwner (points[flag]) == 0);

  // the area names the group of the objects, and the object of the group is found for the point
  CHECK (strcmp (points[flag].group.chars (), "documents") == 0);
  CHECK (points[flag].area == area);
  CHECK (points[flag].area_time == 5);

  const auto &objects = dod::Objects ();
  HOST_REQUIRE (objects.size () == 1);

  CHECK (dod::ObjectOf (points[flag]) == 0);
  CHECK (dod::ObjectOf (points[tank]) == -1);
  CHECK (objects[0].ent == object);
  CHECK (objects[0].owner == 2);

  // at home, dropped far from home, carried (an object that is not drawn)
  CHECK (!dod::ObjectCarried (objects[0]));
  CHECK (!dod::ObjectDropped (objects[0]));

  object->v.origin = ystl::Vector (400.0f, 200.0f, 300.0f);
  CHECK (dod::ObjectDropped (objects[0]));

  object->v.effects |= EF_NODRAW;
  CHECK (dod::ObjectCarried (objects[0]));
  CHECK (!dod::ObjectDropped (objects[0]));
  CHECK (dod::ObjectCarrier (0) == 0);

  object->v.effects &= ~EF_NODRAW;
  object->v.origin = ystl::Vector (100.0f, 210.0f, 300.0f);
  CHECK (!dod::ObjectDropped (objects[0]));

  // the sandbag zone joins the spots: the yaw the server cuts to the whole degrees and brings to -180..180 (270 is -90), the range of the key, the middle of the box
  int zones = 0;

  for (const auto &spot : dod::RawSpots ()) {
    if (spot.kind != DodSpotKind::Sandbag) {
      continue;
    }
    ++zones;

    CHECK (spot.yaw == -90);
    CHECK (spot.range == 15);
    CHECK (ystl::fequal (spot.origin.x, 520.0f));
    CHECK (ystl::fequal (spot.origin.y, 530.0f));
    CHECK (ystl::fequal (spot.origin.z, 24.0f));
  }
  CHECK (zones == 1);

  // a player stands in the zone when his box (16 units round the center, 36 up and down) touches the box of the trigger
  CHECK (dod::SandbagAt (ystl::Vector (520.0f, 530.0f, 36.0f)) != nullptr);
  CHECK (dod::SandbagAt (ystl::Vector (550.0f, 530.0f, 36.0f)) != nullptr);
  CHECK (dod::SandbagAt (ystl::Vector (600.0f, 530.0f, 36.0f)) == nullptr);
  CHECK (dod::SandbagAt (ystl::Vector (520.0f, 530.0f, 200.0f)) == nullptr);

  // the stands of the bots cost the planner 250 units each, four at most, and only on the link they were on (and its direction)
  CHECK (dod::StandPenalty (3, 4) == 0.0f);

  dod::NoteStuck (3, 4, ystl::Vector (1.0f, 2.0f, 3.0f), 9);
  dod::NoteStuck (3, 4, ystl::Vector (1.0f, 2.0f, 3.0f), 9);

  CHECK (dod::StandPenalty (3, 4) == 500.0f);
  CHECK (dod::StandPenalty (4, 3) == 0.0f);
  CHECK (dod::StandPenalty (3, 5) == 0.0f);
  CHECK (dod::StandPenalty (-1, 4) == 0.0f);

  for (int i = 0; i < 5; ++i) {
    dod::NoteStuck (3, 4, ystl::Vector (1.0f, 2.0f, 3.0f), 9);
  }
  CHECK (dod::StandPenalty (3, 4) == 1000.0f);

  // a stand on no link is only counted for the report
  const int before = dod::StuckTotal ();

  dod::NoteStuck (-1, 4, ystl::Vector (), -1);

  CHECK (dod::StuckTotal () == before + 1);
  CHECK (dod::StandPenalty (-1, 4) == 0.0f);

  // the counters of the holds are for the report: they start at zero with the map and count each event
  CHECK (dod::ZoneCount (DodZoneEvent::Arrived) == 0);
  CHECK (dod::ZoneCount (DodZoneEvent::Turn) == 0);

  dod::NoteZone (DodZoneEvent::Arrived);
  dod::NoteZone (DodZoneEvent::Arrived);
  dod::NoteZone (DodZoneEvent::Turn);

  CHECK (dod::ZoneCount (DodZoneEvent::Arrived) == 2);
  CHECK (dod::ZoneCount (DodZoneEvent::Turn) == 1);
  CHECK (dod::ZoneCount (DodZoneEvent::Deployed) == 0);

  // what the bots learn about a spot (the sandbag zone is the only one here): nothing is learned from less than 30 seconds held
  dod::ResetSpotValues ();

  CHECK (dod::SpotValueCost (0, 1) == 0.0f);

  for (int i = 0; i < 2; ++i) {
    dod::NoteSpot (0, 1, DodSpotEvent::Hold);
  }
  CHECK (dod::SpotValueCost (0, 1) == 0.0f);

  // two minutes held and nobody came: (0) / (12 + 3) - 0.3 = -0.3, 300 times that is 90 units dearer
  for (int i = 0; i < 10; ++i) {
    dod::NoteSpot (0, 1, DodSpotEvent::Hold);
  }
  CHECK (dod::SpotCount (0, 1, DodSpotEvent::Hold) == 12);
  CHECK (ystl::abs (dod::SpotValueCost (0, 1) - 90.0f) < 0.01f);

  // an enemy seen in every ten seconds: 12 / 15 - 0.3 = 0.5, 150 units cheaper
  for (int i = 0; i < 12; ++i) {
    dod::NoteSpot (0, 1, DodSpotEvent::Contact);
  }
  CHECK (ystl::abs (dod::SpotValueCost (0, 1) + 150.0f) < 0.01f);

  // and kills: the value is cut at 1.0, 300 units cheaper is the most
  for (int i = 0; i < 3; ++i) {
    dod::NoteSpot (0, 1, DodSpotEvent::Kill);
  }
  CHECK (ystl::abs (dod::SpotValueCost (0, 1) + 300.0f) < 0.01f);

  // the other side has counts of its own: 12 holds, 8 contacts, 4 deaths is (8 - 12) / 15 - 0.3 = -0.567, 170 units dearer
  CHECK (dod::SpotValueCost (0, 2) == 0.0f);

  for (int i = 0; i < 12; ++i) {
    dod::NoteSpot (0, 2, DodSpotEvent::Hold);
  }

  for (int i = 0; i < 8; ++i) {
    dod::NoteSpot (0, 2, DodSpotEvent::Contact);
  }

  for (int i = 0; i < 4; ++i) {
    dod::NoteSpot (0, 2, DodSpotEvent::Death);
  }
  CHECK (ystl::abs (dod::SpotValueCost (0, 2) - 170.0f) < 0.01f);
  CHECK (ystl::abs (dod::SpotValueCost (0, 1) + 300.0f) < 0.01f);

  // a spot or a side that is not there costs nothing and counts nothing
  CHECK (dod::SpotValueCost (7, 1) == 0.0f);
  CHECK (dod::SpotValueCost (0, 3) == 0.0f);
  CHECK (dod::SpotValueCost (-1, 1) == 0.0f);

  dod::NoteSpot (-1, 1, DodSpotEvent::Kill);
  dod::NoteSpot (0, 0, DodSpotEvent::Kill);

  CHECK (dod::SpotCount (0, 1, DodSpotEvent::Kill) == 3);
  CHECK (dod::SpotCount (-1, 1, DodSpotEvent::Kill) == 0);

  // the counts go with the map
  dod::ResetSpotValues ();

  CHECK (dod::SpotCount (0, 1, DodSpotEvent::Hold) == 0);
  CHECK (dod::SpotValueCost (0, 1) == 0.0f);
}

TEST_CASE ("unit/dod_props") {
  // a dense client prop (a barrel 48 x 48 x 50, turned by 90 degrees) hides what lies behind it from the eyes, not what is beside it or above it,
  // and not the one who stands inside its box (the ring of the sandbags)
  dod::ClearProps ();
  dod::AddProp ({ 100.0f, 0.0f, 0.0f }, 90.0f, { -24.0f, -10.0f, 0.0f }, { 24.0f, 10.0f, 50.0f });

  CHECK (dod::PropCount () == 1);
  CHECK (dod::PropBlocks ({ 0.0f, 0.0f, 30.0f }, { 200.0f, 0.0f, 30.0f }));
  CHECK (!dod::PropBlocks ({ 0.0f, 40.0f, 30.0f }, { 200.0f, 40.0f, 30.0f }));
  CHECK (!dod::PropBlocks ({ 0.0f, 0.0f, 80.0f }, { 200.0f, 0.0f, 80.0f }));

  // turned by 90 degrees the box is 20 wide along x and 48 along y: a line 20 units off its middle along y still meets it
  CHECK (dod::PropBlocks ({ 0.0f, 20.0f, 30.0f }, { 200.0f, 20.0f, 30.0f }));
  CHECK (!dod::PropBlocks ({ 100.0f, 0.0f, 30.0f }, { 200.0f, 0.0f, 30.0f }));

  dod::ClearProps ();
  CHECK (!dod::PropBlocks ({ 0.0f, 0.0f, 30.0f }, { 200.0f, 0.0f, 30.0f }));
}

} // namespace bot
