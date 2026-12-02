//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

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
  DodTrackTurns ();
  DodIdleWeapon ();
  DodOrderTick ();
  DodEscortTick ();
  DodRescueTick ();
  DodAssaultTick ();
  DodWaveTick ();
  DodCallouts ();
  DodNestWatch ();
  DodSpotTick ();

  if (!shoot_at_dead_timer_.elapsed () || (wants_to_fire_ && !is_using_grenade_ && shoot_time_ <= game.Time ())) {
    FireWeapons (); // if bot didn't fire a bullet try again next frame
  }
}

void Bot::UpdatePickups () {
  // the only thing the bots use is a button (the navigation picks it): it is let go when the bot can not look for it now or does not see it any more

  // we're not allowed to run now
  if (IsPickupBlocked ()) {
    pickup_item_ = nullptr;
    pickup_type_ = Pickup::None;
    return;
  }
  const auto &interesting = game_state.GetInterestingEntities ();

  ValidateExistingPickup (interesting, ystl::sqrf (cv_object_pickup_radius.As<float> ()));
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

void Bot::EnsurePickupEntitiesClear () {
  // called when bot appears stuck - clears pickup state to prevent being stuck indefinitely

  const auto tid = GetTaskId ();

  // only clear pickup state when a pickup was actually pursued
  if (tid != TaskId::PickupItem && !has_flag (states_, Sense::PickupItem) && game.IsNullEntity (pickup_item_)) {
    return;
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

} // namespace bot
