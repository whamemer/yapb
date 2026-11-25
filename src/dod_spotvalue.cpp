//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

namespace {

constexpr int kEvents = static_cast<int> (DodSpotEvent::Count);
constexpr int kMinHolds = 3; // ten seconds each: less than 30 seconds held and the spot is neither good nor bad
constexpr float kExpected = 0.3f; // the rate of contacts, kills and deaths that a spot is judged against
constexpr float kLimitLow = -0.6f;
constexpr float kLimitHigh = 1.0f;
constexpr float kUnits = 300.0f;
constexpr float kAtSpot = 150.0f; // a bot is at the spot when it stands that near
constexpr float kPeriod = 10.0f; // the seconds of a hold and the pause between two contacts

struct SpotCounts {
  int count[kEvents] {};
};

// the counts by the side (index 0 allies, 1 axis) and the spot (its index in dod::Spots)
ystl::Array<SpotCounts> g_counts[2];
bool g_loaded = false;
bool g_changed = false;

ystl::String ValuesPath () {
  return ystl::strings.join_path (bstor.GetRunningPath (), folders.data, folders.logs, ystl::strings.format ("dod_spots_%s.txt", ystl::String (game.GetMapName ()).lowercase ().chars ()));
}

int SpotSide (Team team) {
  return team == Team::Allies ? 1 : 2;
}

SpotCounts *CountsOf (int spot, int side, bool create) {
  if (spot < 0 || side < 1 || side > 2) {
    return nullptr;
  }
  auto &list = g_counts[side - 1];

  if (static_cast<size_t> (spot) >= list.size ()) {
    if (!create) {
      return nullptr;
    }

    while (list.size () <= static_cast<size_t> (spot)) {
      list.push (SpotCounts {});
    }
  }
  return &list[static_cast<size_t> (spot)];
}

// the file is read once for the map (the origins and the kinds tell the spots): the counts are halved, a spot that stays good stays good, one that has changed is forgotten
void LoadOnce () {
  if (g_loaded) {
    return;
  }
  const auto &spots = dod::Spots ();

  if (spots.empty ()) {
    return;
  }
  g_loaded = true;

  ystl::File file {};

  if (!file.open (ValuesPath (), "rt")) {
    return;
  }
  ystl::String line {};

  while (file.get_line (line)) {
    int kind = 0, side = 0, held[kEvents] {};
    float v[3] {};

    if (sscanf (line.chars (), "%d %d %f %f %f %d %d %d %d", &kind, &side, &v[0], &v[1], &v[2], &held[0], &held[1], &held[2], &held[3]) != 9) {
      continue;
    }

    for (int s = 0; s < spots.size<int> (); ++s) {
      const auto &spot = spots[s];

      if (static_cast<int> (spot.kind) != kind || spot.origin.distance (ystl::Vector (v[0], v[1], v[2])) > 8.0f) {
        continue;
      }

      if (auto *counts = CountsOf (s, side, true)) {
        for (int e = 0; e < kEvents; ++e) {
          counts->count[e] = held[e] / 2;
        }
      }
      break;
    }
  }
}

} // namespace

void dod::NoteSpot (int spot, int side, DodSpotEvent event) {
  LoadOnce ();

  if (auto *counts = CountsOf (spot, side, true)) {
    ++counts->count[static_cast<int> (event)];

    g_changed = true;
  }
}

int dod::SpotCount (int spot, int side, DodSpotEvent event) {
  LoadOnce ();

  const auto *counts = CountsOf (spot, side, false);

  return counts ? counts->count[static_cast<int> (event)] : 0;
}

float dod::SpotValueCost (int spot, int side) {
  LoadOnce ();

  const auto *counts = CountsOf (spot, side, false);

  if (!counts || counts->count[static_cast<int> (DodSpotEvent::Hold)] < kMinHolds) {
    return 0.0f;
  }
  const float holds = static_cast<float> (counts->count[static_cast<int> (DodSpotEvent::Hold)]);
  const float seen = static_cast<float> (counts->count[static_cast<int> (DodSpotEvent::Contact)]);
  const float kills = static_cast<float> (counts->count[static_cast<int> (DodSpotEvent::Kill)]);
  const float deaths = static_cast<float> (counts->count[static_cast<int> (DodSpotEvent::Death)]);

  const float value = (seen + 3.0f * kills - 3.0f * deaths) / (holds + 3.0f) - kExpected;

  return -ystl::clamp (value, kLimitLow, kLimitHigh) * kUnits;
}

