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
  int time { 1 };
  int need[2] { 1, 1 };
  bool can[2] { true, true };
};

ystl::Array<DodPoint> g_points {};
ystl::Array<DodPoint> g_pending_points {};
ystl::Array<DodAreaDef> g_pending_areas {};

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

// 1 allies, 2 axis: the number the server uses for the teams, the allies are the ct side of the bot
int SideOf (Team team) {
  return team == Team::CT ? 1 : 2;
}

ystl::Array<DodSpot> g_spots {};
int g_spots_nodes = -1; // the number of the nodes of the graph the spots were bound to

constexpr int kMaxGuardPoints = 32;

int g_guards[2][kMaxGuardPoints] {}; // the entity index of the bot that guards the point of the side, 0 for nobody
float g_guards_time = 0.0f;

// an ordinary class with no task of its own: the snipers and the launchers are not guards
bool GuardClass (int playerclass) {
  const auto *entry = dod::FindClass (playerclass);

  return entry && (entry->role == DodClassRole::Rifle || entry->role == DodClassRole::Smg);
}

ystl::Vector g_spawns[2] {};
ystl::Array<DodFlank> g_flanks {};
bool g_flanks_ready = false;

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

  ystl::Array<float> zone {};

  for (int node = 0; node < graph.Length (); ++node) {
    float cost = 1.0f;

    for (const auto &onway : shortest) {
      if (Distance2d (graph[node].origin, graph[onway].origin) < kRadius) {
        cost = 4.0f;
        break;
      }
    }
    zone.push (cost);
  }

  if (!ShortestWay (from, to, &zone, other)) {
    return;
  }
  const float ratio = WayLength (other) / ystl::max (1.0f, WayLength (shortest));

  float sum = 0.0f;
  float farthest = 0.0f;
  int via = -1;

  for (const auto &node : other) {
    float nearest = kInfiniteDistance;

    for (const auto &onway : shortest) {
      nearest = ystl::min (nearest, Distance2d (graph[node].origin, graph[onway].origin));
    }
    sum += nearest;

    if (nearest > farthest) {
      farthest = nearest;
      via = node;
    }
  }
  const float spread = sum / static_cast<float> (other.size ());

  // a real way round: not much longer than the shortest one, and away from it, not a row of nodes aside
  if (ratio >= 1.05f && ratio <= 1.7f && spread >= 180.0f) {
    flank.via = via;
    flank.ratio = ratio;
    flank.spread = spread;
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
    else if (key == "targetname") {
      def->target_name.assign (value);
    }
    else if (key == "point_allies_model") {
      def->model[0].assign (value);
    }
    else if (key == "point_axis_model") {
      def->model[1].assign (value);
    }
    else if (key == "point_allies_model_bodygroup") {
      def->body[0] = atoi (kvd->szValue);
    }
    else if (key == "point_axis_model_bodygroup") {
      def->body[1] = atoi (kvd->szValue);
    }
    else if (key == "point_can_allies_touch") {
      def->can_touch[0] = atoi (kvd->szValue) != 0;
    }
    else if (key == "point_can_axis_touch") {
      def->can_touch[1] = atoi (kvd->szValue) != 0;
    }
  }
  else if (classname == "dod_capture_area") {
    auto *def = FindDef (g_pending_areas, ent);

    if (key == "target") {
      def->target.assign (value);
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
  }
}

