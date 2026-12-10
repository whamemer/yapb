//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

namespace {

// the keys of a capture area while the map loads
struct DodAreaDef {
  edict_t *ent {};
  ystl::String target {};
  ystl::String master {};
  int time { 1 };
  int need[2] { 1, 1 };
  bool can[2] { true, true };
  ystl::String group {};
};

// the entities that join a breakable to the point it gives: the breakable names a multi_manager (or the relay) in target, the manager names its targets in its keys,
// the relay names the point in target and the side that gets it in dod_relay_team
struct DodBreakDef {
  edict_t *ent {};
  ystl::String target {};
  ystl::String group {}; // capobj_group
  int flags {};
};

struct DodRelayDef {
  edict_t *ent {};
  ystl::String name {};
  ystl::String target {};
  int side {};
};

struct DodManagerDef {
  edict_t *ent {};
  ystl::String name {};
  ystl::Array<ystl::String> targets {};
};

struct DodObjectDef {
  edict_t *ent {};
  ystl::String group {};
  int owner {};
  ystl::Vector home {};
};

// a dod_trigger_sandbag while the map loads: the yaw is the angles key, the range defaults to 5 degrees like in the server
struct DodSandbagDef {
  edict_t *ent {};
  float yaw {};
  int range { 5 };
};

ystl::Array<DodStuckLink> g_stuck {};
int g_stuck_total = 0;

ystl::Array<DodTurn> g_turns {};
int g_turn_total = 0;
int g_trip_total = 0;

int g_zone_counts[static_cast<int> (DodZoneEvent::Count)] {};

// the links the bots stood still on, for the planner (the stands of the report are in g_stuck): the count of each link, a mark for the nodes such a link starts from (the planner
// asks about every link it looks at, and almost none of them is learned), and the length of the graph the table was bound to
struct DodLearnedLink {
  int from {};
  int to {};
  int count {};
};

ystl::Array<DodLearnedLink> g_learned {};
ystl::Array<uint8_t> g_learned_from {};
int g_learned_graph = -1;

constexpr float kStandUnits = 250.0f; // the cost of a stand in the units of the length of a link
constexpr int kStandMax = 4; // and how many stands count

void AddLearned (int from, int to, int count) {
  for (auto &item : g_learned) {
    if (item.from == from && item.to == to) {
      item.count += count;

      return;
    }
  }
  g_learned.push (DodLearnedLink { from, to, count });

  const size_t need = static_cast<size_t> (from) + 1;

  if (g_learned_from.size () < need) {
    const size_t old = g_learned_from.size ();

    if (!g_learned_from.resize (need + 64)) {
      return;
    }

    for (size_t i = old; i < g_learned_from.size (); ++i) {
      g_learned_from[i] = 0;
    }
  }
  g_learned_from[from] = 1;
}

ystl::String StandsPath () {
  return ystl::strings.join_path (bstor.GetRunningPath (), folders.data, folders.logs, ystl::strings.format ("dod_stands_%s.txt", ystl::String (game.GetMapName ()).lowercase ().chars ()));
}

// the table is read from the file once for the graph the map has now (the origins of the nodes tell the nodes, a new graph finds its own)
void LoadStandsOnce () {
  if (graph.Length () < 1 || g_learned_graph == graph.Length ()) {
    return;
  }
  g_learned_graph = graph.Length ();

  g_learned.clear ();
  g_learned_from.clear ();

  ystl::File file {};

  if (!file.open (StandsPath (), "rt")) {
    return;
  }
  ystl::String line {};

  while (file.get_line (line)) {
    float v[6] {};
    int count = 0;

    if (sscanf (line.chars (), "%f %f %f %f %f %f %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &count) != 7 || count / 2 < 1) {
      continue;
    }
    const int from = graph.GetNearestNoBuckets (ystl::Vector (v[0], v[1], v[2]), 40.0f);
    const int to = graph.GetNearestNoBuckets (ystl::Vector (v[3], v[4], v[5]), 40.0f);

    if (graph.Exists (from) && graph.Exists (to) && from != to) {
      AddLearned (from, to, count / 2);
    }
  }
}

constexpr int kMaxObjects = 32;

float g_objects_time = 0.0f;
bool g_object_carried[kMaxObjects] {}; // the object was not drawn at the last look
int g_object_carrier[kMaxObjects] {}; // the entity index of the player who took it, 0 for nobody

ystl::Array<DodPoint> g_points {};
ystl::Array<DodPoint> g_pending_points {};
ystl::Array<DodAreaDef> g_pending_areas {};
ystl::Array<DodBreakDef> g_pending_breaks {};
ystl::Array<DodRelayDef> g_pending_relays {};
ystl::Array<DodManagerDef> g_pending_managers {};
ystl::Array<DodObjectDef> g_pending_objects {};
ystl::Array<DodSandbagDef> g_pending_sandbags {};

ystl::Array<DodDestroy> g_destroys {};
ystl::Array<DodObject> g_objects {};

// the nodes to shoot the breakable from, found once for the graph the map has now
struct DodShootNodes {
  int graph_length { -1 };
  int count {};
  int nodes[12] {};
};
ystl::Array<DodShootNodes> g_shoot_nodes {};

template <typename T> T *FindDef (ystl::Array<T> &defs, edict_t *ent) {
  for (auto &def : defs) {
    if (def.ent == ent) {
      return &def;
    }
  }
  defs.push (T {});

  auto &def = defs[defs.size () - 1];
  def.ent = ent;

  return &def;
}

// 1 allies, 2 axis: the number the server uses for the teams
int SideOf (Team team) {
  return team == Team::Allies ? 1 : 2;
}

bool HasName (const ystl::Array<ystl::String> &names, const ystl::String &name) {
  for (const auto &known : names) {
    if (strcmp (known.chars (), name.chars ()) == 0) {
      return true;
    }
  }
  return false;
}

ystl::Array<DodSpot> g_spots {};
int g_spots_nodes = -1; // the number of the nodes of the graph the spots were bound to

// the place to stand in a sandbag zone and the node to come to it from; the spot stays without a node when there is no such place
void BindZone (DodSpot &spot) {
  const float radians = ystl::deg2rad (static_cast<float> (spot.yaw));
  const float heading_x = ystl::cosf (radians);
  const float heading_y = ystl::sinf (radians);

  // on the floor inside the box and a little round it (the server touches the box with the box of the player, 16 units round the center), with room for the standing
  // hull; not on top of the sandbags; the deepest places first (the bot stops short of the place by a few units), behind the sandbags (against the way the weapon faces)
  float best_cost = kInfiniteDistance;
  bool found = false;

  for (float x = spot.lo.x - 12.0f; x <= spot.hi.x + 12.0f; x += 8.0f) {
    for (float y = spot.lo.y - 12.0f; y <= spot.hi.y + 12.0f; y += 8.0f) {
      Trace::Result tr {};
      trace.Line ({ x, y, spot.hi.z + 40.0f }, { x, y, spot.lo.z - 40.0f }, TraceIgnore::Monsters, nullptr, &tr);

      if (tr.fraction >= 1.0f || tr.start_solid || tr.end_pos.z > spot.lo.z + 20.0f) {
        continue;
      }
      const ystl::Vector pos { x, y, tr.end_pos.z + 36.0f };

      trace.Hull (pos, pos, TraceIgnore::Monsters, human_hull, nullptr, &tr);

      if (tr.start_solid || tr.fraction < 1.0f) {
        continue;
      }
      const float depth = ystl::min (ystl::min (x - spot.lo.x, spot.hi.x - x), ystl::min (y - spot.lo.y, spot.hi.y - y));
      const float front = (x - spot.origin.x) * heading_x + (y - spot.origin.y) * heading_y;
      const float cost = -depth + (front > 8.0f ? 40.0f : 0.0f) + ystl::sqrtf ((x - spot.origin.x) * (x - spot.origin.x) + (y - spot.origin.y) * (y - spot.origin.y)) * 0.1f;

      if (cost < best_cost) {
        best_cost = cost;
        spot.stand = pos;

        found = true;
      }
    }
  }

  if (!found) {
    return;
  }

  // the nearest nodes by the flat distance, the walk of a standing player from the node to the place proves the way (a wall or the sandbags between them fail it)
  constexpr int kTries = 8;

  int candidates[kTries] {};
  float distances[kTries] {};
  int count = 0;

  for (int i = 0; i < graph.Length (); ++i) {
    if (!graph.Exists (i)) {
      continue;
    }
    const auto &at = graph[i].origin;

    if (ystl::abs (at.z - spot.stand.z) > 40.0f) {
      continue;
    }
    const float distance = at.distance2d (spot.stand);

    if (distance > 160.0f) {
      continue;
    }
    int place = count;

    while (place > 0 && distances[place - 1] > distance) {
      --place;
    }

    if (place >= kTries) {
      continue;
    }

    for (int k = ystl::min (count, kTries - 1); k > place; --k) {
      candidates[k] = candidates[k - 1];
      distances[k] = distances[k - 1];
    }
    candidates[place] = i;
    distances[place] = distance;

    if (count < kTries) {
      ++count;
    }
  }

  for (int k = 0; k < count; ++k) {
    if (distances[k] < 24.0f || graph.IsWalkable (graph[candidates[k]].origin, spot.stand)) {
      spot.node = candidates[k];
      spot.gap = distances[k];

      return;
    }
  }
}


// an ordinary class with no task of its own (the snipers and the launchers have their own): the riflemen and the assault fetch the objects
bool GuardClass (int playerclass) {
  const auto *entry = dod::FindClass (playerclass);

  return entry && (entry->role == DodClassRole::Rifle || entry->role == DodClassRole::Smg);
}

ystl::Vector g_spawns[2] {};
ystl::Array<DodFlank> g_flanks {};
bool g_flanks_ready = false;
int g_flank_notes[7] {};
int g_last_resorts = 0;
int g_waves[2] {};
ystl::Array<ystl::Vector> g_last_resort_places {};
int g_unducks = 0;
ystl::Array<ystl::Vector> g_unduck_places {};

struct DodSearchItem {
  float cost {};
  int node {};

  DodSearchItem () = default;
  DodSearchItem (float item_cost, int item_node) : cost (item_cost), node (item_node) {}

  bool operator< (const DodSearchItem &rhs) const {
    return cost < rhs.cost;
  }
};

// the cheapest way over the links of the graph, the cost of entering a node can be raised by the zone (the nodes the way avoids)
bool ShortestWay (int from, int to, const ystl::Array<float> *zone, ystl::Array<int> &way) {
  const int count = graph.Length ();

  ystl::Array<float> cost {};
  ystl::Array<int> prev {};

  for (int i = 0; i < count; ++i) {
    cost.push (kInfiniteDistance);
    prev.push (-1);
  }
  ystl::BinaryHeap<DodSearchItem> open {};

  cost[from] = 0.0f;
  open.emplace (0.0f, from);

  while (!open.empty ()) {
    const auto item = open.pop ();

    if (item.node == to) {
      break;
    }

    if (item.cost > cost[item.node]) {
      continue;
    }

    for (const auto &link : graph[item.node].links) {
      if (link.index < 0 || link.index >= count) {
        continue;
      }
      const float total = item.cost + static_cast<float> (link.distance) * (zone ? (*zone)[link.index] : 1.0f);

      if (total < cost[link.index]) {
        cost[link.index] = total;
        prev[link.index] = item.node;
        open.emplace (total, link.index);
      }
    }
  }

  if (from != to && prev[to] < 0) {
    return false;
  }
  ystl::Array<int> reversed {};

  for (int node = to; node >= 0; node = prev[node]) {
    reversed.push (node);

    if (node == from) {
      break;
    }
  }
  way.clear ();

  for (int i = reversed.size<int> () - 1; i >= 0; --i) {
    way.push (reversed[i]);
  }
  return true;
}

float WayLength (const ystl::Array<int> &way) {
  float length = 0.0f;

  for (size_t i = 1; i < way.size (); ++i) {
    length += graph[way[i - 1]].origin.distance (graph[way[i]].origin);
  }
  return length;
}

float Distance2d (const ystl::Vector &a, const ystl::Vector &b) {
  return ystl::sqrtf (ystl::sqrf (a.x - b.x) + ystl::sqrf (a.y - b.y));
}

// the flank route to a point: the shortest way from the spawn, then the same search with every node round that way costing four times
// as much, so the second way has to be another corridor (raising the links of the first way only moves it a row of nodes aside, the graph
// is as dense as a grid)
void MakeFlank (int side, int point, DodFlank &flank) {
  flank = {};

  if (g_spawns[side - 1].empty ()) {
    return;
  }
  const int from = graph.GetNearestNoBuckets (g_spawns[side - 1]);
  const int to = dod::PointNode (g_points[point]);

  if (!graph.Exists (from) || !graph.Exists (to)) {
    return;
  }
  ystl::Array<int> shortest {};
  ystl::Array<int> other {};

  if (!ShortestWay (from, to, nullptr, shortest) || shortest.size () < 8) {
    return;
  }
  constexpr float kRadius = 450.0f;

  // the ways taken so far: the shortest one, then every way round found; the next search costs four times as much round all of them, so
  // each way round is a corridor of its own (with one way round all the team went by one or two corridors and ran into the same guns)
  ystl::Array<int> taken {};
  ystl::Array<float> zone {};

  taken.extend (shortest);

  zone.resize (static_cast<size_t> (graph.Length ()));

  const float base = WayLength (shortest);

  for (int attempt = 0; attempt < DodFlank::kMaxWays + 2 && flank.count < DodFlank::kMaxWays; ++attempt) {
    for (int node = 0; node < graph.Length (); ++node) {
      float cost = 1.0f;

      for (const auto &onway : taken) {
        if (Distance2d (graph[node].origin, graph[onway].origin) < kRadius) {
          cost = 4.0f;
          break;
        }
      }
      zone[static_cast<size_t> (node)] = cost;
    }
    other.clear ();

    if (!ShortestWay (from, to, &zone, other) || other.empty ()) {
      return;
    }
    const float ratio = WayLength (other) / ystl::max (1.0f, base);

    float sum = 0.0f;
    float farthest = 0.0f;
    int via = -1;

    for (const auto &node : other) {
      float nearest = kInfiniteDistance;

      for (const auto &onway : taken) {
        nearest = ystl::min (nearest, Distance2d (graph[node].origin, graph[onway].origin));
      }
      sum += nearest;

      if (nearest > farthest) {
        farthest = nearest;
        via = node;
      }
    }
    const float spread = sum / static_cast<float> (other.size ());

    // the search keeps to the ways taken when nothing else is left: the next ones are no better
    if (spread < 60.0f) {
      return;
    }
    taken.extend (other);

    // a real way round: not much longer than the shortest one, and away from the ways taken, not a row of nodes aside
    if (ratio >= 1.05f && ratio <= 1.8f && spread >= 180.0f) {
      flank.via[flank.count] = via;
      flank.ratio[flank.count] = ratio;
      flank.spread[flank.count] = spread;
      ++flank.count;
    }
  }
}

} // namespace

void dod::OnObjectiveKeyValue (edict_t *ent, const KeyValueData *kvd) {
  if (!ent || !kvd || !kvd->szKeyName || !kvd->szValue) {
    return;
  }
  const ystl::StringRef classname = kvd->szClassName ? kvd->szClassName : ent->v.classname.chars ();
  const ystl::StringRef key = kvd->szKeyName;
  const ystl::StringRef value = kvd->szValue;

  if (classname == "dod_control_point") {
    auto *def = FindDef (g_pending_points, ent);

    if (key == "point_index") {
      def->index = atoi (kvd->szValue);
    }
    else if (key == "point_name") {
      def->name.assign (value);
    }
    else if (key == "master") {
      def->master.assign (value);
    }
    else if (key == "targetname") {
      def->target_name.assign (value);
    }
    else if (key == "point_allies_model") {
      def->model[0].assign (value);
    }
    else if (key == "point_axis_model") {
      def->model[1].assign (value);
    }
    else if (key == "point_default_owner") {
      def->default_owner = atoi (kvd->szValue);
    }
    else if (key == "point_allies_model_bodygroup") {
      def->body[0] = atoi (kvd->szValue);
    }
    else if (key == "point_axis_model_bodygroup") {
      def->body[1] = atoi (kvd->szValue);
    }
    // the key says the opposite of its name: a value above zero stops the side from taking the flag by the touch (CControlPoint::KeyValue sets m_bAlliesCantTouch),
    // the points with a capture area have it at 1, so only the area takes them
    else if (key == "point_can_allies_touch") {
      def->can_touch[0] = atoi (kvd->szValue) <= 0;
    }
    else if (key == "point_can_axis_touch") {
      def->can_touch[1] = atoi (kvd->szValue) <= 0;
    }
  }
  else if (classname == "dod_capture_area") {
    auto *def = FindDef (g_pending_areas, ent);

    if (key == "target") {
      def->target.assign (value);
    }
    else if (key == "master") {
      def->master.assign (value);
    }
    else if (key == "area_time_to_cap") {
      def->time = atoi (kvd->szValue);
    }
    else if (key == "area_allies_numcap") {
      def->need[0] = atoi (kvd->szValue);
    }
    else if (key == "area_axis_numcap") {
      def->need[1] = atoi (kvd->szValue);
    }
    else if (key == "area_allies_cancap") {
      def->can[0] = atoi (kvd->szValue) != 0;
    }
    else if (key == "area_axis_cancap") {
      def->can[1] = atoi (kvd->szValue) != 0;
    }
    else if (key == "area_object_group") {
      def->group.assign (value);
    }
  }
  else if (classname == "func_breakable") {
    if (key == "target" || key == "spawnflags" || key == "capobj_group") {
      auto *def = FindDef (g_pending_breaks, ent);

      if (key == "target") {
        def->target.assign (value);
      }
      else if (key == "capobj_group") {
        def->group.assign (value);
      }
      else {
        def->flags = atoi (kvd->szValue);
      }
    }
  }
  else if (classname == "dod_point_relay") {
    auto *def = FindDef (g_pending_relays, ent);

    if (key == "targetname") {
      def->name.assign (value);
    }
    else if (key == "target") {
      def->target.assign (value);
    }
    else if (key == "dod_relay_team") {
      def->side = atoi (kvd->szValue);
    }
  }
  else if (classname == "game_counter" || classname == "trigger_relay") {
    // a counter (the radar of dod_glider is given when its four panels are broken) and a relay pass the trigger on to their target
    if (key == "targetname" || key == "target") {
      auto *def = FindDef (g_pending_managers, ent);

      if (key == "targetname") {
        def->name.assign (value);
      }
      else {
        def->targets.push (ystl::String { value });
      }
    }
  }
  else if (classname == "multi_manager") {
    auto *def = FindDef (g_pending_managers, ent);

    if (key == "targetname") {
      def->name.assign (value);
    }
    else if (key != "classname" && key != "origin" && key != "spawnflags" && key != "wait" && key != "angles" && key != "model" && key != "master" && key != "style") {
      // the keys of a manager are the names of its targets (a name used twice gets "#1" after it), the values the delays
      const char *mark = strchr (kvd->szKeyName, '#');

      ystl::String name {};
      name.assign (kvd->szKeyName, mark ? static_cast<size_t> (mark - kvd->szKeyName) : strlen (kvd->szKeyName));

      def->targets.push (name);
    }
  }
  else if (classname == "dod_object") {
    auto *def = FindDef (g_pending_objects, ent);

    if (key == "object_group") {
      def->group.assign (value);
    }
    else if (key == "object_owner") {
      def->owner = atoi (kvd->szValue);
    }
    else if (key == "origin") {
      float x = 0.0f, y = 0.0f, z = 0.0f;

      if (sscanf (kvd->szValue, "%f %f %f", &x, &y, &z) == 3) {
        def->home = { x, y, z };
      }
    }
  }
  else if (classname == "dod_trigger_sandbag") {
    auto *def = FindDef (g_pending_sandbags, ent);

    if (key == "angles") {
      float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;

      if (sscanf (kvd->szValue, "%f %f %f", &pitch, &yaw, &roll) == 3) {
        def->yaw = yaw;
      }
    }
    else if (key == "sandbag_range") {
      def->range = atoi (kvd->szValue);
    }
  }
}

void dod::BuildObjectives () {
  g_points.clear ();
  g_flanks.clear ();
  g_flanks_ready = false;

  for (auto &note : g_flank_notes) {
    note = 0;
  }
  g_last_resorts = 0;
  g_waves[0] = g_waves[1] = 0;
  g_last_resort_places.clear ();
  g_unducks = 0;
  g_unduck_places.clear ();
  ResetNests ();
  ResetSpotValues ();

  LoadSpots ();
  LoadProps ();

  // the sandbag zones of the map join the spots of the annotation: a machine gun is set up on the sandbags standing inside one, facing the way of its yaw (the m_nYaw of
  // the server, the angle of the entity cut to the whole degrees and brought to -180..180)
  for (const auto &def : g_pending_sandbags) {
    if (game.IsNullEntity (def.ent)) {
      continue;
    }
    DodSpot spot {};

    spot.kind = DodSpotKind::Sandbag;
    spot.lo = def.ent->v.absmin;
    spot.hi = def.ent->v.absmax;
    spot.origin = (spot.lo + spot.hi) * 0.5f;
    spot.yaw = static_cast<int> (def.yaw);
    spot.range = def.range;

    if (spot.yaw > 180) {
      spot.yaw -= 360;
    }
    g_spots.push (spot);
  }
  g_pending_sandbags.clear ();

  // the middle of the spawns of each side
  for (int side = 1; side <= 2; ++side) {
    ystl::Vector sum {};
    int count = 0;

    game.SearchEntities ("classname", side == 1 ? "info_player_allies" : "info_player_axis", [&] (edict_t *ent) {
      sum = sum + ent->v.origin;
      ++count;

      return EntitySearchResult::Continue;
    });
    g_spawns[side - 1] = count > 0 ? sum * (1.0f / static_cast<float> (count)) : ystl::Vector {};
  }

  for (const auto &def : g_pending_points) {
    if (!game.IsNullEntity (def.ent)) {
      g_points.push (def);
    }
  }

  // the area names its point in target
  for (auto &point : g_points) {
    for (const auto &area : g_pending_areas) {
      if (game.IsNullEntity (area.ent) || area.target.empty () || strcmp (area.target.chars (), point.target_name.chars ()) != 0) {
        continue;
      }
      point.area = area.ent;
      point.area_time = area.time;
      point.area_master.assign (area.master.chars ());
      point.group.assign (area.group.chars ());

      for (int side = 0; side < 2; ++side) {
        point.area_need[side] = ystl::max (1, area.need[side]);
        point.area_can[side] = area.can[side];
      }
      break;
    }
  }
  g_pending_points.clear ();
  g_pending_areas.clear ();

  // the breakables that give a point: the breakable fires a relay (maybe through a multi_manager), the relay names the point
  g_destroys.clear ();

  for (const auto &brk : g_pending_breaks) {
    if (game.IsNullEntity (brk.ent) || brk.target.empty ()) {
      continue;
    }
    ystl::Array<ystl::String> names {};
    names.push (brk.target);

    for (int step = 0; step < 6; ++step) {
      for (const auto &manager : g_pending_managers) {
        if (manager.name.empty () || !HasName (names, manager.name)) {
          continue;
        }

        for (const auto &target : manager.targets) {
          if (!HasName (names, target)) {
            names.push (target);
          }
        }
      }
    }

    for (const auto &relay : g_pending_relays) {
      if (relay.name.empty () || relay.target.empty () || !HasName (names, relay.name)) {
        continue;
      }

      for (int p = 0; p < g_points.size<int> (); ++p) {
        if (g_points[p].target_name.empty () || strcmp (g_points[p].target_name.chars (), relay.target.chars ()) != 0) {
          continue;
        }
        DodDestroy destroy {};

        destroy.ent = brk.ent;
        destroy.point = p;
        destroy.side = relay.side;
        destroy.sonic = (brk.flags & 512) != 0;

        // the group of a charge that no object of the map carries is no group: the breakables of the tanks of dod_zalec name the group axisbomb, the map has
        // no object of it, and the tanks are blown by the rockets and the grenades of the allies (the bots waited for a carrier that never came)
        bool carried = false;

        for (const auto &object : g_pending_objects) {
          if (!game.IsNullEntity (object.ent) && !brk.group.empty () && strcmp (object.group.chars (), brk.group.chars ()) == 0) {
            carried = true;
            break;
          }
        }

        if (carried) {
          destroy.group.assign (brk.group.chars ());
        }

        // a breakable blown by a charge is the area of the group of the charge: the carrier of the side that gets the point touches it, the
        // others fetch the charges, the whole carrying of the objects works for it
        if (!destroy.group.empty ()) {
          auto &point = g_points[p];

          point.group.assign (destroy.group.chars ());

          // the charges are set one after another at the breakables of the group that touch each other (the bridge of dod_escape is blown
          // half first and can still be walked, the rebar under it is blown second and gives the point): the biggest one that stands is
          // the area, the next one when it is broken
          auto volume = [] (edict_t *ent) {
            const auto size = ent->v.absmax - ent->v.absmin;
            return size.x * size.y * size.z;
          };
          auto add_area = [&] (edict_t *ent) {
            for (int k = 0; k < point.charge_count; ++k) {
              if (point.charge_areas[k] == ent) {
                return;
              }
            }

            if (point.charge_count >= 4) {
              return;
            }
            int at = point.charge_count++;

            for (; at > 0 && volume (point.charge_areas[at - 1]) < volume (ent); --at) {
              point.charge_areas[at] = point.charge_areas[at - 1];
            }
            point.charge_areas[at] = ent;
          };
          add_area (brk.ent);

          for (const auto &other : g_pending_breaks) {
            if (game.IsNullEntity (other.ent) || other.ent == brk.ent || strcmp (other.group.chars (), destroy.group.chars ()) != 0) {
              continue;
            }
            const auto &a1 = brk.ent->v.absmin;
            const auto &b1 = brk.ent->v.absmax;
            const auto &a2 = other.ent->v.absmin;
            const auto &b2 = other.ent->v.absmax;

            const bool touching = a1.x <= b2.x + 32.0f && a2.x <= b1.x + 32.0f && a1.y <= b2.y + 32.0f && a2.y <= b1.y + 32.0f && a1.z <= b2.z + 32.0f &&
                                  a2.z <= b1.z + 32.0f;

            if (touching) {
              add_area (other.ent);
            }
          }
          point.area = point.charge_areas[0];
          point.area_time = 1;

          for (int k = 0; k < 2; ++k) {
            point.area_need[k] = 1;
            point.area_can[k] = k + 1 == destroy.side;
          }
        }
        destroy.next = g_points[p].destroy;

        g_points[p].destroy = g_destroys.size<int> ();
        g_destroys.push (destroy);
      }
    }
  }

  // a breakable of the group of a point that lies in its area and gives no point is the gate of the area: the charge blows it first, the area is behind it
  // (the wall of the bunker of dod_glider opens the door the allies go in by; the carriers went to the shut door and stood there)
  for (auto &point : g_points) {
    point.gate = nullptr;
    point.capture_area = nullptr;
    point.gate_group.clear ();

    if (point.destroy >= 0 || game.IsNullEntity (point.area)) {
      continue;
    }

    for (const auto &brk : g_pending_breaks) {
      if (game.IsNullEntity (brk.ent) || brk.group.empty () || IsObjectiveBreakable (brk.ent)) {
        continue;
      }

      // an area taken by standing in it has no group of its own, the gate gives it the group of its charge (the bunker of dod_glider is taken by
      // standing in it, its door opens for the allies only after the wall is blown with a satchel)
      if (point.group.empty ()) {
        bool carried = false;

        for (const auto &object : g_pending_objects) {
          if (!game.IsNullEntity (object.ent) && strcmp (object.group.chars (), brk.group.chars ()) == 0) {
            carried = true;
            break;
          }
        }

        if (!carried) {
          continue;
        }
      }
      else if (strcmp (brk.group.chars (), point.group.chars ()) != 0) {
        continue;
      }
      const auto &a1 = brk.ent->v.absmin;
      const auto &b1 = brk.ent->v.absmax;
      const auto &a2 = point.area->v.absmin;
      const auto &b2 = point.area->v.absmax;

      if (a1.x <= b2.x + 32.0f && a2.x <= b1.x + 32.0f && a1.y <= b2.y + 32.0f && a2.y <= b1.y + 32.0f && a1.z <= b2.z + 32.0f && a2.z <= b1.z + 32.0f) {
        point.gate = brk.ent;

        if (point.group.empty ()) {
          point.gate_group.assign (brk.group.chars ());
          point.group.assign (brk.group.chars ());
        }
        point.capture_area = point.area;
        point.area = brk.ent;
        break;
      }
    }
  }

  // the objects with a group are carried to the areas of the group
  g_objects.clear ();

  for (const auto &def : g_pending_objects) {
    if (game.IsNullEntity (def.ent) || def.group.empty ()) {
      continue;
    }
    DodObject object {};

    object.ent = def.ent;
    object.group.assign (def.group.chars ());
    object.owner = def.owner;
    object.home = def.home;

    g_objects.push (object);
  }

  for (int i = 0; i < kMaxObjects; ++i) {
    g_object_carried[i] = false;
    g_object_carrier[i] = 0;
  }
  g_objects_time = 0.0f;

  g_stuck.clear ();
  g_stuck_total = 0;

  g_turns.clear ();
  g_turn_total = 0;
  g_trip_total = 0;

  for (auto &count : g_zone_counts) {
    count = 0;
  }

  // the stands learned for the planner are read again for the map that starts
  g_learned.clear ();
  g_learned_from.clear ();
  g_learned_graph = -1;

  g_pending_breaks.clear ();
  g_pending_relays.clear ();
  g_pending_managers.clear ();
  g_pending_objects.clear ();

  g_shoot_nodes.clear ();

  for (size_t i = 0; i < g_destroys.size (); ++i) {
    g_shoot_nodes.push (DodShootNodes {});
  }

  // a point the keys did not reach is still a point to go for (the owner is not known without its models), the names are in the entvars
  game.SearchEntities ("classname", "dod_control_point", [] (edict_t *ent) {
    for (const auto &point : g_points) {
      if (point.ent == ent) {
        return EntitySearchResult::Continue;
      }
    }
    DodPoint point {};

    point.ent = ent;
    point.target_name.assign (ystl::StringRef (ent->v.targetname.chars ()));
    g_points.push (point);

    return EntitySearchResult::Continue;
  });

  for (auto &point : g_points) {
    // a point with no name has no area (an empty name matched an area with no target)
    if (!game.IsNullEntity (point.area) || point.target_name.empty ()) {
      continue;
    }
    game.SearchEntities ("classname", "dod_capture_area", [&point] (edict_t *ent) {
      if (strcmp (ent->v.target.chars (), point.target_name.chars ()) != 0) {
        return EntitySearchResult::Continue;
      }
      point.area = ent;

      return EntitySearchResult::Break;
    });
  }
}

const ystl::Array<DodPoint> &dod::Points () {
  return g_points;
}

bool dod::HoldsMorePoints (Team team) {
  const int side = SideOf (team);
  int own = 0, enemy = 0;

  for (const auto &point : Points ()) {
    const int owner = PointOwner (point);

    if (owner == side) {
      ++own;
    }
    else if (owner != 0) {
      ++enemy;
    }
  }
  return own > enemy;
}

bool dod::PointHeld (const DodPoint &point, int side) {
  if (PointOwner (point) != side) {
    return false;
  }

  // the area the side brings the objects of the enemy to is the side's own from the start (the area of the documents of dod_jagd is in the
  // house of the British): it is a point to take as long as an object of its group is left to bring
  // only the area that is the side's own by default; a point the side took with an object is taken (the tnt of dod_charlie never runs out, the allies
  // carried it on to the gun and the tent they had blown and did not go to the last two points)
  if (!point.group.empty () && point.destroy < 0 && point.default_owner == side && PointCanCapture (point, side)) {
    for (const auto &item : g_objects) {
      if (item.owner != side && strcmp (item.group.chars (), point.group.chars ()) == 0) {
        return false;
      }
    }
  }
  return true;
}

int dod::PointOwner (const DodPoint &point) {
  if (game.IsNullEntity (point.ent)) {
    return 0;
  }
  // a point a breakable gives away has no model to tell the owner (all the models are the same empty one): it is its default owner's until the breakable is broken
  // the server tells it then (a charge in the area of the radar of dod_glider gives the point while the panels stand)
  if (point.destroy >= 0 && point.destroy < g_destroys.size<int> ()) {
    if (point.told_owner == 1 || point.told_owner == 2) {
      return point.told_owner;
    }
    return PointDestroyTarget (point) >= 0 ? point.default_owner : g_destroys[point.destroy].side;
  }
  // the flag has one model and one body for both owners (the empty model of the documents of dod_jagd): only the server tells the owner
  // and the same model with the bodies told apart is no help either when the model has no bodies (the null model of the supply room of dod_glider
  // stays at body 0 whoever owns it, the allies took the room and stood in it to the end of the round)
  if ((point.told_owner == 1 || point.told_owner == 2 || point.told_owner == 0) && strcmp (point.model[0].chars (), point.model[1].chars ()) == 0 &&
      (point.body[0] == point.body[1] || strstr (point.model[0].chars (), "null") != nullptr)) {
    return point.told_owner;
  }
  const ystl::StringRef model = point.ent->v.model.chars ();
  const int body = point.ent->v.body;

  // the flag shows the owner by its model and by the bodygroup of it (the server sets both)
  for (int side = 0; side < 2; ++side) {
    if (!point.model[side].empty () && model == point.model[side].chars () && body == point.body[side]) {
      return side + 1;
    }
  }

  // the models of the owners differ: the model alone tells the owner, whatever the body is
  if (strcmp (point.model[0].chars (), point.model[1].chars ()) != 0) {
    if (!point.model[0].empty () && model == point.model[0].chars ()) {
      return 1;
    }
    else if (!point.model[1].empty () && model == point.model[1].chars ()) {
      return 2;
    }
  }
  return 0;
}

void dod::TellPointOwner (int entity, int index, int owner) {
  for (auto &point : g_points) {
    if (game.IsNullEntity (point.ent)) {
      continue;
    }

    if (entity > 0 ? game.IndexOfEntity (point.ent) == entity : (point.told_index >= 0 ? point.told_index == index : point.index == index)) {
      if (entity > 0) {
        point.told_index = index;
      }

      // the matches of the tests tell every change of an owner (a capture between two reports is lost in them, the round resets it)
      if (point.told_owner >= 0 && point.told_owner != owner && cv_dod_report_interval.As<float> () > 0.0f) {
        ctrl.Msg ("Objective: %s goes to %s at %.0f s.", point.name.chars (), owner == 1 ? "allies" : (owner == 2 ? "axis" : "nobody"), game.Time ());
      }
      point.told_owner = owner;
      return;
    }
  }
}

bool dod::MasterOn (const ystl::String &master) {
  if (master.empty ()) {
    return true;
  }
  const bool inverted = master.chars ()[0] == '~';
  const char *name = inverted ? master.chars () + 1 : master.chars ();

  int found = -1;

  game.SearchEntities ("targetname", name, [&found] (edict_t *ent) {
    if (strcmp (ent->v.classname.chars (), "func_wall_toggle") == 0) {
      found = ent->v.solid != SOLID_NOT ? 1 : 0;
      return EntitySearchResult::Break;
    }
    return EntitySearchResult::Continue;
  });

  if (found < 0) {
    return true;
  }
  return inverted ? found == 0 : found == 1;
}

bool dod::PointActive (const DodPoint &point) {
  return MasterOn (point.master) && MasterOn (point.area_master);
}

bool dod::PointByHand (const DodPoint &point, int side) {
  return point.destroy >= 0 && point.destroy < g_destroys.size<int> () && g_destroys[point.destroy].group.empty () && !point.group.empty () &&
         !game.IsNullEntity (point.area) && point.area_can[side - 1];
}

bool dod::PointCanCapture (const DodPoint &point, int side) {
  // the flag of a point a breakable gives away has no size to touch; a breakable blown by a charge is touched by the carrier
  if (point.destroy >= 0) {
    return point.destroy < g_destroys.size<int> () && (!g_destroys[point.destroy].group.empty () || PointByHand (point, side)) && point.area_can[side - 1];
  }
  // the area takes the point when the side may capture in it, the touch of the flag when the point lets the side touch it (either of them, the server runs both)
  return (!game.IsNullEntity (point.area) && point.area_can[side - 1]) || point.can_touch[side - 1];
}

const ystl::Array<DodDestroy> &dod::Destroys () {
  return g_destroys;
}

const ystl::Array<DodObject> &dod::Objects () {
  return g_objects;
}

bool dod::DestroyAlive (const DodDestroy &destroy) {
  // a broken breakable is not solid and not drawn until the round starts again
  return !game.IsNullEntity (destroy.ent) && destroy.ent->v.solid != SOLID_NOT;
}

ystl::Vector dod::DestroyCenter (const DodDestroy &destroy) {
  return (destroy.ent->v.absmin + destroy.ent->v.absmax) * 0.5f;
}

bool dod::GateStands (const DodPoint &point) {
  return !game.IsNullEntity (point.gate) && !point.gate->free && point.gate->v.solid != SOLID_NOT;
}

bool dod::PointLocked (const DodPoint &point) {
  return point.destroy >= 0 && point.destroy < g_destroys.size<int> () && PointDestroyTarget (point) < 0;
}

bool dod::IsObjectiveBreakable (edict_t *ent) {
  for (const auto &destroy : g_destroys) {
    if (destroy.ent == ent) {
      return true;
    }
  }
  return false;
}

int dod::PointDestroyTarget (const DodPoint &point) {
  for (int k = point.destroy, guard = 0; k >= 0 && k < g_destroys.size<int> () && guard < 32; k = g_destroys[k].next, ++guard) {
    if (DestroyAlive (g_destroys[k])) {
      return k;
    }
  }
  return -1;
}

int dod::ObjectOf (const DodPoint &point) {
  if (point.group.empty ()) {
    return -1;
  }

  for (int i = 0; i < g_objects.size<int> (); ++i) {
    if (strcmp (g_objects[i].group.chars (), point.group.chars ()) == 0) {
      return i;
    }
  }
  return -1;
}

bool dod::ObjectCarried (const DodObject &object) {
  // the object is not drawn while a player carries it
  return !game.IsNullEntity (object.ent) && (object.ent->v.effects & EF_NODRAW) != 0;
}

void dod::NoteTrip () {
  ++g_trip_total;
}

void dod::NoteTurn (ystl::StringRef kind, const ystl::Vector &at, ystl::StringRef who) {
  constexpr int kKeep = 64;

  ++g_turn_total;

  for (auto &item : g_turns) {
    if (strcmp (item.kind.chars (), kind.chars ()) == 0) {
      ++item.count;
      item.time = game.Time ();
      item.at = at;
      item.who.assign (who);

      return;
    }
  }

  if (g_turns.size<int> () >= kKeep) {
    return;
  }
  DodTurn turn {};

  turn.kind.assign (kind);
  turn.count = 1;
  turn.time = game.Time ();
  turn.at = at;
  turn.who.assign (who);

  g_turns.push (ystl::move (turn));
}

const ystl::Array<DodTurn> &dod::Turns () {
  return g_turns;
}

int dod::TurnTotal () {
  return g_turn_total;
}

int dod::TripTotal () {
  return g_trip_total;
}

void dod::NoteStuck (int from, int to, const ystl::Vector &at, int goal, const char *state) {
  constexpr int kKeep = 400;

  ++g_stuck_total;

  // the planner learns the link (a stand on no link, or on a node, is not a link)
  if (from >= 0 && to >= 0 && from != to) {
    LoadStandsOnce ();
    AddLearned (from, to, 1);
  }

  for (auto &item : g_stuck) {
    if (item.from == from && item.to == to) {
      ++item.count;
      item.goal = goal;
      item.time = game.Time ();
      item.at = at;
      ystl::strings.copy (item.state, state, sizeof (item.state));

      return;
    }
  }
  DodStuckLink link {};

  link.from = from;
  link.to = to;
  link.count = 1;
  link.goal = goal;
  link.time = game.Time ();
  link.at = at;
  ystl::strings.copy (link.state, state, sizeof (link.state));

  if (g_stuck.size<int> () < kKeep) {
    g_stuck.push (link);

    return;
  }

  // the table is full: the place with the fewest stands gives way
  int weakest = 0;

  for (int i = 1; i < g_stuck.size<int> (); ++i) {
    if (g_stuck[i].count < g_stuck[weakest].count) {
      weakest = i;
    }
  }
  g_stuck[weakest] = link;
}

const ystl::Array<DodStuckLink> &dod::StuckLinks () {
  return g_stuck;
}

int dod::StuckTotal () {
  return g_stuck_total;
}

float dod::StandPenalty (int from, int to) {
  LoadStandsOnce ();

  if (from < 0 || static_cast<size_t> (from) >= g_learned_from.size () || !g_learned_from[from]) {
    return 0.0f;
  }

  for (const auto &item : g_learned) {
    if (item.from == from && item.to == to) {
      return static_cast<float> (ystl::min (item.count, kStandMax)) * kStandUnits;
    }
  }
  return 0.0f;
}

void dod::SaveStands () {
  // the table is bound to the graph it was made for: nothing is written for a table that was not read for the graph of now or has nothing in it
  if (g_learned.empty () || g_learned_graph != graph.Length ()) {
    return;
  }
  ystl::File file {};

  file.open (StandsPath (), "wt");

  if (!file) {
    return;
  }

  for (const auto &item : g_learned) {
    if (!graph.Exists (item.from) || !graph.Exists (item.to)) {
      continue;
    }
    const auto &a = graph[item.from].origin;
    const auto &b = graph[item.to].origin;

    file.puts ("%.0f %.0f %.0f %.0f %.0f %.0f %d\n", a.x, a.y, a.z, b.x, b.y, b.z, item.count);
  }
  file.flush ();
}

bool dod::ObjectDropped (const DodObject &object) {
  if (game.IsNullEntity (object.ent) || ObjectCarried (object) || object.home.empty ()) {
    return false;
  }
  const auto &origin = object.ent->v.origin;

  // the map gives the height before the object falls to the floor, so a floor under the place is not a drop
  return Distance2d (origin, object.home) > 48.0f || ystl::abs (origin.z - object.home.z) > 120.0f;
}

void dod::UpdateChargeAreas () {
  for (auto &point : g_points) {
    if (!game.IsNullEntity (point.capture_area)) {
      point.area = dod::GateStands (point) ? point.gate : point.capture_area;

      if (!point.gate_group.empty ()) {
        point.group.assign (dod::GateStands (point) ? point.gate_group.chars () : "");
      }
      continue;
    }
    for (int k = 0; k < point.charge_count; ++k) {
      auto *ent = point.charge_areas[k];

      if (!game.IsNullEntity (ent) && !ent->free && ent->v.solid != SOLID_NOT) {
        point.area = ent;
        break;
      }
    }
  }
}

void dod::UpdateObjects () {
  const float now = game.Time ();

  if (now < g_objects_time) {
    return;
  }
  g_objects_time = now + 0.1f;

  // the area of a point blown by charges moves to the next breakable when one is blown
  UpdateChargeAreas ();

  for (int k = 0; k < ystl::min (g_objects.size<int> (), kMaxObjects); ++k) {
    const auto &object = g_objects[k];
    const bool carried = ObjectCarried (object);

    // the object has just stopped being drawn: a player has touched it, the closest living one of the side that takes it
    if (carried && !g_object_carried[k]) {
      float best = ystl::sqrf (200.0f);

      g_object_carrier[k] = 0;

      for (const auto &client : clients) {
        if (!client.IsUsed () || !game.IsAliveEntity (client.ent) || SideOf (client.team) == object.owner) {
          continue;
        }
        const float distance = client.ent->v.origin.distance_sq (object.ent->v.origin);

        if (distance < best) {
          best = distance;
          g_object_carrier[k] = game.IndexOfEntity (client.ent);
        }
      }
    }
    else if (!carried) {
      g_object_carrier[k] = 0;
    }
    g_object_carried[k] = carried;
  }
}

int dod::ObjectCarrier (int object) {
  return object >= 0 && object < kMaxObjects ? g_object_carrier[object] : 0;
}

void dod::ForgetCarrier (int object) {
  if (object >= 0 && object < kMaxObjects) {
    g_object_carrier[object] = 0;
  }
}

bool dod::NeedsLaunchers (int side) {
  for (const auto &destroy : g_destroys) {
    // (a breakable blown by a charge needs no launcher)
    if (destroy.side == side && destroy.group.empty () && DestroyAlive (destroy)) {
      return true;
    }
  }
  return false;
}

bool dod::HitsDestroy (const DodDestroy &destroy, edict_t *hit) {
  if (game.IsNullEntity (hit)) {
    return false;
  }

  if (hit == destroy.ent) {
    return true;
  }

  for (const auto &other : g_destroys) {
    if (other.ent == hit && other.point == destroy.point && other.side == destroy.side && DestroyAlive (other)) {
      return true;
    }
  }

  // a breakable that fills the same place (a tank of dod_zalec has a second breakable round the one that gives the point, it only fires the smoke): the
  // rocket that hits it blows up against the target, the blast breaks it
  if (strcmp (hit->v.classname.chars (), "func_breakable") != 0 || hit->v.solid == SOLID_NOT) {
    return false;
  }
  const auto &a1 = destroy.ent->v.absmin;
  const auto &a2 = destroy.ent->v.absmax;
  const auto &b1 = hit->v.absmin;
  const auto &b2 = hit->v.absmax;

  const float x = ystl::min (a2.x, b2.x) - ystl::max (a1.x, b1.x);
  const float y = ystl::min (a2.y, b2.y) - ystl::max (a1.y, b1.y);
  const float z = ystl::min (a2.z, b2.z) - ystl::max (a1.z, b1.z);

  if (x <= 0.0f || y <= 0.0f || z <= 0.0f) {
    return false;
  }
  const auto size = a2 - a1;
  return x * y * z >= size.x * size.y * size.z * 0.8f;
}

int dod::DestroyCandidates (int destroy, int *nodes, int capacity) {
  if (destroy < 0 || destroy >= g_destroys.size<int> () || destroy >= g_shoot_nodes.size<int> ()) {
    return 0;
  }
  const auto &target = g_destroys[destroy];
  auto &cache = g_shoot_nodes[destroy];

  // found once for the graph the map has now, while the breakable stands (the sight of it is traced)
  if (cache.graph_length != graph.Length () && DestroyAlive (target)) {
    cache.graph_length = graph.Length ();
    cache.count = 0;

    const auto center = DestroyCenter (target);
    float costs[12] {};

    // a big breakable (the bridge of dod_escape lies under the road, its center is hidden by the banks) is hit at its top too, and from nearer
    const auto &mins = target.ent->v.absmin;
    const auto &maxs = target.ent->v.absmax;
    const bool big = maxs.x - mins.x > 200.0f || maxs.y - mins.y > 200.0f;
    const ystl::Vector top { center.x, center.y, maxs.z - 2.0f };
    const float nearest = big ? 160.0f : 270.0f;

    for (int i = 0; i < graph.Length (); ++i) {
      const auto &origin = graph[i].origin;
      const float distance = origin.distance (center);

      if (distance < nearest || distance > 800.0f) {
        continue;
      }
      const ystl::Vector eye = origin + ystl::Vector (0.0f, 0.0f, 17.0f);

      Trace::Result tr {};
      trace.Line (eye, center, TraceIgnore::Monsters, nullptr, &tr);

      if (!HitsDestroy (target, tr.hit) && big) {
        trace.Line (eye, top, TraceIgnore::Monsters, nullptr, &tr);
      }

      if (!HitsDestroy (target, tr.hit)) {
        continue;
      }
      float cost = ystl::abs (distance - 450.0f);

      // the places of the annotation where the launchers stood
      for (const auto &spot : Spots ()) {
        if (spot.kind == DodSpotKind::Bazooka && (spot.side == 0 || spot.side == target.side) && Distance2d (spot.origin, origin) < 100.0f) {
          cost -= 150.0f;
          break;
        }
      }
      int at = cache.count;

      while (at > 0 && costs[at - 1] > cost) {
        --at;
      }

      if (at >= 12) {
        continue;
      }

      for (int k = ystl::min (cache.count, 11); k > at; --k) {
        cache.nodes[k] = cache.nodes[k - 1];
        costs[k] = costs[k - 1];
      }
      cache.nodes[at] = i;
      costs[at] = cost;

      if (cache.count < 12) {
        ++cache.count;
      }
    }
  }
  const int count = ystl::min (cache.count, capacity);

  for (int i = 0; i < count; ++i) {
    nodes[i] = cache.nodes[i];
  }
  return count;
}

ystl::Vector dod::PointCenter (const DodPoint &point) {
  if (!game.IsNullEntity (point.area)) {
    return (point.area->v.absmin + point.area->v.absmax) * 0.5f;
  }
  return point.ent->v.origin;
}

bool dod::InPointArea (const DodPoint &point, const ystl::Vector &position) {
  if (game.IsNullEntity (point.area)) {
    return false;
  }
  const auto &lo = point.area->v.absmin;
  const auto &hi = point.area->v.absmax;

  // the server touches the area with the box of the player, 16 units around the origin and 36 up and down
  return position.x >= lo.x - 12.0f && position.x <= hi.x + 12.0f && position.y >= lo.y - 12.0f && position.y <= hi.y + 12.0f &&
    position.z >= lo.z - 36.0f && position.z <= hi.z + 36.0f;
}

int dod::NodesInArea (const DodPoint &point) {
  int count = 0;

  for (int i = 0; i < graph.Length (); ++i) {
    if (InPointArea (point, graph[i].origin)) {
      ++count;
    }
  }
  return count;
}

void dod::LoadSpots () {
  g_spots.clear ();
  g_spots_nodes = -1;

  ystl::MemFile file {};
  const auto config_dir = ystl::strings.join_path (bstor.GetRunningPathVfs (), folders.config);

  if (!file.open (ystl::strings.join_path (config_dir, "ann", ystl::strings.format ("%s.ann", game.GetMapName ())))) {
    return;
  }
  ystl::String text {};

  text.assign (file.view ());
  file.close ();

  static constexpr struct {
    const char *name;
    DodSpotKind kind;
  } kKinds[] = { { "sniper", DodSpotKind::Sniper }, { "guard", DodSpotKind::Guard }, { "prone", DodSpotKind::Prone }, { "crouch", DodSpotKind::Crouch },
    { "break", DodSpotKind::Break }, { "bazooka", DodSpotKind::Bazooka }, { "object", DodSpotKind::Object }, { "objcap", DodSpotKind::ObjCap },
    { "cap_area", DodSpotKind::CapArea }, { "flag", DodSpotKind::Flag }, { "button", DodSpotKind::Button }, { "walk", DodSpotKind::Walk }, { "aim", DodSpotKind::Aim } };

  const char *at = text.chars ();

  while (*at) {
    const char *end = strchr (at, '\n');
    const size_t length = end ? static_cast<size_t> (end - at) : strlen (at);

    char line[160] {};
    memcpy (line, at, ystl::min (length, sizeof (line) - 1));
    at += length + (end ? 1 : 0);

    char kind[16] {};
    char team[16] {};
    float x = 0.0f, y = 0.0f, z = 0.0f;

    if (sscanf (line, "spot %15s %15s %f %f %f", kind, team, &x, &y, &z) != 5) {
      continue;
    }

    for (const auto &entry : kKinds) {
      if (strcmp (kind, entry.name) != 0) {
        continue;
      }
      DodSpot spot {};

      spot.kind = entry.kind;
      spot.side = strcmp (team, "allies") == 0 ? 1 : (strcmp (team, "axis") == 0 ? 2 : 0);
      spot.origin = ystl::Vector (x, y, z);
      g_spots.push (spot);

      break;
    }
  }
}

const ystl::Array<DodSpot> &dod::RawSpots () {
  return g_spots;
}

const ystl::Array<DodSpot> &dod::Spots () {
  // the graph is loaded after the level starts, so the spots are bound to its nodes when the first bot asks, and again when the graph
  // changes (the analysis of the map makes a new one)
  if (graph.Length () > 0 && g_spots_nodes != graph.Length ()) {
    for (auto &spot : g_spots) {
      spot.node = -1;
      spot.gap = 0.0f;

      // a sandbag zone: the place to stand is found with traces (the middle of the box is inside the sandbags), and the node the bot comes to is the nearest one from
      // which a standing player walks to that place (the box is thin, 30-40 units, and the nodes are further apart, so there is often none inside it)
      if (spot.kind == DodSpotKind::Sandbag) {
        BindZone (spot);

        continue;
      }
      const int node = graph.GetNearestNoBuckets (spot.origin);

      if (!graph.Exists (node)) {
        continue;
      }
      const float gap = spot.origin.distance (graph[node].origin);

      if (gap <= 96.0f && ystl::abs (spot.origin.z - graph[node].origin.z) <= 64.0f) {
        spot.node = node;
        spot.gap = gap;
      }
    }
    g_spots_nodes = graph.Length ();
  }
  return g_spots;
}

void dod::NoteZone (DodZoneEvent event) {
  ++g_zone_counts[static_cast<int> (event)];
}

int dod::ZoneCount (DodZoneEvent event) {
  return g_zone_counts[static_cast<int> (event)];
}

bool dod::InSandbagBox (const DodSpot &zone, const ystl::Vector &origin) {
  // the box of the player (16 units round the center, 36 up and down) touches the box of the trigger
  return origin.x >= zone.lo.x - 16.0f && origin.x <= zone.hi.x + 16.0f && origin.y >= zone.lo.y - 16.0f && origin.y <= zone.hi.y + 16.0f &&
         origin.z >= zone.lo.z - 36.0f && origin.z <= zone.hi.z + 36.0f;
}

const DodSpot *dod::SandbagAt (const ystl::Vector &origin) {
  for (const auto &spot : g_spots) {
    if (spot.kind == DodSpotKind::Sandbag && InSandbagBox (spot, origin)) {
      return &spot;
    }
  }
  return nullptr;
}

bool dod::GuardSpotAt (int node, int side) {
  if (node < 0) {
    return false;
  }

  for (const auto &spot : g_spots) {
    if (spot.kind == DodSpotKind::Guard && spot.node == node && (spot.side == 0 || spot.side == side)) {
      return true;
    }
  }
  return false;
}

const ystl::Vector &dod::SpawnCenter (int side) {
  return g_spawns[side - 1];
}

void dod::NoteFlank (int what) {
  if (what >= 0 && what < 7) {
    ++g_flank_notes[what];
  }
}

void dod::NoteLastResort (const ystl::Vector &where) {
  if (g_last_resort_places.size () < 32) {
    g_last_resort_places.push (where);
  }
  ++g_last_resorts;
}

const ystl::Array<ystl::Vector> &dod::LastResortPlaces () {
  return g_last_resort_places;
}

void dod::NoteWave (bool gathered) {
  ++g_waves[gathered ? 0 : 1];
}

const int *dod::Waves () {
  return g_waves;
}

int dod::LastResorts () {
  return g_last_resorts;
}

void dod::NoteUnduck (const ystl::Vector &where) {
  if (g_unduck_places.size () < 32) {
    g_unduck_places.push (where);
  }
  ++g_unducks;
}

int dod::Unducks () {
  return g_unducks;
}

const ystl::Array<ystl::Vector> &dod::UnduckPlaces () {
  return g_unduck_places;
}

const int *dod::FlankNotes () {
  return g_flank_notes;
}

const DodFlank *dod::Flank (int side, int point) {
  // the graph is loaded after the points are built, so the routes are made when the first bot asks
  if (!g_flanks_ready) {
    if (graph.Length () < 1) {
      return nullptr;
    }
    g_flanks.clear ();

    for (int s = 1; s <= 2; ++s) {
      for (int p = 0; p < g_points.size<int> (); ++p) {
        DodFlank flank {};

        MakeFlank (s, p, flank);
        g_flanks.push (flank);
      }
    }
    g_flanks_ready = true;
  }
  const size_t at = static_cast<size_t> ((side - 1) * g_points.size<int> () + point);

  return at < g_flanks.size () && g_flanks[at].count > 0 ? &g_flanks[at] : nullptr;
}

int dod::PointCandidates (const DodPoint &point, int *nodes, int capacity) {
  const auto center = PointCenter (point);

  float distances[16] {};
  int count = 0;

  auto add = [&] (int node, float distance) {
    for (int k = 0; k < count; ++k) {
      if (nodes[k] == node) {
        return;
      }
    }
    int at = count;

    while (at > 0 && distances[at - 1] > distance) {
      --at;
    }

    if (at >= capacity) {
      return;
    }

    for (int k = ystl::min (count, capacity - 1); k > at; --k) {
      nodes[k] = nodes[k - 1];
      distances[k] = distances[k - 1];
    }
    nodes[at] = node;
    distances[at] = distance;

    if (count < capacity) {
      ++count;
    }
  };

  // a node every link of which goes through a wall that stands now (the gates): the bot has no way to it yet; the plane in the middle of the area of
  // dod_flugplatz is a wall toggle the game takes away when the plane is shot down, and the closest nodes to the center were all under it (no bot went for the point)
  auto shut = [] (int node) {
    int links = 0, closed = 0;

    for (const auto &link : graph[node].links) {
      if (!graph.Exists (link.index)) {
        continue;
      }
      ++links;
      closed += gates.IsLinkClosed (node, link.index) || gates.IsLinkClosed (link.index, node);
    }
    return links > 0 && closed == links;
  };

  // the gate of the area stands: the charge is planted at the gate, so the nodes by its brush come first, out of the capture area behind it (the flag of the
  // bunker of dod_glider is by its door, the door opens for the allies only after the wall is blown; the carriers went to the shut door and stood there)
  if (GateStands (point) && point.area == point.gate) {
    const auto &lo = point.gate->v.absmin;
    const auto &hi = point.gate->v.absmax;

    for (int i = 0; i < graph.Length (); ++i) {
      const auto &at = graph[i].origin;

      if (!game.IsNullEntity (point.capture_area) && at.x >= point.capture_area->v.absmin.x && at.x <= point.capture_area->v.absmax.x &&
          at.y >= point.capture_area->v.absmin.y && at.y <= point.capture_area->v.absmax.y && at.z >= point.capture_area->v.absmin.z - 36.0f &&
          at.z <= point.capture_area->v.absmax.z) {
        continue;
      }
      const ystl::Vector closest { ystl::clamp (at.x, lo.x, hi.x), ystl::clamp (at.y, lo.y, hi.y), ystl::clamp (at.z, lo.z, hi.z) };
      const float distance = closest.distance_sq (at);

      if (distance < ystl::sqrf (160.0f) && !shut (i)) {
        add (i, distance);
      }
    }

    if (count > 0) {
      return count;
    }
  }

  // the nodes inside the capture area (the shut ones after the open ones)
  for (int i = 0; i < graph.Length (); ++i) {
    if (InPointArea (point, graph[i].origin)) {
      add (i, graph[i].origin.distance_sq (center) + (shut (i) ? ystl::sqrf (4000.0f) : 0.0f));
    }
  }

  // the flag itself is the place to go when the area has no node (or none the bot can reach is found among the first ones); a point without an area is taken by the touch of the flag,
  // so the closest nodes come first, after the nodes of the area (the penalty puts them behind any node inside)
  const auto &flag = point.ent->v.origin;

  for (int i = 0; i < graph.Length (); ++i) {
    const float distance = graph[i].origin.distance_sq (flag);

    if (distance < ystl::sqrf (200.0f) && !InPointArea (point, graph[i].origin)) {
      add (i, distance + ystl::sqrf (1000.0f));
    }
  }

  return count;
}

int dod::PointNode (const DodPoint &point, bool spread) {
  const auto center = PointCenter (point);

  // the nodes inside the capture area, the closest to its center first, only the four closest are kept
  constexpr int kKeep = 4;

  int nodes[kKeep] {};
  float distances[kKeep] {};
  int count = 0;

  for (int i = 0; i < graph.Length (); ++i) {
    const auto &origin = graph[i].origin;

    if (!InPointArea (point, origin)) {
      continue;
    }
    const float distance = origin.distance_sq (center);
    int at = count;

    while (at > 0 && distances[at - 1] > distance) {
      --at;
    }

    if (at >= kKeep) {
      continue;
    }

    for (int k = ystl::min (count, kKeep - 1); k > at; --k) {
      nodes[k] = nodes[k - 1];
      distances[k] = distances[k - 1];
    }
    nodes[at] = i;
    distances[at] = distance;

    if (count < kKeep) {
      ++count;
    }
  }

  // the bots that come together stand on different nodes of the area instead of pushing each other on one
  if (count > 0) {
    return nodes[spread ? ystl::rg (0, count - 1) : 0];
  }

  // the area has no node: the closest to the flag, the bot will stand beside the area
  return graph.GetNearestNoBuckets (point.ent->v.origin);
}

bool Bot::DodReachable (int node) {
  if (!graph.Exists (node)) {
    return false;
  }
  const int from = graph.Exists (current_node_index_) ? current_node_index_ : FindNearestNode ();

  // no node of its own to start from: nothing can be said, let the bot try
  if (!graph.Exists (from)) {
    return true;
  }
  return planner.PreciseDistance (from, node) < static_cast<float> (kInfiniteDistanceLong) * 0.5f;
}

int Bot::DodGuardSpot (int own, int side) {
  const auto &points = dod::Points ();
  const auto center = dod::PointCenter (points[own]);

  // the way the enemy comes from: the nearest point the side does not hold, else the spawn of the enemy
  const auto &enemy_spawn = dod::SpawnCenter (side == 1 ? 2 : 1);
  ystl::Vector toward = enemy_spawn;
  float nearest = kInfiniteDistance;

  for (int k = 0; k < points.size<int> (); ++k) {
    if (k == own || dod::PointHeld (points[k], side) || dod::PointLocked (points[k]) || !dod::PointActive (points[k])) {
      continue;
    }
    const auto other = dod::PointCenter (points[k]);

    if (center.distance2d (other) < nearest) {
      nearest = center.distance2d (other);
      toward = other;
    }
  }

  // the guard spots of the annotation within 1024 units of the point (the guard waypoints of sturmbot, the places the author chose to hold it from),
  // one bot to a spot, not next to the spawn of the enemy; the spots on the side of the enemy first
  const auto &spots = dod::Spots ();

  int best = -1;
  float best_cost = kInfiniteDistance;

  for (int s = 0; s < spots.size<int> (); ++s) {
    const auto &spot = spots[s];

    if (spot.kind != DodSpotKind::Guard || spot.node < 0 || (spot.side != 0 && spot.side != side) || s == dod_spot_last_) {
      continue;
    }

    if (spot.origin.distance2d (center) > 1024.0f || (!enemy_spawn.empty () && spot.origin.distance2d (enemy_spawn) < 700.0f)) {
      continue;
    }
    bool taken = false;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_spot_ == s) {
        taken = true;
        break;
      }
    }

