//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

namespace {

constexpr int kMaxNests = 8; // the nests that are kept, the oldest gives way
constexpr float kNestLife = 45.0f; // seconds since the gunner was seen last
constexpr float kNestRange = 1100.0f; // how far the gun is dangerous
constexpr float kNestCone = 0.64f; // the cosine of 50 degrees: the field of fire to both sides of the way the gunner looks
constexpr float kNestFactor = 1.5f; // the part of the length of a link that is added to its cost in the field of fire (x0.5..x1.5 by the distance to the gun)
constexpr float kNestMoved = 100.0f; // a nest that moved that far is new for the bots on the way

struct NestEntry {
  bool used {};
  int owner {}; // the slot of the gunner
  int side {}; // the side of the gunner, 1 allies, 2 axis
  ystl::Vector origin {};
  float yaw {};
  int node { kInvalidNodeIndex }; // the node the gun stands at (-1 when the graph has none near)
  float seen {};
};

NestEntry g_nests[kMaxNests] {};
int g_nest_used = 0;
int g_nest_version = 0;
int g_nests_seen = 0;

int SideOfTeam (Team team) {
  return team == Team::Allies ? 1 : 2;
}

} // namespace

void dod::NoteNest (int owner, int side, const ystl::Vector &origin, float yaw) {
  const float now = game.Time ();
  NestEntry *spot = nullptr;

  // the gunner has a nest already
  for (auto &nest : g_nests) {
    if (nest.used && nest.owner == owner) {
      spot = &nest;
      break;
    }
  }

  // a free place, or one whose gunner has not been seen for long
  if (!spot) {
    for (auto &nest : g_nests) {
      if (!nest.used || now - nest.seen > kNestLife) {
        spot = &nest;
        break;
      }
    }
  }

  // the oldest gives way
  if (!spot) {
    spot = &g_nests[0];

    for (auto &nest : g_nests) {
      if (nest.seen < spot->seen) {
        spot = &nest;
      }
    }
  }
  const bool fresh = !spot->used || spot->owner != owner || now - spot->seen > kNestLife || spot->origin.distance (origin) > kNestMoved;

  if (!spot->used) {
    ++g_nest_used;
  }
  spot->used = true;
  spot->owner = owner;
  spot->side = side;
  spot->origin = origin; // (a gunner that crawls a little keeps the nest, the bots on their way do not choose again for that)
  spot->yaw = yaw;
  spot->seen = now;

  if (fresh) {
    spot->node = graph.Length () > 0 ? graph.GetNearest (origin, 200.0f) : kInvalidNodeIndex;

    ++g_nest_version;
    ++g_nests_seen;
  }
}

void dod::ForgetNest (int owner) {
  if (g_nest_used == 0) {
    return;
  }

  for (auto &nest : g_nests) {
    if (nest.used && nest.owner == owner) {
      nest.used = false;

      --g_nest_used;
      ++g_nest_version;

      return;
    }
  }
}

void dod::ResetNests () {
  for (auto &nest : g_nests) {
    nest = {};
  }
  g_nest_used = 0;
  g_nests_seen = 0;

  ++g_nest_version;
}

float dod::NestPenalty (int side, int node, int distance) {
  if (g_nest_used == 0 || distance <= 0 || !graph.Exists (node)) {
    return 0.0f;
  }
  const float now = game.Time ();
  const auto &origin = graph[node].origin;

  float penalty = 0.0f;

  for (const auto &nest : g_nests) {
    if (!nest.used || nest.side == side || now - nest.seen > kNestLife) {
      continue;
    }
    const float dx = origin.x - nest.origin.x;
    const float dy = origin.y - nest.origin.y;
    const float range = ystl::sqrtf (dx * dx + dy * dy);

    if (range > kNestRange || range < 1.0f) {
      continue;
    }
    const float rad = ystl::deg2rad (nest.yaw);

    // in the field of fire: the angle between the way the gunner looks and the direction to the node
    if ((dx * ystl::cosf (rad) + dy * ystl::sinf (rad)) / range < kNestCone) {
      continue;
    }

    // in the sight of the gun (without the table of the sights the walls are not known: the field of fire counts whole)
    if (vistab.IsReady () && graph.Exists (nest.node) && nest.node != node && !vistab.Visible (nest.node, node)) {
      continue;
    }
    penalty += static_cast<float> (distance) * kNestFactor * (1.5f - range / kNestRange);
  }
  return penalty;
}