void dod::BuildObjectives () {
  g_points.clear ();
  g_flanks.clear ();
  g_flanks_ready = false;

  for (auto &side : g_guards) {
    for (auto &guard : side) {
      guard = 0;
    }
  }
  g_guards_time = 0.0f;
  LoadSpots ();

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

      for (int side = 0; side < 2; ++side) {
        point.area_need[side] = ystl::max (1, area.need[side]);
        point.area_can[side] = area.can[side];
      }
      break;
    }
  }
  g_pending_points.clear ();
  g_pending_areas.clear ();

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
    if (!game.IsNullEntity (point.area)) {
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

int dod::PointOwner (const DodPoint &point) {
  if (game.IsNullEntity (point.ent)) {
    return 0;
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

bool dod::PointCanCapture (const DodPoint &point, int side) {
  return point.can_touch[side - 1] && point.area_can[side - 1];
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
    { "cap_area", DodSpotKind::CapArea }, { "flag", DodSpotKind::Flag }, { "button", DodSpotKind::Button }, { "walk", DodSpotKind::Walk } };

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

const DodSpot *dod::FindGuardSpot (int side, const DodPoint &point) {
  const auto center = PointCenter (point);

  const DodSpot *best = nullptr;
  float best_distance = 700.0f;

  for (const auto &spot : Spots ()) {
    if (spot.kind != DodSpotKind::Guard || spot.node < 0 || (spot.side != 0 && spot.side != side) || ystl::abs (spot.origin.z - center.z) > 200.0f) {
      continue;
    }
    const float distance = Distance2d (spot.origin, center);

    if (distance < best_distance) {
      best_distance = distance;
      best = &spot;
    }
  }
  return best;
}

int dod::GuardNode (const DodPoint &point, int side) {
  const auto *spot = FindGuardSpot (side, point);

  return spot ? spot->node : PointNode (point, true);
}

void dod::UpdateGuards () {
  const float now = game.Time ();

  if (now < g_guards_time) {
    return;
  }
  g_guards_time = now + 1.0f;

  const int count = ystl::min (g_points.size<int> (), kMaxGuardPoints);

  for (int side = 1; side <= 2; ++side) {
    const Team team = side == 1 ? Team::CT : Team::Terrorist;

    int total = 0;

    for (const auto &bot : bots) {
      if (bot.team_ == team) {
        ++total;
      }
    }
    // a guard for every point, but at most half of the team: the rest has to take the points
    const int limit = total / 2;
    int guards = 0;

    ystl::Array<int> open {};

    for (int p = 0; p < count; ++p) {
      int &slot = g_guards[side - 1][p];

      if (PointOwner (g_points[p]) != side) {
        slot = 0; // a lost point frees its guard
        continue;
      }

      if (slot != 0) {
        const auto *bot = bots[game.EntityOfIndex (slot)];

        if (!bot || bot->team_ != team || !GuardClass (bot->pev->playerclass)) {
          slot = 0;
        }
      }

      if (slot != 0) {
        ++guards;
      }
      else {
        open.push (p);
      }
    }

    // the points closest to the spawn of the enemy are the first to get a guard
    const auto &enemy = g_spawns[2 - side];

    for (size_t i = 0; i < open.size (); ++i) {
      for (size_t j = i + 1; j < open.size (); ++j) {
        if (Distance2d (PointCenter (g_points[open[j]]), enemy) < Distance2d (PointCenter (g_points[open[i]]), enemy)) {
          ystl::swap (open[i], open[j]);
        }
      }
    }

    for (const int p : open) {
      if (guards >= limit) {
        break;
      }
      const Bot *best = nullptr;
      float best_distance = kInfiniteDistance;

      for (const auto &bot : bots) {
        if (bot.team_ != team || !bot.is_alive_ || !GuardClass (bot.pev->playerclass)) {
          continue;
        }
        const int index = game.IndexOfEntity (bot.Ent ());
        bool busy = false;

        for (int q = 0; q < count; ++q) {
          busy = busy || g_guards[side - 1][q] == index;
        }

        if (busy) {
          continue;
        }
        const float distance = bot.pev->origin.distance (PointCenter (g_points[p]));

        if (distance < best_distance) {
          best_distance = distance;
          best = &bot;
        }
      }

      if (best) {
        g_guards[side - 1][p] = game.IndexOfEntity (best->Ent ());
        ++guards;
      }
    }
  }
}

int dod::GuardedPoint (int side, edict_t *ent) {
  const int index = game.IndexOfEntity (ent);

  for (int p = 0; p < ystl::min (g_points.size<int> (), kMaxGuardPoints); ++p) {
    if (g_guards[side - 1][p] == index) {
      return p;
    }
  }
  return -1;
}

edict_t *dod::GuardOf (int side, int point) {
  if (point < 0 || point >= kMaxGuardPoints || g_guards[side - 1][point] == 0) {
    return nullptr;
  }
  return game.EntityOfIndex (g_guards[side - 1][point]);
}

const ystl::Vector &dod::SpawnCenter (int side) {
  return g_spawns[side - 1];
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

  return at < g_flanks.size () && g_flanks[at].via >= 0 ? &g_flanks[at] : nullptr;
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

  // the nodes inside the capture area
  for (int i = 0; i < graph.Length (); ++i) {
    if (InPointArea (point, graph[i].origin)) {
      add (i, graph[i].origin.distance_sq (center));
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

int Bot::DodFindGoal () {
  const auto &points = dod::Points ();

  dod_point_ = -1;
  dod_defend_ = false;

  if (points.empty () || graph.Length () < 1) {
    return kInvalidNodeIndex;
  }
  const int side = SideOf (team_);

  // the guard of a point of the team stays on it; the same bot comes back to it after it is killed
  dod::UpdateGuards ();

  const int guarded = dod::GuardedPoint (side, Ent ());

  if (guarded >= 0) {
    dod_point_ = guarded;
    dod_defend_ = true;
    dod_flank_ = 2;
    dod_via_ = -1;

    // the guard spot of the annotation when the bot can get to it, else the point itself
    const auto *guard_spot = dod::FindGuardSpot (side, points[guarded]);

    if (guard_spot && DodReachable (guard_spot->node)) {
      return guard_spot->node;
    }
    return DodPointGoal (points[guarded], true);
  }

  int best = -1;
  float best_score = kInfiniteDistance;

  // the first pass takes the points the team does not own, the second one (nothing left to take) defends its own
  for (int pass = 0; pass < 2 && best < 0; ++pass) {
    for (int i = 0; i < points.size<int> (); ++i) {
      const auto &point = points[i];
      const bool own = dod::PointOwner (point) == side;

      if (own != (pass == 1) || (pass == 0 && !dod::PointCanCapture (point, side))) {
        continue;
      }

      // a point the bot has no way to is not a goal (the planner finds no path, and the bot stands and twitches)
      if (DodPointGoal (point, false) == kInvalidNodeIndex) {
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

      if (score < best_score) {
        best_score = score;
        best = i;
      }
    }
  }

  if (best < 0) {
    return kInvalidNodeIndex;
  }
  dod_point_ = best;
  dod_defend_ = dod::PointOwner (points[best]) == side;

  // a share of the bots that have just come from the spawn goes round the shortest way: the maps have many ways, and the shortest one is
  // the central one for everybody
  if (dod_flank_ == 0) {
    dod_flank_ = 2;

    const auto *flank = dod::Flank (side, best);
    const auto &spawn = dod::SpawnCenter (side);

    if (flank && !spawn.empty () && pev->origin.distance (spawn) < 1200.0f && pev->origin.distance (dod::PointCenter (points[best])) > 1500.0f &&
        rg.chance (45)) {
      dod_flank_ = 1;
      dod_via_ = flank->via;
      dod_flank_point_ = best;
      dod_flank_until_ = game.Time () + 90.0f;
    }
  }

  if (dod_flank_ == 1) {
    if (dod_flank_point_ != best || game.Time () > dod_flank_until_ || !graph.Exists (dod_via_)) {
      dod_flank_ = 2;
      dod_via_ = -1;
    }
    else {
      return dod_via_;
    }
  }
  return DodPointGoal (points[best], true);
}

void Bot::DodObjectivePriority (float &attack, float &hunt, float &pickup) {
  // the control point outranks the fights: the bot does not chase the last enemy or stop for the items, and when the enemy in sight is
  // far, has not hurt the bot and the point is not far, it runs on to the point and shoots only what comes near (the shooting of the
  // far ones is given up in FireWeaponsDod)
  const auto &points = dod::Points ();

  dod_dash_ = false;

  if (points.empty ()) {
    return;
  }
  hunt = 0.0f;

  if (pickup_type_ != Pickup::Button) {
    pickup = 0.0f;
  }

  if (attack <= 0.0f || dod_defend_ || dod_point_ < 0 || dod_point_ >= points.size<int> () || game.IsNullEntity (enemy_)) {
    return;
  }
  const auto &point = points[dod_point_];

  if (dod::PointOwner (point) == SideOf (team_)) {
    return;
  }

  // a hurt bot fights back or runs for cover instead
  if (pev->health < pev->max_health * 0.4f || game.Time () - dod_hurt_time_ < 2.0f) {
    return;
  }

  if (enemy_->v.origin.distance (pev->origin) < 320.0f || pev->origin.distance (dod::PointCenter (point)) > 1500.0f) {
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

  if (dod_point_ < 0 || DodPointTaken ()) {
    return false;
  }

  // standing in the area is the capture (the server counts the players inside), the bot holds the place and fights from it
  const float hold = dod_defend_ ? rg (15.0f, 30.0f) : rg (25.0f, 45.0f);

  StartTask (TaskId::Camp, TaskPri::kCamp, kInvalidNodeIndex, game.Time () + hold, true);

  camp_buttons_ = 0;
  aim_flags_ |= AimFlags::Camp;
  camp_direction_ = 0;
  move_to_goal_ = false;
  check_terrain_ = false;

  move_speed_ = 0.0f;
  strafe_speed_ = 0.0f;

  return true;
}

} // namespace bot