    if (taken || !DodReachable (spot.node)) {
      continue;
    }
    const float cost = (toward.empty () ? spot.origin.distance2d (center) : spot.origin.distance2d (toward)) + rg (0.0f, 300.0f);

    if (cost < best_cost) {
      best_cost = cost;
      best = s;
    }
  }

  if (best < 0) {
    return kInvalidNodeIndex;
  }
  dod_point_ = own;
  dod_spot_ = best;
  dod_watch_ = toward.empty () ? center : toward;

  return spots[best].node;
}

int Bot::DodFrontGoal (int side) {
  const auto &points = dod::Points ();

  // the foremost point of the side: its own point nearest to a point it does not hold (or to the spawn of the enemy), and that point of the enemy
  int own = -1;
  ystl::Vector toward {};
  float nearest = kInfiniteDistance;

  for (int i = 0; i < points.size<int> (); ++i) {
    if (!dod::PointHeld (points[i], side) || dod::PointLocked (points[i]) || !dod::PointActive (points[i]) || !points[i].group.empty ()) {
      continue;
    }
    const auto center = dod::PointCenter (points[i]);
    bool found = false;

    for (int k = 0; k < points.size<int> (); ++k) {
      if (k == i || dod::PointHeld (points[k], side) || dod::PointLocked (points[k]) || !dod::PointActive (points[k])) {
        continue;
      }
      const auto other = dod::PointCenter (points[k]);
      const float distance = center.distance2d (other);
      found = true;

      if (distance < nearest) {
        nearest = distance;
        own = i;
        toward = other;
      }
    }

    if (!found) {
      const auto &spawn = dod::SpawnCenter (side == 1 ? 2 : 1);

      if (!spawn.empty () && center.distance2d (spawn) < nearest) {
        nearest = center.distance2d (spawn);
        own = i;
        toward = spawn;
      }
    }
  }

  if (own < 0 || nearest < 300.0f) {
    return kInvalidNodeIndex;
  }
  // one bot of an ordinary class holds the area of the foremost point itself, the others the places in front of it: an enemy that got past them took
  // the point unseen (the fountain of dod_zalec)
  if (!game.IsNullEntity (points[own].area) && dod::PointCanCapture (points[own], side == 1 ? 2 : 1) && GuardClass (pev->playerclass)) {
    bool kept = false;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_keeper_ && other.dod_point_ == own) {
        kept = true;
        break;
      }
    }

    if (!kept) {
      const int node = DodPointGoal (points[own], true);

      if (graph.Exists (node)) {
        dod_point_ = own;
        dod_keeper_ = true;

        return node;
      }
    }
  }
  const auto center = dod::PointCenter (points[own]);
  const int spot_node = DodGuardSpot (own, side);

  if (spot_node != kInvalidNodeIndex) {
    return spot_node;
  }

  // no spot: a third of the way to the enemy, not farther than 800 units from the point; the bots spread over the nodes around the place
  const float reach = ystl::min (nearest * 0.35f, 800.0f);
  const auto place = center + (toward - center).normalize () * reach;
  const auto around = graph.GetNearestInRadius (320.0f, place, 24);

  for (int attempt = 0; attempt < 6 && !around.empty (); ++attempt) {
    const int node = around[rg (0, around.size<int> () - 1)];

    if (DodReachable (node)) {
      dod_point_ = own;
      return node;
    }
  }
  return kInvalidNodeIndex;
}