int dod::NestVersion () {
  return g_nest_version;
}

int dod::NestCount () {
  const float now = game.Time ();
  int count = 0;

  for (const auto &nest : g_nests) {
    if (nest.used && now - nest.seen <= kNestLife) {
      ++count;
    }
  }
  return count;
}

int dod::NestsSeen () {
  return g_nests_seen;
}

bool dod::NestNear (int side, const ystl::Vector &origin, float range) {
  if (g_nest_used == 0) {
    return false;
  }
  const float now = game.Time ();

  for (const auto &nest : g_nests) {
    if (nest.used && nest.side != side && now - nest.seen <= kNestLife && nest.origin.distance2d (origin) < range) {
      return true;
    }
  }
  return false;
}

bool dod::IsDeployedGunner (const edict_t *ent) {
  if (ent == nullptr) {
    return false;
  }
  const auto *entry = dod::FindClass (ent->v.playerclass);

  if (!entry || entry->role != DodClassRole::Machinegun) {
    return false;
  }
  return ent->v.iuser3 == kDodStanceProneDeployed || ystl::fequal (ent->v.vuser1.x, kDodSandbagDeployed);
}

void Bot::DodNestWatch () {
  // the machine gunner of the enemy that the bot looks at is a nest while the gun is deployed (the whole side knows then, the bots shout about it), and not any more when the gunner
  // is dead or has packed up; a bot on its way that has a nest of the enemy near looks for another way when a nest appears
  if (!is_alive_) {
    return;
  }
  const float now = game.Time ();

  if (!game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy) && now - dod_nest_time_ > 0.5f) {
    dod_nest_time_ = now;

    const int owner = game.IndexOfPlayer (enemy_);

    if (owner >= 0) {
      if (game.IsAliveEntity (enemy_) && dod::IsDeployedGunner (enemy_)) {
        dod::NoteNest (owner, team_ == Team::Allies ? 2 : 1, enemy_->v.origin, enemy_->v.v_angle.y);
      }
      else {
        dod::ForgetNest (owner);
      }
    }
  }

  if (dod_nest_version_ != dod::NestVersion ()) {
    // the difficulty: a noob often walks on into the field of fire of a new nest (40% look for another way), an expert always does
    // (the same answer for the bot until the nests change: the reroute may wait for the planner and come back here at the next think)
    if (static_cast<int> ((static_cast<uint32_t> (dod::NestVersion ()) * 2654435761u + static_cast<uint32_t> (game.IndexOfEntity (Ent ())) * 40503u) % 100u) >= 40 + DodSkill () * 15) {
      dod_nest_version_ = dod::NestVersion ();
    }
    else {
      DodNestReroute ();
    }
  }
}

void Bot::DodNestReroute () {
  // the bots that walk near a new nest choose the way again to the goal they have (the planner counts the field of fire); the others only note the version
  const int side = SideOfTeam (team_);

  if (!dod::NestNear (side, pev->origin, 1500.0f)) {
    dod_nest_version_ = dod::NestVersion ();

    return;
  }
  const auto task = GetTaskId ();

  if ((task != TaskId::Normal && task != TaskId::MoveTo) || !graph.Exists (chosen_goal_index_) || !graph.Exists (current_node_index_) || chosen_goal_index_ == current_node_index_) {
    dod_nest_version_ = dod::NestVersion ();

    return;
  }

  // the planner does not build paths more often than every tenth of a second: the bot tries again at the next think
  if (!path_enqueue_timer_.elapsed ()) {
    return;
  }
  dod_nest_version_ = dod::NestVersion ();

  const int goal = chosen_goal_index_;

  ClearSearchNodes ();
  FindPath (current_node_index_, goal, path_type_);
}

} // namespace bot