void dod::ResetSpotValues () {
  g_counts[0].clear ();
  g_counts[1].clear ();

  g_loaded = false;
  g_changed = false;
}

void dod::SaveSpotValues () {
  // nothing is written for counts that were not read for the map, or did not change
  if (!g_loaded || !g_changed) {
    return;
  }
  const auto &spots = dod::Spots ();

  ystl::File file {};

  file.open (ValuesPath (), "wt");

  if (!file) {
    return;
  }

  for (int side = 1; side <= 2; ++side) {
    for (int s = 0; s < spots.size<int> (); ++s) {
      const auto *counts = CountsOf (s, side, false);

      if (!counts) {
        continue;
      }
      bool any = false;

      for (int e = 0; e < kEvents; ++e) {
        any = any || counts->count[e] > 0;
      }

      if (!any) {
        continue;
      }
      const auto &origin = spots[s].origin;

      file.puts ("%d %d %.0f %.0f %.0f %d %d %d %d\n", static_cast<int> (spots[s].kind), side, origin.x, origin.y, origin.z, counts->count[0], counts->count[1], counts->count[2],
        counts->count[3]);
    }
  }
  file.flush ();
}

void Bot::DodSpotTick () {
  // the time a bot holds the spot of its role, and the enemies it sees there: the choice of the next spot takes it into account (dod::SpotValueCost)
  if (!is_alive_ || dod_spot_ < 0) {
    dod_spot_since_ = 0.0f;
    dod_spot_arrive_ = 0.0f;

    return;
  }
  const auto &spots = dod::Spots ();

  if (dod_spot_ >= spots.size<int> ()) {
    return;
  }
  const auto &spot = spots[dod_spot_];
  const float now = game.Time ();

  if (pev->origin.distance2d (spot.origin) > kAtSpot || ystl::abs (pev->origin.z - spot.origin.z) > 90.0f) {
    dod_spot_since_ = 0.0f;
    dod_spot_arrive_ = 0.0f;

    return;
  }
  const int side = SpotSide (team_);

  if (dod_spot_arrive_ <= 0.0f) {
    dod_spot_arrive_ = now;
  }

  // a quiet spot: the bot has been here for a while and neither it nor the team has seen an enemy around (a machine gun set up near the
  // own spawn while the fight is at the other end of the map): the hold is over, the bot packs up and takes another spot
  constexpr float kQuiet = 20.0f;

  const auto *held_class = dod::FindClass (pev->playerclass);
  const bool gunner = held_class && held_class->role == DodClassRole::Machinegun; // a sniper waits, that is his trade

  if (gunner && now - dod_spot_arrive_ > kQuiet && now - dod_spot_contact_ > kQuiet && game.IsNullEntity (enemy_) && GetTaskId () == TaskId::Camp) {
    edict_t *contact = nullptr;
    ystl::Vector contact_origin {};

    const bool fight = bots.GetNearestTeamContact (team_, spot.origin, contact, contact_origin, kQuiet) && spot.origin.distance2d (contact_origin) <= 1500.0f;

    if (!fight) {
      dod_spot_last_ = dod_spot_;
      dod_spot_arrive_ = 0.0f;
      Task ()->time = now;

      // the next spot of the gunner was as quiet as this one (it went from one empty place to another and set the gun up at each): it goes with
      // the team to the point for a while
      dod_role_pause_ = now + 60.0f;

      return;
    }
    dod_spot_arrive_ = now; // the team fights near: another look after a while
  }

  if (dod_spot_since_ <= 0.0f) {
    dod_spot_since_ = now;
  }
  else if (now - dod_spot_since_ >= kPeriod) {
    dod_spot_since_ = now;

    dod::NoteSpot (dod_spot_, side, DodSpotEvent::Hold);
  }

  if (!game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy) && now - dod_spot_contact_ >= kPeriod && pev->origin.distance (enemy_->v.origin) < 1500.0f) {
    dod_spot_contact_ = now;

    dod::NoteSpot (dod_spot_, side, DodSpotEvent::Contact);
  }
}

void Bot::DodSpotNote (DodSpotEvent event) {
  // a kill or a death of a bot that holds a spot, near it
  if (dod_spot_ < 0) {
    return;
  }
  const auto &spots = dod::Spots ();

  if (dod_spot_ >= spots.size<int> () || pev->origin.distance2d (spots[dod_spot_].origin) > 300.0f) {
    return;
  }
  dod::NoteSpot (dod_spot_, SpotSide (team_), event);
}

} // namespace bot