int Bot::DodPointGoal (const DodPoint &point, bool spread) {
  int nodes[8] {};
  const int count = dod::PointCandidates (point, nodes, 8);

  int ok[8] {};
  int found = 0;

  for (int i = 0; i < count; ++i) {
    if (DodReachable (nodes[i])) {
      ok[found++] = nodes[i];
    }
  }

  if (found == 0) {
    return kInvalidNodeIndex;
  }

  // the nodes of an area are alike, the touch of a flag needs the closest one
  return ok[spread && !game.IsNullEntity (point.area) ? rg (0, ystl::min (found, 3) - 1) : 0];
}

int Bot::DodDestroyGoal (int destroy, bool spread) {
  // a place in sight of the breakable, 270 to 800 units from it, the bot can get to
  int nodes[12] {};
  const int count = dod::DestroyCandidates (destroy, nodes, 12);

  int ok[12] {};
  int found = 0;

  const bool remember = game.Time () < dod_destroy_blocked_until_;

  for (int i = 0; i < count; ++i) {
    bool blocked = false;

    for (const int node : dod_destroy_blocked_) {
      if (remember && node == nodes[i]) {
        blocked = true;
        break;
      }
    }

    if (!blocked && DodReachable (nodes[i])) {
      ok[found++] = nodes[i];
    }
  }

  if (found == 0) {
    return kInvalidNodeIndex;
  }
  return ok[spread ? rg (0, ystl::min (found, 3) - 1) : 0];
}

int Bot::DodObjectGoal (int index, bool spread) {
  // the node the bot touches the object on: the closest ones to it that the bot can get to
  const auto &objects = dod::Objects ();

  if (index < 0 || index >= objects.size<int> () || game.IsNullEntity (objects[index].ent)) {
    return kInvalidNodeIndex;
  }
  const auto &origin = objects[index].ent->v.origin;

  int nodes[6] {};
  float distances[6] {};
  int count = 0;

  for (int i = 0; i < graph.Length (); ++i) {
    const float distance = graph[i].origin.distance_sq (origin);

    if (distance > ystl::sqrf (200.0f)) {
      continue;
    }
    int at = count;

    while (at > 0 && distances[at - 1] > distance) {
      --at;
    }

    if (at >= 6) {
      continue;
    }

    for (int k = ystl::min (count, 5); k > at; --k) {
      nodes[k] = nodes[k - 1];
      distances[k] = distances[k - 1];
    }
    nodes[at] = i;
    distances[at] = distance;

    if (count < 6) {
      ++count;
    }
  }

  for (int i = 0; i < count; ++i) {
    if (DodReachable (nodes[i])) {
      return nodes[i];
    }
  }
  (void) spread;

  return kInvalidNodeIndex;
}

bool Bot::DodShootsAt (const DodPoint &point) {
  if (point.destroy < 0 || !dod::Destroys ()[point.destroy].group.empty ()) {
    return false;
  }

  if (!dod::PointByHand (point, SideOf (team_))) {
    return true;
  }
  return !dod_carry_ && DodOwnedOfRole (DodRole::Rocket) != 0;
}

int Bot::DodGoalFor (int index, bool defend, bool spread, int fetch) {
  const auto &point = dod::Points ()[index];
  const int side = SideOf (team_);
  const auto &objects = dod::Objects ();

  // a point a breakable gives away: the side that gets it shoots the breakable from a place in sight of it (a charge blows the one with a group)
  if (point.destroy >= 0 && !defend && dod::Destroys ()[point.destroy].group.empty () && DodShootsAt (point)) {
    return DodDestroyGoal (dod::PointDestroyTarget (point), spread);
  }

  if (!point.group.empty ()) {
    if (defend) {
      // the owner of a single object (the documents) guards the object, the empty area of the enemy is not worth a guard; the satchels, many of them, are guarded at the areas
      int count = 0;
      int only = -1;

      for (int k = 0; k < objects.size<int> (); ++k) {
        if (strcmp (objects[k].group.chars (), point.group.chars ()) == 0) {
          ++count;
          only = k;
        }
      }

      if (count == 1 && objects[only].owner == side) {
        return DodObjectGoal (only, spread);
      }
    }
    else if (!dod_carry_ && fetch >= 0) {
      // the taker fetches the object first, then carries it to the area
      return DodObjectGoal (fetch, spread);
    }
  }
  return DodPointGoal (point, spread);
}

int Bot::DodEscortGoal () {
  // the carrier of the side is not left alone on his way: up to two bots of the ordinary classes near him go with him, a little ahead of him, until he is at
  // the area of his group (the bots that are not taken hold the area, the escort of the point choice); an escort fights on the way like any bot
  dod_escort_ = nullptr;

  if (dod_carry_ || dod_order_ != DodOrder::None || !GuardClass (pev->playerclass)) {
    return kInvalidNodeIndex;
  }
  const int side = SideOf (team_);
  const auto &objects = dod::Objects ();
  const auto &points = dod::Points ();

  edict_t *best = nullptr;
  int best_point = -1;
  float best_score = 1800.0f; // the carriers farther than that are left to the bots nearer to them

  for (int k = 0; k < objects.size<int> (); ++k) {
    const auto &item = objects[k];

    if (item.owner == side || !dod::ObjectCarried (item)) {
      continue;
    }
    edict_t *carrier = nullptr;

    for (const auto &client : clients) {
      if (client.IsUsedAndAlive () && client.ent != Ent () && client.IsTeammate (team_, Ent ()) && game.IndexOfEntity (client.ent) == dod::ObjectCarrier (k)) {
        carrier = client.ent;
        break;
      }
    }

    if (game.IsNullEntity (carrier)) {
      continue;
    }

    // the area of his group he goes to: the nearest one the side may take (he is at it already: no escort)
    int point = -1;
    float point_distance = kInfiniteDistance;

    for (int p = 0; p < points.size<int> (); ++p) {
      const auto &candidate = points[p];

      if (strcmp (candidate.group.chars (), item.group.chars ()) != 0 || dod::PointLocked (candidate) || !dod::PointActive (candidate) || !dod::PointCanCapture (candidate, side)) {
        continue;
      }
      const float distance = carrier->v.origin.distance (dod::PointCenter (candidate));

      if (distance < point_distance) {
        point_distance = distance;
        point = p;
      }
    }

    if (point < 0 || point_distance < 500.0f || dod::InPointArea (points[point], carrier->v.origin)) {
      continue;
    }
    int escorts = 0;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.dod_escort_ == carrier) {
        ++escorts;
      }
    }

    if (escorts >= 2) {
      continue;
    }

    // the carrier the bot went with already keeps it
    float score = pev->origin.distance (carrier->v.origin);

    if (carrier == dod_escort_last_) {
      score -= 600.0f;
    }

    if (score < best_score) {
      best_score = score;
      best = carrier;
      best_point = point;
    }
  }

  if (game.IsNullEntity (best)) {
    return kInvalidNodeIndex;
  }

  // a node a second ahead of him on his way
  const int node = DodNodeNear (best->v.origin + best->v.velocity.get2d (), 220.0f);

  if (node == kInvalidNodeIndex) {
    return kInvalidNodeIndex;
  }
  dod_escort_ = best;
  dod_escort_last_ = best;
  dod_point_ = best_point;
  dod_defend_ = false;
  dod_flank_ = 2;
  dod_via_ = -1;

  return node;
}

void Bot::DodEscortTick () {
  // the escort goes on with the carrier when he has moved on from the place the bot goes to, and leaves him when he is dead, has lost the object or is at his area
  if (game.IsNullEntity (dod_escort_)) {
    return;
  }
  const auto &objects = dod::Objects ();
  const auto &points = dod::Points ();
  const int index = game.IndexOfEntity (dod_escort_);

  bool carries = false;

  for (int k = 0; k < objects.size<int> (); ++k) {
    if (dod::ObjectCarried (objects[k]) && dod::ObjectCarrier (k) == index) {
      carries = true;
      break;
    }
  }
  const bool there = dod_point_ >= 0 && dod_point_ < points.size<int> () && dod::InPointArea (points[dod_point_], dod_escort_->v.origin);
  const auto task = GetTaskId ();
  const bool walk = task == TaskId::Normal || task == TaskId::MoveTo || task == TaskId::Camp;
  const float now = game.Time ();

  auto regoal = [&] () {
    if (task == TaskId::Camp) {
      CompleteTask ();
    }
    ClearSearchNodes ();

    prev_goal_index_ = kInvalidNodeIndex;
    Task ()->data = kInvalidNodeIndex;
  };

  if (!is_alive_ || !game.IsAliveEntity (dod_escort_) || !carries || there) {
    dod_escort_ = nullptr;

    if (is_alive_ && walk) {
      regoal ();
    }
    return;
  }
  const float gap = graph.Exists (chosen_goal_index_) ? graph[chosen_goal_index_].origin.distance2d (dod_escort_->v.origin) : kInfiniteDistance;

  if (gap > 300.0f && now - dod_escort_regoal_ > 1.5f && walk) {
    dod_escort_regoal_ = now; // new goals are not chosen more often than that while the carrier walks
    regoal ();
  }
}

void Bot::DodWaveTick () {
  // the attack goes in a wave: a bot on its way to a point of the enemy stops once, between 800 and 1500 units from the point, and waits up to
  // twelve seconds there for two teammates going to the same point to come within 500 units; the attackers of dod_zalec and dod_vicenza came to
  // the defended points one by one from a far spawn and were shot one by one (the axis of zalec lost half as many as the allies and nothing
  // was ever taken in twelve against twelve). a fight, an errand at the point or a carried object goes on without the wait
  const float now = game.Time ();

  if (now < dod_wave_check_) {
    return;
  }
  dod_wave_check_ = now + 0.5f;

  const auto &points = dod::Points ();

  if (!is_alive_ || dod_defend_ || dod_carry_ || dod_object_ >= 0 || dod_destroy_ >= 0 || dod_point_ < 0 || dod_point_ >= points.size<int> () ||
      dod_wave_point_ == dod_point_ || has_flag (states_, Sense::SeeingEnemy) || GetTaskId () != TaskId::Normal) {
    if (dod_wave_until_ > 0.0f && (dod_point_ != dod_wave_point_ || has_flag (states_, Sense::SeeingEnemy))) {
      dod_wave_point_ = dod_point_;
      dod_wave_until_ = 0.0f;
    }
    return;
  }
  const float distance = pev->origin.distance (dod::PointCenter (points[dod_point_]));

  if (distance < 800.0f || distance > 1500.0f) {
    return;
  }

  if (dod_wave_until_ <= 0.0f) {
    dod_wave_until_ = now + 12.0f;
  }
  int beside = 0;

  for (const auto &other : bots) {
    if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_point_ == dod_point_ && pev->origin.distance (other.pev->origin) < 500.0f) {
      ++beside;
    }
  }

  if (beside >= 2 || now >= dod_wave_until_) {
    dod::NoteWave (beside >= 2);
    dod_wave_point_ = dod_point_;
    dod_wave_until_ = 0.0f;

    return;
  }
  StartTask (TaskId::Pause, TaskPri::kPause, kInvalidNodeIndex, now + 0.6f, false);
}

void Bot::DodAssaultTick () {
  // twice a second: the fetcher of an object of the enemy is dead (or the object lies somewhere else now, or is carried) and nobody goes for it: the stormers choose
  // their goals again (the nearest one fetches it, the others storm the new place or escort the carrier), and the nearest bot of an ordinary class that walks or
  // holds a place does it too, the task is not left to the next goal it chooses
  if (!is_alive_ || dod_carry_ || dod_object_ >= 0 || dod_order_ != DodOrder::None || !game.IsNullEntity (dod_escort_) || !GuardClass (pev->playerclass)) {
    return;
  }
  const float now = game.Time ();

  if (now < dod_assault_check_) {
    return;
  }
  dod_assault_check_ = now + 0.5f;

  const auto task = GetTaskId ();

  if (task != TaskId::Normal && task != TaskId::MoveTo && task != TaskId::Camp) {
    return;
  }
  const auto &objects = dod::Objects ();
  const auto &points = dod::Points ();
  const int side = SideOf (team_);
  bool regoal = false;

  for (int k = 0; k < objects.size<int> () && !regoal; ++k) {
    const auto &item = objects[k];

    if (item.owner == side || game.IsNullEntity (item.ent)) {
      continue;
    }
    // (a point of the side takes the object)
    bool wanted = false;

    for (const auto &point : points) {
      if (!point.group.empty () && strcmp (point.group.chars (), item.group.chars ()) == 0 && !dod::PointHeld (point, side) && !dod::PointLocked (point) &&
        dod::PointActive (point) && dod::PointCanCapture (point, side)) {
        wanted = true;
        break;
      }
    }

    if (!wanted) {
      continue;
    }
    const bool carried = dod::ObjectCarried (item);
    bool fetched = false;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_object_ == k) {
        fetched = true;
        break;
      }
    }

    if (dod_assault_ == k) {
      const float moved = graph.Exists (chosen_goal_index_) ? graph[chosen_goal_index_].origin.distance (item.ent->v.origin) : kInfiniteDistance;
      regoal = carried || !fetched || moved > 250.0f;
      continue;
    }

    if (carried || fetched) {
      continue;
    }
    // nobody goes for it: the nearest bot of an ordinary class that is free of the objects goes
    const float mine = pev->origin.distance (item.ent->v.origin);
    bool nearest = true;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && GuardClass (other.pev->playerclass) && !other.dod_carry_ && other.dod_object_ < 0 &&
        other.pev->origin.distance (item.ent->v.origin) < mine) {
        nearest = false;
        break;
      }
    }
    regoal = nearest && now >= dod_object_pause_;

    // (a bot the new goal does not make the fetcher, a guard at its point, is not turned every half a second)
    if (regoal) {
      dod_assault_check_ = now + 3.0f;
    }
  }

  if (!regoal) {
    return;
  }

  if (task == TaskId::Camp) {
    CompleteTask ();
  }
  ClearSearchNodes ();

  prev_goal_index_ = kInvalidNodeIndex;
  Task ()->data = kInvalidNodeIndex;
}

int Bot::DodThreatenedPoint () {
  // a point of the side an enemy stands in the area of: the capture goes on, and the guard spots are in front of the point (two allies slipped between ten axis
  // into the fountain of dod_zalec and took it, nobody turned round); the nearest one within 2000 units that fewer friends run to than the enemies inside and two more
  const auto &points = dod::Points ();
  const int side = SideOf (team_);
  const auto enemy_team = team_ == Team::Allies ? Team::Axis : Team::Allies;

  int best = -1;
  float best_distance = 2000.0f;

  for (int p = 0; p < points.size<int> (); ++p) {
    const auto &point = points[p];

    if (!point.group.empty () || game.IsNullEntity (point.area) || !dod::PointHeld (point, side) || dod::PointLocked (point) || !dod::PointActive (point) ||
      !dod::PointCanCapture (point, side == 1 ? 2 : 1)) {
      continue;
    }
    int enemies = 0;

    for (const auto &client : clients) {
      if (client.IsUsedAndAlive () && client.team == enemy_team && dod::InPointArea (point, client.origin)) {
        ++enemies;
      }
    }

    if (enemies == 0) {
      continue;
    }
    int running = 0;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_rescue_ == p) {
        ++running;
      }
    }

    if (running >= enemies + 2) {
      continue;
    }
    const float distance = pev->origin.distance (dod::PointCenter (point));

    if (distance < best_distance) {
      best_distance = distance;
      best = p;
    }
  }
  return best;
}

void Bot::DodRescueTick () {
  // once a second a bot of an ordinary class that walks or holds a place looks for a point of the side an enemy is taking, and runs to it
  if (!is_alive_ || dod_carry_ || dod_order_ != DodOrder::None || !game.IsNullEntity (dod_escort_) || dod_rescue_ >= 0 || !GuardClass (pev->playerclass)) {
    return;
  }
  const float now = game.Time ();

  if (now < dod_rescue_check_) {
    return;
  }
  dod_rescue_check_ = now + 1.0f;

  const auto task = GetTaskId ();

  if ((task != TaskId::Normal && task != TaskId::MoveTo && task != TaskId::Camp) || DodThreatenedPoint () < 0) {
    return;
  }

  if (task == TaskId::Camp) {
    CompleteTask ();
  }
  ClearSearchNodes ();

  prev_goal_index_ = kInvalidNodeIndex;
  Task ()->data = kInvalidNodeIndex;
}

int Bot::DodRoleGoal () {
  // the sniper rifles take the sniper spots of the annotation, the machine guns the places where the author crouched or lay, the launchers the places of the bazooka: the spots
  // within reach of the point the team has to take (or of any, when it has nothing to take), not in front of the spawn of the enemy, one bot to a spot
  const auto *entry = dod::FindClass (pev->playerclass);

  if (!entry) {
    return kInvalidNodeIndex;
  }
  DodSpotKind kinds[3] { DodSpotKind::Sniper, DodSpotKind::Sniper, DodSpotKind::Sniper };
  float near_limit = 0.0f; // the distance to the point the spot is good from: nearer is penalized
  float far_limit = 0.0f; // and farther

  switch (entry->role) {
  case DodClassRole::Sniper:
    near_limit = 350.0f;
    far_limit = 1100.0f;
    break;

  case DodClassRole::Machinegun:
    // the sandbag zones of the map first (the weapon is set up there standing, like a player does), then the places where the author lay or crouched
    kinds[0] = DodSpotKind::Sandbag;
    kinds[1] = DodSpotKind::Prone;
    kinds[2] = DodSpotKind::Crouch;
    near_limit = 150.0f;
    far_limit = 700.0f;
    break;

  case DodClassRole::Rocket:
    kinds[0] = kinds[1] = kinds[2] = DodSpotKind::Bazooka;
    near_limit = 300.0f;
    far_limit = 900.0f;
    break;

  default:
    return kInvalidNodeIndex;
  }
  const int side = SideOf (team_);
  const auto &points = dod::Points ();
  const auto &spots = dod::Spots ();
  const auto &enemy_spawn = dod::SpawnCenter (side == 1 ? 2 : 1);
  const auto &own_spawn = dod::SpawnCenter (side);

  // the points the spots cover: the ones the side can take now (a point of the enemy that is closed to the side, deep behind his lines, is no front:
  // the gunners set up far from the fight there), else the ones it does not hold, else its own
  auto open_point = [&] (const DodPoint &point) {
    return !dod::PointLocked (point) && dod::PointActive (point) && !dod::PointHeld (point, side) && dod::PointCanCapture (point, side);
  };
  int front_kind = 2; // 0 the points the side can take, 1 the points it does not hold, 2 any

  for (const auto &point : points) {
    if (open_point (point)) {
      front_kind = 0;
      break;
    }

    if (!dod::PointLocked (point) && !dod::PointHeld (point, side)) {
      front_kind = 1;
    }
  }

  constexpr int kKeep = 8;

  int best[kKeep] {};
  float costs[kKeep] {};
  int count = 0;

  for (int s = 0; s < spots.size<int> (); ++s) {
    const auto &spot = spots[s];

    if ((spot.kind != kinds[0] && spot.kind != kinds[1] && spot.kind != kinds[2]) || spot.node < 0 || (spot.side != 0 && spot.side != side) || s == dod_spot_last_) {
      continue;
    }

    if (!enemy_spawn.empty () && Distance2d (spot.origin, enemy_spawn) < 700.0f) {
      continue;
    }

    // a sandbag zone near a fresh contact of the team (an enemy seen in the last 20 seconds within 1200 units) covers a real fight: it faces that enemy, and the own spawn is no
    // reason to skip it (the other team may be pushed back to its last point at the spawn, and the zone there is the best place to kill from)
    bool fight = false;
    ystl::Vector contact_origin {};

    if (spot.kind == DodSpotKind::Sandbag || entry->role == DodClassRole::Machinegun) {
      edict_t *contact = nullptr;

      fight = bots.GetNearestTeamContact (team_, spot.origin, contact, contact_origin, 20.0f) && spot.origin.distance2d (contact_origin) <= 1200.0f;
    }

    // the machine gun takes a place the way sturmbot does: an answer to a fight near, a place within a short run (the gunner that picked a place in
    // advance set the gun up far from any fight and stood there); with no fight the gunner goes with the team and lies down where it meets the enemy
    if (entry->role == DodClassRole::Machinegun && (!fight || pev->origin.distance2d (spot.origin) > 900.0f)) {
      continue;
    }

    // otherwise a machine gun set up on the sandbags next to the own spawn is out of the fight
    if (spot.kind == DodSpotKind::Sandbag && !fight && !own_spawn.empty () && Distance2d (spot.origin, own_spawn) < 500.0f) {
      continue;
    }
    bool taken = false;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_spot_ == s) {
        taken = true;
        break;
      }
    }

    if (taken) {
      continue;
    }
    float nearest = kInfiniteDistance;
    ystl::Vector covered {}; // the point the spot is nearest to

    for (const auto &point : points) {
      const bool counts = front_kind == 0 ? open_point (point) : (front_kind == 1 ? !dod::PointLocked (point) && !dod::PointHeld (point, side) : !dod::PointLocked (point));

      if (counts) {
        const float distance = Distance2d (spot.origin, dod::PointCenter (point));

        if (distance < nearest) {
          nearest = distance;
          covered = dod::PointCenter (point);
        }
      }
    }

    if (nearest >= kInfiniteDistance && !fight) {
      continue;
    }

    // a machine gun spot next to the own spawn with no fight around covers nothing (the gunner stood on the bipod at the spawn while the
    // fight was elsewhere), unless the point it covers is there too (the last point of the team)
    if (entry->role == DodClassRole::Machinegun && !fight && !own_spawn.empty () && Distance2d (spot.origin, own_spawn) < 700.0f &&
        Distance2d (covered, own_spawn) > 900.0f) {
      continue;
    }
    float band = nearest < near_limit ? near_limit - nearest : (nearest > far_limit ? nearest - far_limit : 0.0f);

    // a machine gun spot far out of the range of the point it covers is no place for the gun (the bot is better with the team)
    if (entry->role == DodClassRole::Machinegun && !fight && nearest > far_limit + 500.0f) {
      continue;
    }

    // a zone at a fight is judged by the distance to the enemy there (250..900 units is good) and faces that enemy
    if (fight) {
      const float away = spot.origin.distance2d (contact_origin);

      band = away < 250.0f ? 250.0f - away : (away > 900.0f ? away - 900.0f : 0.0f);
      covered = contact_origin;
    }

    // a sandbag zone is the better place for a machine gun: it is set up there without lying down in the open; but only a zone that faces the point it covers is of use
    // (nothing for facing it, 270 for a zone that looks aside, 540 for one that looks away)
    float aim_cost = 0.0f;

    if (spot.kind == DodSpotKind::Sandbag) {
      const float to_x = covered.x - spot.origin.x;
      const float to_y = covered.y - spot.origin.y;
      const float length = ystl::sqrtf (to_x * to_x + to_y * to_y);

      if (length > 1.0f) {
        const float radians = ystl::deg2rad (static_cast<float> (spot.yaw));
        const float dot = ystl::clamp ((to_x * ystl::cosf (radians) + to_y * ystl::sinf (radians)) / length, -1.0f, 1.0f);

        aim_cost = (1.0f - dot) * 270.0f;
      }
    }
    // what the bots learned about the spot: the enemy comes and dies there (cheaper, down to -300), or nobody comes and the bots are killed (dearer, up to +180)
    // (the difficulty: the chance of the choice grows for a noob, up to 850 units more, he takes a worse spot more often)
    const float cost = band + aim_cost + pev->origin.distance (spot.origin) * 0.15f + rg (0.0f, 250.0f + static_cast<float> (4 - DodSkill ()) * 150.0f) - (spot.kind == DodSpotKind::Sandbag ? 300.0f : 0.0f) + dod::SpotValueCost (s, side);

    int at = count;

    while (at > 0 && costs[at - 1] > cost) {
      --at;
    }

    if (at >= kKeep) {
      continue;
    }

    for (int k = ystl::min (count, kKeep - 1); k > at; --k) {
      best[k] = best[k - 1];
      costs[k] = costs[k - 1];
    }
    best[at] = s;
    costs[at] = cost;

    if (count < kKeep) {
      ++count;
    }
  }

  for (int i = 0; i < count; ++i) {
    if (DodReachable (spots[best[i]].node)) {
      dod_spot_ = best[i];

      // the point the spot covers: the bot looks at it while it sits there
      float closest = kInfiniteDistance;

      dod_watch_.clear ();

      // the author of the waypoints marked where a sniper looks from a spot with a point of its own within 64 units: the bot looks along that direction
      const auto &chosen = spots[best[i]];
      float aim_distance = 64.0f;

      // a sandbag zone has its own direction: the yaw of the trigger
      if (chosen.kind == DodSpotKind::Sandbag) {
        const float radians = ystl::deg2rad (static_cast<float> (chosen.yaw));

        dod_watch_ = chosen.origin + ystl::Vector (ystl::cosf (radians), ystl::sinf (radians), 0.0f) * 600.0f;
      }

      for (const auto &aim : spots) {
        if (chosen.kind == DodSpotKind::Sandbag) {
          break;
        }
        const float distance = aim.origin.distance (chosen.origin);

        if (aim.kind == DodSpotKind::Aim && distance < aim_distance && distance > 4.0f) {
          aim_distance = distance;
          dod_watch_ = chosen.origin + (aim.origin - chosen.origin) * (600.0f / distance);
        }
      }

      const bool has_aim = !dod_watch_.empty ();

      for (const auto &point : points) {
        if (has_aim) {
          break;
        }
        const float distance = Distance2d (spots[best[i]].origin, dod::PointCenter (point));

        const bool counts = front_kind == 0 ? open_point (point) : (front_kind == 1 ? !dod::PointLocked (point) && !dod::PointHeld (point, side) : !dod::PointLocked (point));

        if (counts && distance < closest) {
          closest = distance;
          dod_watch_ = dod::PointCenter (point);
        }
      }
      return spots[best[i]].node;
    }
  }
  return kInvalidNodeIndex;
}

int Bot::DodFindGoal () {
  const auto &points = dod::Points ();
  const int last_point = dod_point_; // the point of the last goal: the bot keeps to it (a fresh roll every time sent the carriers from one area to another)

  dod_point_ = -1;
  dod_defend_ = false;
  dod_destroy_ = -1;
  dod_recover_ = false;
  dod_spot_ = -1;
  dod_watch_.clear ();
  dod_escort_ = nullptr;
  dod_rescue_ = -1;
  dod_assault_ = -1;
  dod_cover_ = false;

  const bool was_keeper = dod_keeper_; // the keeper of the area stays it (the step to a guard spot below would send it out of the area)
  dod_keeper_ = false;

  if (points.empty () || graph.Length () < 1) {
    dod_goal_why_ = "none";
    return kInvalidNodeIndex;
  }
  const int side = SideOf (team_);
  const auto &objects = dod::Objects ();

  // the object that was carried and is on the ground again (the bot was killed or lost it) is not carried any more
  if (dod_carry_ && (dod_object_ < 0 || dod_object_ >= objects.size<int> () || !dod::ObjectCarried (objects[dod_object_]))) {
    dod_carry_ = false;
  }

  if (!dod_carry_) {
    dod_object_ = -1;
  }

  // an object of the side that lies away from its place (the carrier of the enemy was killed with it, or dropped it): the closest bot of an ordinary class touches it,
  // and the game sends it home
  if (!dod_carry_ && GuardClass (pev->playerclass) && game.Time () >= dod_object_pause_) {
    for (int k = 0; k < objects.size<int> (); ++k) {
      const auto &item = objects[k];

      if (item.owner != side || !dod::ObjectDropped (item)) {
        continue;
      }
      const float mine = pev->origin.distance (item.ent->v.origin);
      bool nearest = true;

      for (const auto &other : bots) {
        if (&other != this && other.is_alive_ && other.team_ == team_ && GuardClass (other.pev->playerclass) && other.pev->origin.distance (item.ent->v.origin) < mine) {
          nearest = false;
          break;
        }
      }

      if (!nearest) {
        continue;
      }
      const int node = DodObjectGoal (k, false);

      if (node != kInvalidNodeIndex) {
        dod_object_ = k;
        dod_recover_ = true;

        dod_goal_why_ = "recover";
        return node;
      }
    }
  }

  // an order of a player (a voice command of the game: stick together, backup, hold, fall back): the bot goes near the player, or to the place he told it to hold
  if (!dod_carry_ && dod_order_ != DodOrder::None) {
    const int node = DodOrderGoal ();

    if (graph.Exists (node)) {
      dod_goal_why_ = "order";
      return node;
    }
    DodDropOrder (); // no way to the place: the order is dropped
  }

  // a point of the side an enemy is taking: the bot runs into its area (DodRescueTick sends it here)
  if (!dod_carry_ && dod_order_ == DodOrder::None && GuardClass (pev->playerclass)) {
    const int threatened = DodThreatenedPoint ();

    if (threatened >= 0) {
      const int node = DodPointGoal (points[threatened], true);

      if (graph.Exists (node)) {
        dod_point_ = threatened;
        dod_defend_ = true;
        dod_rescue_ = threatened;
        dod_flank_ = 2;
        dod_via_ = -1;
        dod_goal_why_ = "rescue";

        return node;
      }
    }
  }

  // the carrier of the side near the bot is escorted
  if (!dod_carry_ && dod_order_ == DodOrder::None) {
    const int node = DodEscortGoal ();

    if (graph.Exists (node)) {
      dod_goal_why_ = "escort";
      return node;
    }
  }

  // sturmbot: a bot at a flag of its side (it has just taken it, or came to it) goes to a guard spot of the annotation within 1024 units of it
  // unless its aggression sends it on (findFlag of sturmbot: rand 0..100 above the aggression); the guards are not fixed bots, nobody owns a point
  if (!dod_carry_ && dod_order_ == DodOrder::None && !was_keeper) {
    for (int p = 0; p < points.size<int> (); ++p) {
      const auto &point = points[p];

      if (!point.group.empty () || !dod::PointHeld (point, side) || dod::PointLocked (point) || !dod::PointActive (point)) {
        continue;
      }
      const bool here = !game.IsNullEntity (point.area) ? dod::InPointArea (point, pev->origin) : pev->origin.distance (dod::PointCenter (point)) < 150.0f;

      if (!here || rg.chance (static_cast<int> (ystl::clamp (agression_level_, 0.0f, 1.0f) * 100.0f))) {
        continue;
      }
      const int node = DodGuardSpot (p, side);

      if (node != kInvalidNodeIndex) {
        dod_defend_ = true;
        dod_flank_ = 2;
        dod_via_ = -1;
        dod_goal_why_ = "guard spot";

        return node;
      }
      break;
    }
  }

  // the sniper rifles, the machine guns and the launchers (with no breakable to shoot) sit at the spots of the annotation made for them
  if (!dod_carry_ && !(dod::NeedsLaunchers (side) && DodOwnedOfRole (DodRole::Rocket) != 0) && game.Time () >= dod_role_pause_) {
    const int spot_node = DodRoleGoal ();

    if (spot_node != kInvalidNodeIndex) {
      dod_goal_why_ = "role spot";
      return spot_node;
    }
  }

  int best = -1;
  float best_score = kInfiniteDistance;

  const float now = game.Time ();
  const bool launcher = DodOwnedOfRole (DodRole::Rocket) != 0;

  // the cover of the launchers: a point only a rocket takes was no goal for the other classes, they held the front and one or two launchers
  // attacked alone (both teams of dod_vicenza stood at their own points); up to half the team (two at least) goes with the launchers of the
  // side to the place they shoot from, while a launcher of the side lives
  dod_cover_ = false;
  bool cover_open = false;

  if (!launcher && !dod_carry_ && GuardClass (pev->playerclass)) {
    int alive = 0;
    int covers = 0;
    int launchers = 0;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_) {
        ++alive;
        covers += other.dod_cover_ ? 1 : 0;
        launchers += other.DodOwnedOfRole (DodRole::Rocket) != 0 ? 1 : 0;
      }
    }
    cover_open = launchers > 0 && covers < ystl::max (2, (alive + 1) / 2);
  }
  bool cover_best = false;

  // the nearest object of the group of the point the side may take that nobody carries and no friend goes for
  auto fetch_target = [&] (const DodPoint &point) -> int {
    int found = -1;
    float best_distance = kInfiniteDistance;

    for (int k = 0; k < objects.size<int> (); ++k) {
      const auto &item = objects[k];

      if (item.owner == side || game.IsNullEntity (item.ent) || strcmp (item.group.chars (), point.group.chars ()) != 0 || dod::ObjectCarried (item)) {
        continue;
      }
      bool taken = false;

      for (const auto &other : bots) {
        if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_object_ == k) {
          taken = true;
          break;
        }
      }
      const float distance = pev->origin.distance (item.ent->v.origin);

      if (!taken && distance < best_distance) {
        best_distance = distance;
        found = k;
      }
    }
    return found;
  };

  // the first pass takes the points the team does not own, the second one (nothing left to take) defends its own
  for (int pass = 0; pass < 2 && best < 0; ++pass) {
    for (int i = 0; i < points.size<int> (); ++i) {
      const auto &point = points[i];
      const bool own = dod::PointHeld (point, side);

      // a point out of play (its breakable is broken, or its master is off: the tanks of dod_zalec before the fountain) is not a goal for anybody
      if (dod::PointLocked (point) || !dod::PointActive (point)) {
        continue;
      }

      if (own != (pass == 1)) {
        continue;
      }
      int fetch = -1;
      bool shoots = false;
      bool cover = false;

      if (pass == 0) {
        if (point.destroy >= 0 && dod::Destroys ()[point.destroy].group.empty ()) {
          // only a launcher of the side that gets the point shoots the breakable; a point taken by hand as well (DodShootsAt) is the goal of
          // the carriers and the fetchers too
          const int target = dod::PointDestroyTarget (point);

          if (target < 0) {
            continue;
          }
          const auto &destroy = dod::Destroys ()[target];
          shoots = launcher && DodShootsAt (point) && destroy.side == side && now >= dod_destroy_pause_;

          if (!shoots && !dod::PointByHand (point, side)) {
            if (!cover_open || destroy.side != side) {
              continue;
            }
            // the cover goes where a launcher goes, not to any point a rocket takes (dod_zalec: five covers went to the tanks nobody shot at while the
            // launchers were at another tank or wandered)
            bool shot_at = false;

            for (const auto &other : bots) {
              if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_point_ == i && other.dod_destroy_ >= 0) {
                shot_at = true;
                break;
              }
            }

            if (!shot_at) {
              continue;
            }
            cover = true;
          }
        }
        else if (!dod::PointCanCapture (point, side)) {
          continue;
        }

        // the area of an object group counts for the carrier only: the bot that carries goes to the areas of the group of its object, the others fetch an object
        // (one bot for an area, one of the ordinary classes)
        if (!point.group.empty () && !shoots) {
          if (dod_carry_) {
            if (dod_object_ < 0 || dod_object_ >= objects.size<int> () || strcmp (objects[dod_object_].group.chars (), point.group.chars ()) != 0) {
              continue;
            }
          }
          else {
            fetch = fetch_target (point);

            // nothing to fetch and a friend carries an object of the group: the bot goes to the area with him and holds it, the carrier is not left alone
            bool escort = false;

            if (fetch < 0) {
              for (const auto &item : objects) {
                if (item.owner != side && strcmp (item.group.chars (), point.group.chars ()) == 0 && dod::ObjectCarried (item)) {
                  escort = true;
                  break;
                }
              }
            }

            if ((fetch < 0 && !escort) || (fetch >= 0 && (now < dod_object_pause_ || !GuardClass (pev->playerclass)))) {
              continue;
            }
            // two fetchers for an area, the others go there as the escort: one fetcher for an area left the rest of the team at the points taken
            // before (all four points of dod_charlie take tnt, four lone carriers of ten allies were shot one by one by two axis)
            int busy = 0;

            for (const auto &other : bots) {
              if (!escort && &other != this && other.is_alive_ && other.team_ == team_ && other.dod_point_ == i && (other.dod_carry_ || other.dod_object_ >= 0)) {
                ++busy;
              }
            }

            // (an area of the side's own the objects are brought to needs no escort: the escort of the documents of dod_jagd sat in the house of the
            // British, the tanks had nobody and two axis blew them)
            if (busy >= 2) {
              if (dod::PointOwner (point) == side) {
                continue;
              }
              fetch = -1;
            }
          }
        }
      }

      // a point the bot has no way to is not a goal (the planner finds no path, and the bot stands and twitches)
      if (DodGoalFor (i, own, false, fetch) == kInvalidNodeIndex) {
        continue;
      }
      // the friends who go to the point or stand in its area now (the players too, not only the bots)
      int crowd = 0;
      int inside = 0;

      for (const auto &other : bots) {
        if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_point_ == i) {
          ++crowd;
        }
      }

      for (const auto &client : clients) {
        if (client.IsTeammate (team_, Ent ()) && dod::InPointArea (point, client.origin)) {
          ++inside;
        }
      }
      const int present = ystl::max (crowd, inside);
      const int need = point.area_need[side - 1];

      // the players the capture needs go for free, the rest are pushed to the other points; a point that needs several players and has
      // a friend waiting for them pulls the bot as the partner (alone at such a point nothing is captured)
      float score = pev->origin.distance (dod::PointCenter (point)) + static_cast<float> (ystl::max (0, present - need)) * 900.0f + rg (0.0f, 350.0f);

      if (!own && need > 1 && present > 0 && present < need) {
        score -= 900.0f;
      }

      // the point the bot went to already stays its goal: the carrier keeps it for sure, the others unless another one is much nearer
      if (i == last_point) {
        score -= dod_carry_ ? 3000.0f : 500.0f;
      }

      if (score < best_score) {
        best_score = score;
        best = i;
        cover_best = cover;
      }
    }
  }

  // an object the side has nowhere to take now (the tnt of dod_vicenza is for the walls and the doors, no point of the map takes it): the bot took it by the touch
  // at the spawn and walked at half the speed with it to the guard spots, and a launcher with it shot no breakable; it drops it (the command of the game) and goes on
  bool taken_somewhere = false;

  if (dod_carry_ && dod_object_ >= 0 && dod_object_ < objects.size<int> ()) {
    for (const auto &point : points) {
      if (!point.group.empty () && strcmp (point.group.chars (), objects[dod_object_].group.chars ()) == 0 && dod::PointCanCapture (point, side) && !dod::PointHeld (point, side)) {
        taken_somewhere = true;
        break;
      }
    }
  }

  if (dod_carry_ && (best < 0 || dod::PointHeld (points[best], side) || !taken_somewhere)) {
    IssueCommand ("dropobject");

    dod_carry_ = false;
    dod_object_ = -1;
    dod_object_pause_ = game.Time () + 30.0f;
  }

  // an object of the enemy a friend goes to fetch (one fetcher for an area): nothing else to take, the bots of the ordinary classes storm the place of the object
  // with him, three quarters of the team at most, the rest defends (the launchers of the enemy run into the stormers on their way); the one who touches it first
  // carries it, the others escort him (the documents of dod_jagd: the fetcher
  // went alone into the base of the axis and was killed there every time, nine allies stood at the guard spots of their tanks)
  if (!dod_carry_ && GuardClass (pev->playerclass) && (best < 0 || dod::PointHeld (points[best], side))) {
    int alive = 0;
    int storming = 0;

    for (const auto &other : bots) {
      if (&other != this && other.is_alive_ && other.team_ == team_) {
        ++alive;
        storming += other.dod_assault_ >= 0 ? 1 : 0;
      }
    }

    if (storming < ystl::max (1, (alive * 3 + 3) / 4)) {
      for (int i = 0; i < points.size<int> () && dod_assault_ < 0; ++i) {
        const auto &point = points[i];

        if (point.group.empty () || dod::PointHeld (point, side) || dod::PointLocked (point) || !dod::PointActive (point) || !dod::PointCanCapture (point, side)) {
          continue;
        }

        for (int k = 0; k < objects.size<int> (); ++k) {
          const auto &item = objects[k];

          if (item.owner == side || game.IsNullEntity (item.ent) || strcmp (item.group.chars (), point.group.chars ()) != 0 || dod::ObjectCarried (item)) {
            continue;
          }
          bool fetched = false;

          for (const auto &other : bots) {
            if (&other != this && other.is_alive_ && other.team_ == team_ && other.dod_object_ == k && !other.dod_carry_) {
              fetched = true;
              break;
            }
          }

          if (!fetched) {
            continue;
          }
          const int node = DodObjectGoal (k, true);

          if (node != kInvalidNodeIndex) {
            dod_point_ = i;
            dod_assault_ = k;
            dod_flank_ = 2;
            dod_via_ = -1;
            dod_goal_why_ = "assault";

            return node;
          }
        }
      }
    }
  }

  if (best < 0) {
    dod_goal_why_ = "nothing";
    return kInvalidNodeIndex;
  }
  dod_point_ = best;
  dod_defend_ = dod::PointHeld (points[best], side);
  dod_cover_ = cover_best && !dod_defend_;

  // nothing to take (the points of the enemy are closed to the side for now): the bots hold the guard spots in front of
  // the foremost point, on his way to it, and do not stand on the flags of their own (the whole team stood in crowds on its points)
  if (dod_defend_ && points[best].group.empty ()) {
    const int front = DodFrontGoal (side);

    if (front != kInvalidNodeIndex) {
      dod_goal_why_ = dod_keeper_ ? "keeper" : "front";
      return front;
    }
  }

  // the breakable the bot shoots at, the object it fetches (nobody else fetches it then)
  const bool trip = points[best].destroy >= 0 || !points[best].group.empty ();

  if (!dod_defend_) {
    // the cover of the launchers goes to their place and does not shoot the breakable (only a rocket breaks it)
    dod_destroy_ = points[best].destroy >= 0 && !dod_cover_ && DodShootsAt (points[best]) ? dod::PointDestroyTarget (points[best]) : -1;

    // a breakable blown by a charge is not shot at, it is the area of the carrier
    if (dod_destroy_ >= 0 && !dod::Destroys ()[dod_destroy_].group.empty ()) {
      dod_destroy_ = -1;
    }

    if (!points[best].group.empty () && !dod_carry_ && dod_destroy_ < 0) {
      dod_object_ = fetch_target (points[best]);
    }
  }

  // a share of the bots that have just come from the spawn goes round the shortest way: the maps have many ways, and the shortest one is
  // the central one for everybody
  if (dod_flank_ == 0) {
    dod_flank_ = 2;

    const auto *flank = dod::Flank (side, best);
    const auto &spawn = dod::SpawnCenter (side);

    // only the bot with the errand of the point (the launcher at the breakable, the fetcher, the carrier) goes straight: the whole team of a
    // point with a breakable or an object went the shortest way, and the maps of these points (dod_charlie, dod_escape, dod_jagd, dod_vicenza,
    // dod_zalec) were the ones nobody took anything on
    const bool errand = trip && ((dod_destroy_ >= 0 && DodOwnedOfRole (DodRole::Rocket) != 0) || dod_object_ >= 0 || dod_carry_);

    dod::NoteFlank (0);

    // by a spawn point of the side, not by the middle of them all: the spawns of dod_zalec move forward with the points, the middle is far
    // from every one of them and nobody went round there
    bool near_spawn = !spawn.empty () && pev->origin.distance (spawn) < 1200.0f;

    if (!near_spawn) {
      game.SearchEntities ("classname", side == 1 ? "info_player_allies" : "info_player_axis", [&] (edict_t *ent) {
        if (pev->origin.distance (ent->v.origin) < 600.0f) {
          near_spawn = true;
          return EntitySearchResult::Break;
        }
        return EntitySearchResult::Continue;
      });
    }

    if (errand) {
      dod::NoteFlank (1);
    }
    else if (!flank) {
      dod::NoteFlank (2);
    }
    else if (!near_spawn) {
      dod::NoteFlank (3);
    }
    else if (pev->origin.distance (dod::PointCenter (points[best])) <= 1500.0f) {
      dod::NoteFlank (4);
    }

    if (!errand && flank && near_spawn && pev->origin.distance (dod::PointCenter (points[best])) > 1500.0f) {
      // the team spreads over the ways: the bot takes the way the fewest teammates going to this point are on now (the shortest way counts
      // the ones that go straight), a draw is settled at random; the straight way keeps a bonus of one for a noob, who goes round less
      int load[DodFlank::kMaxWays + 1] {};

      for (const auto &other : bots) {
        if (&other == this || !other.is_alive_ || other.team_ != team_ || other.dod_point_ != best || other.dod_defend_) {
          continue;
        }
        int way = 0;

        if (other.dod_flank_ == 1) {
          for (int k = 0; k < flank->count; ++k) {
            if (other.dod_via_ == flank->via[k]) {
              way = k + 1;
              break;
            }
          }
        }
        ++load[way];
      }
      load[0] -= DodSkill () < 2 ? 1 : 0;

      int pick = 0;
      int draws = 1;

      for (int way = 1; way <= flank->count; ++way) {
        if (load[way] < load[pick]) {
          pick = way;
          draws = 1;
        }
        else if (load[way] == load[pick] && rg.chance (100 / ++draws)) {
          pick = way;
        }
      }

      dod::NoteFlank (pick > 0 ? 6 : 5);

      if (pick > 0) {
        dod_flank_ = 1;
        dod_via_ = flank->via[pick - 1];
        dod_flank_point_ = best;
        dod_flank_until_ = game.Time () + 90.0f;
      }
    }
  }

  if (dod_flank_ == 1) {
    if (dod_flank_point_ != best || game.Time () > dod_flank_until_ || !graph.Exists (dod_via_)) {
      dod_flank_ = 2;
      dod_via_ = -1;
    }
    else {
      dod_goal_why_ = "flank";
      return dod_via_;
    }
  }
  dod_goal_why_ = dod_cover_ ? "cover" : "point";
  return DodGoalFor (best, dod_defend_, true, dod_object_);
}

void Bot::DodObjectivePriority (float &attack, float &hunt, float &pickup) {
  // the control point outranks the fights: the bot does not chase the last enemy or stop for the items, and when the enemy in sight is
  // far, has not hurt the bot and the point is not far, it runs on to the point and shoots only what comes near (the shooting of the
  // far ones is given up in FireWeapons)
  const auto &points = dod::Points ();

  dod_dash_ = false;

  if (points.empty ()) {
    return;
  }
  hunt = 0.0f;

  if (pickup_type_ != Pickup::Button) {
    pickup = 0.0f;
  }

  // a machine gunner on its way to a sandbag zone (or in it, with the weapon not up yet) goes on past the far enemies that have not hurt it: the reflex of DodProne
  // would lay it down where it stands, and it would never get to the sandbags
  if (attack > 0.0f && !game.IsNullEntity (enemy_) && !IsDodMgDeployed () && DodHeldZone () != nullptr && pev->health >= pev->max_health * 0.4f &&
      game.Time () - dod_hurt_time_ >= 2.0f && enemy_->v.origin.distance (pev->origin) >= 450.0f && pev->origin.distance (DodHeldZone ()->origin) <= 1500.0f) {

    attack = 0.0f;
    dod_dash_ = true;

    return;
  }

  if (attack <= 0.0f || dod_defend_ || dod_point_ < 0 || dod_point_ >= points.size<int> () || game.IsNullEntity (enemy_)) {
    return;
  }
  const auto &point = points[dod_point_];

  if (dod::PointOwner (point) == SideOf (team_)) {
    return;
  }

  const float enemy_distance = enemy_->v.origin.distance (pev->origin);

  // the carrier goes on with its object however far its area is (it walks at half the speed with it, a fight at every enemy in sight on the long way of
  // dod_escape killed every carrier on the middle of the map); it fights the near ones only, and the one that has just hurt it from close by; so does the
  // launcher on its way to the breakable it is to shoot, far from it still (the only launcher of the axis on dod_vicenza fought the whole round in the
  // middle of the map and the jeeps stood)
  const bool to_breakable = dod_destroy_ >= 0 && dod_destroy_ < dod::Destroys ().size<int> () &&
    pev->origin.distance (dod::DestroyCenter (dod::Destroys ()[dod_destroy_])) > 1200.0f;

  if (dod_carry_ || to_breakable) {
    if (enemy_distance < 320.0f || (game.Time () - dod_hurt_time_ < 2.0f && enemy_distance < 900.0f)) {
      return;
    }
    attack = 0.0f;
    dod_dash_ = true;

    return;
  }

  // a hurt bot fights back or runs for cover instead
  if (pev->health < pev->max_health * 0.4f || game.Time () - dod_hurt_time_ < 2.0f) {
    return;
  }

  if (enemy_distance < 320.0f || pev->origin.distance (dod::PointCenter (point)) > 1500.0f) {
    return;
  }
  attack = 0.0f;
  dod_dash_ = true;
}

bool Bot::DodPointTaken () {
  const auto &points = dod::Points ();

  if (dod_point_ < 0 || dod_point_ >= points.size<int> ()) {
    dod_point_ = -1;
    return false;
  }

  // the hold of a point that was not the team's ends with the capture, the defense of an own point ends with the time
  if (!dod_defend_ && dod::PointOwner (points[dod_point_]) == SideOf (team_)) {
    dod_point_ = -1;
    return true;
  }
  return false;
}

bool Bot::DodObjectiveReached () {
  // the node of the flank route is reached: from here the bot goes to the point
  if (dod_flank_ == 1) {
    dod_flank_ = 2;
    dod_via_ = -1;

    return false;
  }

  const auto &objects = dod::Objects ();

  auto hold_here = [&] (float seconds) {
    StartTask (TaskId::Camp, TaskPri::kCamp, kInvalidNodeIndex, game.Time () + seconds, true);

    camp_buttons_ = 0;
    aim_flags_ |= AimFlags::Camp;
    camp_direction_ = 0;
    move_to_goal_ = false;
    check_terrain_ = false;

    move_speed_ = 0.0f;
    strafe_speed_ = 0.0f;

    return true;
  };

  // an order of a player: the bot is where it was told to be; it stays with the player for a few seconds at a time (it goes after him when he moves on, DodOrderTick), the other
  // orders keep it there until they end
  if (dod_order_ != DodOrder::None) {
    const float left = ystl::max (2.0f, dod_order_until_ - game.Time ());

    return hold_here (dod_order_ == DodOrder::Follow ? rg (2.0f, 4.0f) : ystl::min (left, 30.0f));
  }

  // the carrier the bot goes with: it waits for him a moment, and goes on when he moves on (DodEscortTick)
  if (!game.IsNullEntity (dod_escort_)) {
    return hold_here (rg (1.5f, 3.0f));
  }

  // a spot of the annotation: the bot sits there for a while, and picks another one after it
  if (dod_spot_ >= 0) {
    dod_spot_last_ = dod_spot_;
    dod_zone_time_ = game.Time ();
    dod_zone_flags_ = 0;

    if (DodHeldZone () != nullptr) {
      dod::NoteZone (DodZoneEvent::Arrived);
    }
    return hold_here (rg (40.0f, 80.0f));
  }

  // the dropped object of the side: the bot walks onto it (DodObjectStep) and the touch sends it home
  if (dod_recover_) {
    if (dod_object_ >= 0 && dod_object_ < objects.size<int> () && dod::ObjectDropped (objects[dod_object_])) {
      return hold_here (6.0f);
    }
    dod_recover_ = false;
    dod_object_ = -1;

    return false;
  }

  if (dod_point_ < 0 || DodPointTaken ()) {
    return false;
  }

  // the object is taken by the touch of its place (it has no size): the bot walks onto it and waits there; when the touch does not take it, another bot gets its turn
  // and this one tries again a while later
  if (dod_object_ >= 0 && dod_object_ < objects.size<int> () && !dod_carry_ && !dod_defend_) {
    dod_object_pause_ = game.Time () + 6.0f + 15.0f;

    return hold_here (6.0f);
  }

  // at a point of the enemy: a point that needs more people than are here is a call for backup (the nearest free bots come), and a point with nothing in view is a call that the
  // area is clear, the way a player does it
  if (!dod_defend_ && dod_point_ >= 0) {
    const auto &points = dod::Points ();
    const auto &point = points[dod_point_];

    const float now = game.Time ();
    const int side = SideOf (team_);

    int inside = 0;

    for (const auto &client : clients) {
      if (client.IsUsedAndAlive () && client.IsTeammate (team_, Ent ()) && dod::InPointArea (point, client.origin)) {
        ++inside;
      }
    }

    if (inside < point.area_need[side - 1] && now - dod_backup_call_time_ > 20.0f) {
      dod_backup_call_time_ = now;

      DodVoice ("voice_backup", 1.0f, false);
      bots.CallBackup (this);
    }
    else if (game.IsNullEntity (enemy_) && !has_flag (states_, Sense::SeeingEnemy | Sense::SuspectEnemy) && now - dod_hurt_time_ > 5.0f) {
      DodVoice ("voice_areaclear", 6.0f, false);
    }
  }

  // a carrier at a breakable blown by a charge: the server takes the charge when the player touches the brush of the breakable (BreakTouch),
  // standing over it is not enough (the bridge of dod_escape is the rails and the beams, the road between them is the world); the bot walks
  // into the nearest surface of it
  if (dod_carry_ && !dod_defend_ && dod_point_ >= 0) {
    const auto &point = dod::Points ()[dod_point_];

    if (((point.destroy >= 0 && !dod::Destroys ()[point.destroy].group.empty ()) || dod::GateStands (point)) && !game.IsNullEntity (point.area)) {
      float best = kInfiniteDistance;

      for (int k = 0; k < 17; ++k) {
        const ystl::Vector dir = k < 16 ? ystl::Vector { 0.0f, static_cast<float> (k) * 22.5f, 0.0f }.forward () : ystl::Vector { 0.0f, 0.0f, -1.0f };
        const ystl::Vector end = pev->origin + dir * 220.0f;

        Trace::Result tr {};
        trace.Model (pev->origin, end, human_hull, point.area, &tr);

        if (tr.fraction < 1.0f) {
          const float distance = 220.0f * tr.fraction;

          if (distance < best) {
            best = distance;
            dod_plant_at_ = pev->origin + dir * (distance + 24.0f);
          }
        }
      }

      if (best < kInfiniteDistance) {
        dod_plant_until_ = game.Time () + 6.0f;
        return hold_here (6.0f);
      }
    }
  }

  // a carrier holds the area of its point only (a way that ended short of it is walked again)
  if (dod_carry_ && !dod_defend_ && dod_point_ >= 0 && !game.IsNullEntity (dod::Points ()[dod_point_].area) && !dod::InPointArea (dod::Points ()[dod_point_], pev->origin)) {
    return false;
  }

  // standing in the area is the capture (the server counts the players inside), the bot holds the place and fights from it
  return hold_here (dod_defend_ ? rg (15.0f, 30.0f) : rg (25.0f, 45.0f));
}

ystl::String Bot::DodPurpose () {
  // what the bot is after, for the report of the turns
  const char *purpose = "no point";

  if (dod_order_ != DodOrder::None) {
    purpose = "order";
  }
  else if (dod_carry_) {
    purpose = "carry";
  }
  else if (!game.IsNullEntity (dod_escort_)) {
    purpose = "escort";
  }
  else if (dod_recover_) {
    purpose = "recover";
  }
  else if (dod_spot_ >= 0) {
    purpose = "spot";
  }
  else if (dod_flank_ == 1) {
    purpose = "flank";
  }
  else if (dod_rescue_ >= 0) {
    purpose = "rescue";
  }
  else if (dod_keeper_) {
    purpose = "keep";
  }
  else if (dod_assault_ >= 0) {
    purpose = "assault";
  }
  else if (dod_point_ >= 0) {
    purpose = dod_defend_ ? "defend" : (dod_object_ >= 0 ? "fetch" : (dod_destroy_ >= 0 ? "destroy" : "capture"));
  }
  ystl::String text {};
  text.assignf ("%s %s", TaskName (GetTaskId ()).chars (), purpose);

  if (dod_point_ >= 0) {
    text.appendf (" %d", dod_point_);
  }
  return text;
}

void Bot::DodTrackTurns () {
  // the goal the bot walks to has changed: when the bot was well on its way, far from the old goal, and the new one lies behind it, that is a turn back
  if (!is_alive_) {
    dod_trip_goal_ = kInvalidNodeIndex;
    dod_trip_before_ = kInvalidNodeIndex;
    return;
  }
  const int goal = Task ()->data;

  // a task that has no goal of its own (a fight, a pause) does not end the trip
  if (!graph.Exists (goal) || goal == dod_trip_goal_) {
    return;
  }
  const ystl::String purpose = DodPurpose ();

  dod::NoteTrip ();

  if (graph.Exists (dod_trip_goal_)) {
    const auto &old_goal = graph[dod_trip_goal_].origin;
    const auto &new_goal = graph[goal].origin;

    const float walked = pev->origin.distance2d (dod_trip_from_);
    const float left = pev->origin.distance2d (old_goal);

    const ystl::Vector to_old = (old_goal - pev->origin).normalize2d ();
    const ystl::Vector to_new = (new_goal - pev->origin).normalize2d ();

    if (walked > 500.0f && left > 400.0f && pev->origin.distance2d (new_goal) > 400.0f && (to_old | to_new) < -0.25f) {
      ystl::String kind {};
      kind.assignf ("%s -> %s%s", dod_trip_purpose_.chars (), purpose.chars (), has_flag (states_, Sense::SeeingEnemy) ? " (enemy in sight)" : "");

      dod::NoteTurn (kind, pev->origin, pev->netname.chars ());
    }
  }
  // a shuttle: the bot came to the old goal and is sent back to where it had come from (the goal before the last one), far away
  if (graph.Exists (dod_trip_goal_) && graph.Exists (dod_trip_before_) && pev->origin.distance2d (graph[dod_trip_goal_].origin) < 400.0f) {
    const auto &before = graph[dod_trip_before_].origin;

    if (before.distance2d (graph[goal].origin) < 350.0f && before.distance2d (graph[dod_trip_goal_].origin) > 900.0f) {
      ystl::String kind {};
      kind.assignf ("shuttle: %s -> %s -> %s", dod_trip_before_purpose_.chars (), dod_trip_purpose_.chars (), purpose.chars ());

      dod::NoteTurn (kind, pev->origin, pev->netname.chars ());
    }
  }
  dod_trip_before_ = dod_trip_goal_;
  dod_trip_before_purpose_ = dod_trip_purpose_;

  dod_trip_goal_ = goal;
  dod_trip_from_ = pev->origin;
  dod_trip_purpose_ = purpose;
}

void Bot::DodTrackProgress () {
  // a bot that walks (the normal task or a move to a node, no enemy in sight, not frozen at the round start) and has not moved 48 units for five seconds is stuck:
  // the stand is written down against the link of the graph it was on, the report lists the worst links
  const float now = game.Time ();

  // the second sign: the node the bot walks to does not change for ten seconds; a bot that cannot get to it runs into the wall, jumps at it and goes back and forth
  // round it, more than 48 units, and the first sign never saw it
  if (current_node_index_ != dod_node_mark_ || !is_alive_) {
    dod_node_mark_ = current_node_index_;
    dod_node_mark_time_ = now;
    dod_jumped_ = false;
  }

  if ((pev->button | pev->oldbuttons) & IN_JUMP) {
    dod_jumped_ = true;
  }

  // (a machine gun on the bipod or on the sandbags holds the player still: that is no stand)
  if (!is_alive_ || pev->maxspeed < 10.0f || IsDodMgDeployed ()) {
    dod_mark_ = pev->origin;
    dod_mark_time_ = now;
    dod_node_mark_time_ = now;
    dod_idle_ = 0.0f;
    dod_idle_noted_ = false;

    return;
  }
  const bool moved = pev->origin.distance (dod_mark_) > 48.0f;

  if (moved) {
    dod_mark_ = pev->origin;
    dod_mark_time_ = now;
  }
  const auto task = GetTaskId ();
  // (and the bot means to move: a bot that ducks and waits on its way out of fear is not stuck)
  const bool walking = (task == TaskId::Normal || task == TaskId::MoveTo) && !has_flag (states_, Sense::SeeingEnemy) && dod_gren_state_ == 0 &&
                       (ystl::abs (move_speed_) > 10.0f || ystl::abs (strafe_speed_) > 10.0f);

  // standing on purpose (holding a place, a fight, a pause) restarts the clocks
  if (!walking) {
    dod_mark_time_ = now;
    dod_node_mark_time_ = now;
    dod_idle_ = 0.0f;

    return;
  }
  // (the clock of the node counts from its fifth second, both signs are written down at five seconds of the stand)
  const float still = now - dod_mark_time_;
  const float lost = now - dod_node_mark_time_ - 5.0f;

  dod_idle_ = ystl::max (still, lost);

  // a bot knocked off its way (by a fight, by the friends it gave way to) into a pocket the graph does not go into goes straight at its node behind the wall
  // and stands there (the low niche and the steep rubble of dod_flash, "no link" in the report): after eight seconds, and every six more, the way is made
  // again from the nearest node the bot really walks to
  if (dod_idle_ > 8.0f && now >= dod_reroute_at_ && !IsOnLadder ()) {
    dod_reroute_at_ = now + 6.0f;

    const int own = FindNearestNode ();
    const int goal = Task ()->data;

    if (graph.Exists (own) && own != current_node_index_) {
      ChangeNodeIndex (own);

      if (graph.Exists (goal) && goal != own) {
        FindPath (own, goal, path_type_);
      }
    }
  }

  // a still bot whose body is in the solid cannot move at all, the game holds it there: a brush model can have a clip hull of a crouching player that is solid
  // where the one of a standing player is free (the truck of dod_vicenza, the sandbags of dod_caen), the rubble the church of dod_zalec falls into comes on
  // the players by its wall (the top of the pile is 60 units over them); it is moved to the nearest free place, the standing body 18 units up first (as the
  // game stands a ducked player up), then up to 64 units up and 32 aside. A ducked bot off the ground in a crevice it cannot stand up in (the game stands
  // a player up in the air at the same height, there the standing body is in the solid: the bevel by the plate of dod_chemille, the rocks of dod_switch)
  // is stood up 18 units higher the same way; a standing bot off the ground with no speed rests on faces too steep to stand on (a pocket in the bank of
  // the river of dod_saints) and is moved out of it to the nearest free place toward its way, within 32 units aside and 18 up
  if (still > 3.0f && now >= dod_solid_check_ && !IsOnLadder ()) {
    dod_solid_check_ = now + 1.0f;

    const bool ducked = (pev->flags & FL_DUCKING) != 0;
    const auto body = ducked ? head_hull : human_hull;

    const auto free_at = [&] (const ystl::Vector &at, int hull) {
      Trace::Result tr {};
      trace.Hull (at, at, TraceIgnore::Monsters, hull, Ent (), &tr);

      return !tr.start_solid && !tr.all_solid;
    };
    const auto stand = pev->origin + ystl::Vector (0.0f, 0.0f, 18.0f);

    const bool in_solid = !free_at (pev->origin, body);
    const bool resting = !IsOnFloor () && !IsInWater () && pev->velocity.length_sq () < ystl::sqrf (20.0f);
    const bool in_crevice = !in_solid && ducked && resting && !free_at (pev->origin, human_hull);
    const bool in_pocket = !in_solid && !ducked && resting;

    if (in_solid || in_crevice || in_pocket) {
      bool found = false;
      bool stood = false;
      ystl::Vector to {};

      if (ducked && free_at (stand, human_hull)) {
        to = stand;
        found = stood = true;
      }

      for (float up = 0.0f; in_solid && !found && up <= 64.0f; up += 6.0f) {
        for (float off = 0.0f; !found && off <= 32.0f; off += 8.0f) {
          for (int k = 0; k < (off > 0.0f ? 8 : 1) && !found; ++k) {
            const float a = ystl::deg2rad (static_cast<float> (k) * 45.0f);
            const auto at = pev->origin + ystl::Vector (ystl::cosf (a) * off, ystl::sinf (a) * off, up);

            if (free_at (at, body)) {
              to = at;
              found = true;
            }
          }
        }
      }

      // (the directions nearest to the way first, the farthest place first: 8 units put the bot in the bank of dod_saints on the side of the bump
      // that closes the pocket, it slid back into it over and over)
      const float toward = ystl::rad2deg (ystl::atan2f (dest_origin_.y - pev->origin.y, dest_origin_.x - pev->origin.x));

      for (float off = 32.0f; in_pocket && !found && off >= 8.0f; off -= 8.0f) {
        for (int k = 0; k < 8 && !found; ++k) {
          const float a = ystl::deg2rad (toward + static_cast<float> ((k + 1) / 2) * 45.0f * (k % 2 ? 1.0f : -1.0f));

          for (float up = 0.0f; !found && up <= 18.0f; up += 6.0f) {
            const auto at = pev->origin + ystl::Vector (ystl::cosf (a) * off, ystl::sinf (a) * off, up);

            if (free_at (at, human_hull)) {
              to = at;
              found = true;
            }
          }
        }
      }

      if (found) {
        dod::NoteUnduck (pev->origin);
        engfuncs.pfnSetOrigin (Ent (), to);

        // (the stand up of the game, PM_UnDuck: the eyes of a standing player are 22 units over the center)
        if (stood) {
          pev->flags &= ~FL_DUCKING;
          pev->bInDuck = 0;
          pev->flDuckTime = 0;
          pev->view_ofs.z = 22.0f;
        }
        // (the clocks of the stand go on: a bot that comes back to the same place is still given up by the last resort)
        pev->velocity.clear ();

        return;
      }
    }
  }

  // the last resort: a bot that has meant to walk and stood within 48 units for 45 seconds, with every way out above tried, is wedged in
  // the map (the foot of the rubble of the allies of dod_vicenza: in the solid when it stands, for three minutes; the launcher of the axis
  // on the truck of dod_vicenza: the axis had nobody to blow the jeeps) and gives up its life, as a player would; a carrier keeps its object
  if (still > 45.0f && !dod_carry_ && game.Time () > dod_last_resort_) {
    dod_last_resort_ = game.Time () + 60.0f;
    dod::NoteLastResort (pev->origin);
    MDLL_ClientKill (Ent ());

    return;
  }

  // a stand is written down once: a bot held in one place that picks the next node over and over (the node changes, the place does not) is one stand, not one for every pick
  if (dod_idle_ <= 5.0f) {
    dod_idle_noted_ = false;
  }

  if (dod_idle_ > 5.0f && !dod_idle_noted_) {
    dod_idle_noted_ = true;

    // what the bot does at the stand: a link walked crouching is stood on when the bot does not duck; a bot that moves round the place and jumps is told apart
    char state[320] {};
    int used = snprintf (state, sizeof (state), "%s%s, %s%s, duck key %s, %s, speed %.0f, stance %d, node to %s", still >= lost ? "stands" : "moves round, no node reached",
      dod_jumped_ ? " and jumps" : "", (pev->flags & FL_DUCKING) ? "ducked" : "standing", IsOnFloor () ? "" : " off the ground",
      ((pev->button | pev->oldbuttons) & IN_DUCK) ? "down" : "up", dod_sprint_ ? "sprint" : "run", static_cast<double> (move_speed_), pev->iuser3,
      graph.Exists (current_node_index_) && has_flag (graph[current_node_index_].flags, NodeFlag::Crouch) ? "crouch" : "plain");

    // on a ladder the climb is made by the keys and the angles of the move (PM_LadderMove): what the bot sent
    if (IsOnLadder () && used > 0 && used < static_cast<int> (sizeof (state))) {
      snprintf (state + used, sizeof (state) - static_cast<size_t> (used), "; LADDER dir %s, dest %.0f %.0f %.0f, sent %.0f %.0f side %d, view %.0f %.0f, keys %s%s%s%s, vel z %.0f, task %s",
        ladder_dir_ == LadderDir::Up ? "up" : "down", static_cast<double> (dest_origin_.x), static_cast<double> (dest_origin_.y),
        static_cast<double> (dest_origin_.z), static_cast<double> (dod_ladder_sent_.x), static_cast<double> (dod_ladder_sent_.y), dod_ladder_strafe_, static_cast<double> (pev->v_angle.x),
        static_cast<double> (pev->v_angle.y), (pev->oldbuttons & IN_FORWARD) ? "F" : "", (pev->oldbuttons & IN_BACK) ? "B" : "", (pev->oldbuttons & IN_JUMP) ? "J" : "",
        (pev->oldbuttons & IN_DUCK) ? "D" : "", static_cast<double> (pev->velocity.z), TaskName (GetTaskId ()).chars ());
    }

    dod::NoteStuck (previous_nodes_[0], current_node_index_, pev->origin, chosen_goal_index_, state);
  }
}

void Bot::DodTrackObjects () {
  // the object that stops being drawn is in the hands of the player who touched it (UpdateObjects finds him): the bot that took it, even one by chance on the way or from
  // the hands of a player who dropped it, carries it to the area of its group, and the bot that lost it (killed, dropped) chooses the goal again
  const auto &objects = dod::Objects ();

  if (objects.empty () || !is_alive_) {
    return;
  }
  dod::UpdateObjects ();

  const int me = game.IndexOfEntity (Ent ());

  // the carrier is a guess (the nearest player when the object stopped being drawn): a carrier that stands in the area of its point long past the time of
  // the capture and the point does not change carries nothing (the tnt of dod_charlie is hidden at home after the blast, four allies stood at the gun with
  // the tnt they had not got for minutes); the object is not its any more
  if (dod_carry_ && dod_point_ >= 0 && dod_point_ < dod::Points ().size<int> () && dod::InPointArea (dod::Points ()[dod_point_], pev->origin) &&
      !dod::PointHeld (dod::Points ()[dod_point_], SideOf (team_))) {
    if (dod_carry_inside_ <= 0.0f) {
      dod_carry_inside_ = game.Time ();
    }
    else if (game.Time () - dod_carry_inside_ > static_cast<float> (dod::Points ()[dod_point_].area_time) + 8.0f) {
      dod::ForgetCarrier (dod_object_);
      dod_carry_inside_ = 0.0f;
      dod_object_pause_ = game.Time () + 30.0f;
    }
  }
  else {
    dod_carry_inside_ = 0.0f;
  }
  int held = -1;

  for (int k = 0; k < objects.size<int> (); ++k) {
    if (dod::ObjectCarrier (k) == me) {
      held = k;
      break;
    }
  }

  if (held >= 0 && !dod_carry_) {
    dod_carry_ = true;
    dod_object_ = held;
    dod_recover_ = false;
  }
  else if (held < 0 && dod_carry_) {
    dod_carry_ = false;
    dod_object_ = -1;
  }
  else {
    return;
  }

  // the goal chosen before is dropped: the hold at the object ends, the way to another goal starts over
  if (GetTaskId () == TaskId::Camp) {
    CompleteTask ();
  }
  else if (GetTaskId () == TaskId::Normal) {
    ClearSearchNodes ();

    Task ()->data = kInvalidNodeIndex;
    prev_goal_index_ = kInvalidNodeIndex;
  }
}

bool Bot::DodObjectStep () {
  // an object has no size, the player takes it with the box he stands in (16 units round the center): the last steps from the node go straight to its place
  const auto &objects = dod::Objects ();

  if (dod_carry_ || dod_object_ < 0 || dod_object_ >= objects.size<int> ()) {
    return false;
  }
  const auto &object = objects[dod_object_];

  if (game.IsNullEntity (object.ent) || dod::ObjectCarried (object)) {
    return false;
  }

  // the dropped object of the side is home again
  if (dod_recover_ && !dod::ObjectDropped (object)) {
    dod_recover_ = false;
    dod_object_ = -1;

    CompleteTask ();
    return true;
  }
  const float flat = pev->origin.distance2d (object.ent->v.origin);

  if (flat < 8.0f || flat > 200.0f) {
    return false; // on it (the touch takes it) or too far from the node for a straight walk: the hold goes on
  }
  dest_origin_ = object.ent->v.origin;

  aim_flags_ |= AimFlags::Nav;
  move_to_goal_ = false;
  check_terrain_ = false;

  nav_timer_.start ();

  move_speed_ = GetShiftSpeed ();
  strafe_speed_ = 0.0f;

  return true;
}

bool Bot::DodZoneStep () {
  // the bot holds a sandbag zone: it keeps its face along the yaw of the trigger (the server takes the zone only when the player looks within the range of the yaw), and
  // the weapon is set up by DodProne as soon as the zone is taken; a bot that is not in the zone after a few seconds (the node it stopped at is outside the box, the
  // weapon in its hands is not a machine gun) gives the zone up, another spot is chosen
  const auto *zone = DodHeldZone ();

  if (!zone) {
    return false;
  }
  const float now = game.Time ();
  const float radians = ystl::deg2rad (static_cast<float> (zone->yaw));
  const ystl::Vector face = GetEyesPos () + ystl::Vector (ystl::cosf (radians), ystl::sinf (radians), 0.0f) * 600.0f;

  // the server takes the zone for a machine gun in the hands only: a pistol or a knife is put away for the gun
  const auto *held = dod::FindWeapon (dod_weapon_, pev->playerclass);

  if (!(held && held->role == DodRole::Machinegun)) {
    const int gun = DodOwnedOfRole (DodRole::Machinegun);

    if (gun != 0 && !last_weapon_switch_timer_.less_than (1.2f)) {
      SelectDodWeapon (gun);
    }
  }

  // the server does not take the zone from a ducking player: the duck is let go
  pev->button &= ~IN_DUCK;
  duck_timer_.invalidate ();

  const bool taken = ystl::fequal (pev->vuser1.x, kDodSandbagZone);
  const bool deployed = IsDodMgDeployed ();

  // the zone is taken (or the weapon is already on the sandbags): the bot holds the place and the face
  if (taken || deployed) {
    if (taken && !(dod_zone_flags_ & 1)) {
      dod_zone_flags_ |= 1;
      dod::NoteZone (DodZoneEvent::Taken);
    }

    if (deployed && !(dod_zone_flags_ & 2)) {
      dod_zone_flags_ |= 2;
      dod::NoteZone (DodZoneEvent::Deployed);
    }
    look_at_safe_ = face;
    dod_zone_time_ = now;

    return false;
  }

  // the zone is not taken in eight seconds (the way to the box is blocked, the weapon is not a machine gun, the face does not turn): another spot is chosen, and the
  // report says what was wrong
  if (now - dod_zone_time_ > 8.0f) {
    float delta = ystl::abs (pev->angles.y - static_cast<float> (zone->yaw));

    while (delta > 360.0f) {
      delta -= 360.0f;
    }

    if (delta > 180.0f) {
      delta = 360.0f - delta;
    }
    auto why = DodZoneEvent::Other;

    if (!dod::InSandbagBox (*zone, pev->origin)) {
      why = DodZoneEvent::Outside;
    }
    else if ((pev->flags & FL_DUCKING) != 0) {
      why = DodZoneEvent::Ducking;
    }
    else if (!(held && held->role == DodRole::Machinegun)) {
      why = DodZoneEvent::Weapon;
    }
    else if (delta > static_cast<float> (zone->range)) {
      why = DodZoneEvent::Turn;
    }
    dod::NoteZone (why);

    dod_zone_time_ = now;
    CompleteTask ();

    return true;
  }

  // the bot stopped short of the place: the last steps go straight to it (the node was chosen so that a standing player walks from it to the place); the zone is taken
  // only when the player looks within the range of the yaw, so the face turns after the bot is there
  if (zone->stand.distance2d (pev->origin) > 12.0f && !dod::InSandbagBox (*zone, pev->origin)) {
    dest_origin_ = ystl::Vector (zone->stand.x, zone->stand.y, pev->origin.z);

    aim_flags_ |= AimFlags::Nav;
    move_to_goal_ = false;
    check_terrain_ = false;

    nav_timer_.start ();

    move_speed_ = GetShiftSpeed ();
    strafe_speed_ = 0.0f;

    return true;
  }

  // in the box, standing still, the face goes along the yaw of the zone at once (an enemy far away does not turn it: the weapon is set up first, and it turns freely after)
  look_at_safe_ = face;

  if (game.IsNullEntity (enemy_) || enemy_->v.origin.distance (pev->origin) >= 450.0f) {
    aim_flags_ |= AimFlags::Override;
  }
  move_speed_ = 0.0f;
  strafe_speed_ = 0.0f;

  return false;
}

bool Bot::DodDestroyStep () {
  // the bot that came to the place to shoot a breakable from aims at the middle of it and fires (the launcher is raised and fired by FireWeapons like at an enemy)
  const auto &destroys = dod::Destroys ();

  if (dod_destroy_ < 0 || dod_destroy_ >= destroys.size<int> ()) {
    return false;
  }
  const auto &destroy = destroys[dod_destroy_];

  if (!dod::DestroyAlive (destroy)) {
    dod_destroy_ = -1;

    return false;
  }

  // no launcher in the hands of the bot: nothing to do here
  if (DodOwnedOfRole (DodRole::Rocket) == 0) {
    dod_destroy_ = -1;
    dod_destroy_pause_ = game.Time () + 30.0f;

    return false;
  }
  auto center = dod::DestroyCenter (destroy);

  // the matches of the tests tell what the launcher does at the breakable (yb_dod_report_interval)
  auto note = [&] (const char *what) {
    if (cv_dod_report_interval.As<float> () > 0.0f && game.Time () > dod_destroy_log_) {
      dod_destroy_log_ = game.Time () + 4.0f;
      ctrl.Msg ("Bot %s at breakable %d: %s, from %.0f %.0f %.0f, %.0f units, view dot %.2f, weapon %d, clip %d, buttons %d, health of it %.0f.",
                pev->netname.chars (), dod_destroy_, what, pev->origin.x, pev->origin.y, pev->origin.z, pev->origin.distance (center),
                util.ViewDot (Ent (), center), dod_weapon_, GetAmmoInClip (), pev->button, destroy.ent->v.health);
    }
  };

  // the bot holds a place elsewhere (it waits on the way, it fights from a corner): the breakable is shot from the places in reach of it only,
  // a miss of the sight far from them is no reason to leave it (the launcher went home and back across dod_jagd for it)
  if (pev->origin.distance (center) > 900.0f) {
    note ("far");
    return false;
  }

  Trace::Result tr {};

  // the upper half of the breakable first: the hull of a tank of dod_jagd sits low, its center is a few units over the ground and a rocket
  // aimed there hits the ground in front of it
  const ystl::Vector upper { center.x, center.y, center.z + (destroy.ent->v.absmax.z - center.z) * 0.5f };
  trace.Line (GetEyesPos (), upper, TraceIgnore::Monsters, Ent (), &tr);

  if (dod::HitsDestroy (destroy, tr.hit)) {
    center = upper;
  }
  else {
    trace.Line (GetEyesPos (), center, TraceIgnore::Monsters, Ent (), &tr);
  }

  // the center of a big breakable may be hidden (the bridge of dod_escape under the road): its top is aimed at then
  if (!dod::HitsDestroy (destroy, tr.hit)) {
    const ystl::Vector top { center.x, center.y, destroy.ent->v.absmax.z - 2.0f };

    trace.Line (GetEyesPos (), top, TraceIgnore::Monsters, Ent (), &tr);

    if (dod::HitsDestroy (destroy, tr.hit)) {
      center = top;
    }
  }

  // something stands in the way of the rocket: this place is left for a while and another one is chosen; with no place left the breakable is
  // left alone for a while
  if (!dod::HitsDestroy (destroy, tr.hit)) {
    const float now = game.Time ();

    note (game.IsNullEntity (tr.hit) ? "blocked by the world" : tr.hit->v.classname.chars ());

    if (now >= dod_destroy_blocked_until_) {
      for (auto &node : dod_destroy_blocked_) {
        node = -1;
      }
    }
    dod_destroy_blocked_until_ = now + 60.0f;

    const int here = graph.Exists (current_node_index_) ? current_node_index_ : FindNearestNode ();
    bool stored = false;

    for (auto &node : dod_destroy_blocked_) {
      if (node == -1 || node == here) {
        node = here;
        stored = true;
        break;
      }
    }

    if (!stored) {
      dod_destroy_blocked_[rg (0, 3)] = here;
    }
    const int target = dod_destroy_;
    dod_destroy_ = -1;

    if (DodDestroyGoal (target, false) == kInvalidNodeIndex) {
      dod_destroy_pause_ = now + 15.0f;
    }
    return false;
  }
  aim_flags_ |= AimFlags::Override;
  look_at_safe_ = center;
  look_at_ = center;
  dod_destroy_aim_ = game.Time ();

  move_to_goal_ = false;
  check_terrain_ = false;

  nav_timer_.start ();
  time_camping_ = game.Time ();

  move_speed_ = 0.0f;
  strafe_speed_ = 0.0f;

  // a rocket flies straight: it is fired when the aim is on the breakable (0.96 was 16 degrees off, the low hull of a tank was missed), or when the line of the view
  // runs into the breakable away from its top and bottom edges (a tank at 500 units is 15 degrees wide: the bot aimed for the center to 6 degrees and was shot meanwhile)
  bool on_target = util.ViewDot (Ent (), center) >= 0.995f;

  if (!on_target) {
    const auto eyes = GetEyesPos ();
    Trace::Result view {};

    trace.Line (eyes, eyes + pev->v_angle.forward () * (eyes.distance (center) + 128.0f), TraceIgnore::Monsters, Ent (), &view);

    on_target = dod::HitsDestroy (destroy, view.hit) && view.end_pos.z > destroy.ent->v.absmin.z + 12.0f && view.end_pos.z < destroy.ent->v.absmax.z - 12.0f;
  }

  if (on_target) {
    wants_to_fire_ = true;
    shoot_time_ = game.Time ();

    note ("fires");
  }
  else {
    note ("aims");
  }
  return true;
}

} // namespace bot
