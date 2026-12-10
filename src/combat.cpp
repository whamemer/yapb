//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

int Bot::NumFriendsNear (const ystl::Vector &origin, const float radius) const {
  const float radius_sq = ystl::sqrf (radius);

  return static_cast<int> (ystl::count_if (clients, [&] (const auto &client) {
    return client.IsTeammate (team_, Ent ()) && client.IsInRadius (origin, radius_sq);
  }));
}

int Bot::NumEnemiesNear (const ystl::Vector &origin, const float radius) const {
  const float radius_sq = ystl::sqrf (radius);

  return static_cast<int> (ystl::count_if (clients, [&] (const auto &client) {
    return client.IsUsedAndAlive () && client.ent != Ent () && !client.IsSameTeam (team_) &&
           client.IsInRadius (origin, radius_sq);
  }));
}

bool Bot::IsEnemyHidden (edict_t *enemy) {
  if (!cv_check_enemy_rendering || game.IsNullEntity (enemy)) {
    return false;
  }
  const auto &v = enemy->v;

  const bool enemy_has_gun = (static_cast<uint32_t> (v.weapons) & dod::GunMask ()) != 0;
  const bool enemy_gunfire = (v.button & IN_ATTACK) || (v.oldbuttons & IN_ATTACK);

  if ((v.renderfx == kRenderFxExplode || (v.effects & EF_NODRAW)) && (!enemy_gunfire || !enemy_has_gun)) {
    return true;
  }

  if ((v.renderfx == kRenderFxExplode || (v.effects & EF_NODRAW)) && enemy_gunfire && enemy_has_gun) {
    return false;
  }

  if (v.renderfx != kRenderFxHologram && v.renderfx != kRenderFxExplode && v.rendermode != kRenderNormal) {
    if (v.renderfx == kRenderFxGlowShell) {
      if (v.renderamt <= 20.0f && v.rendercolor.x <= 20.0f && v.rendercolor.y <= 20.0f && v.rendercolor.z <= 20.0f) {
        if (!enemy_gunfire || !enemy_has_gun) {
          return true;
        }
        return false;
      }
      else if (!enemy_gunfire && v.renderamt <= 60.0f && v.rendercolor.x <= 60.f && v.rendercolor.y <= 60.0f && v.rendercolor.z <= 60.0f) {
        return true;
      }
    }
    else if (v.renderamt <= 20.0f) {
      if (!enemy_gunfire || !enemy_has_gun) {
        return true;
      }
      return false;
    }
    else if (!enemy_gunfire && v.renderamt <= 60.0f) {
      return true;
    }
  }
  return false;
}

bool Bot::IsEnemyInvincible (edict_t *enemy) {
  if (!cv_check_enemy_invincibility || game.IsNullEntity (enemy)) {
    return false;
  }
  const auto &v = enemy->v;

  if (v.solid < SOLID_BBOX) {
    return true;
  }

  if (v.flags & FL_GODMODE) {
    return true;
  }

  if (ystl::fequal (v.takedamage, DAMAGE_NO)) {
    return true;
  }
  return false;
}

bool Bot::IsEnemyNoTarget (edict_t *enemy) {
  if (game.IsNullEntity (enemy)) {
    return false;
  }
  return !!(enemy->v.flags & FL_NOTARGET);
}

bool Bot::IsEnemyInDarkArea (edict_t *enemy) const {
  if (!cv_check_darkness || game.IsNullEntity (enemy)) {
    return false;
  }
  const auto enemy_node_index = graph.GetNearest (enemy->v.origin);

  if (!graph.Exists (enemy_node_index)) {
    return false;
  }
  const auto light_level = graph[enemy_node_index].light;

  if (light_level > 30.0f) {
    return false;
  }

  if (enemy->v.effects & EF_DIMLIGHT) {
    return false;
  }
  const auto sky_color = illum.GetSkyColor ();
  const bool is_very_dark = (light_level < 3.0f && sky_color > 50.0f) || (light_level < 25.0f && sky_color <= 50.0f);

  if (!is_very_dark) {
    return false;
  }

  const bool has_weapon = (static_cast<uint32_t> (enemy->v.weapons) & dod::GunMask ()) != 0;
  const bool is_attacking = (enemy->v.button & IN_ATTACK) || (enemy->v.oldbuttons & IN_ATTACK);

  return !(is_attacking && has_weapon);
}

bool Bot::IsEnemyInDarkAreaCached (edict_t *enemy) {
  if (game.IsNullEntity (enemy)) {
    return false;
  }
  if (dark_area_check_timer_.elapsed () || dark_area_check_enemy_ != enemy ||
      dark_area_check_origin_.distance_sq (enemy->v.origin) > ystl::sqrf (64.0f)) {
    dark_area_check_enemy_ = enemy;
    dark_area_check_origin_ = enemy->v.origin;
    dark_area_result_ = IsEnemyInDarkArea (enemy);
    dark_area_check_timer_.start (0.1f);
  }
  return dark_area_result_;
}

bool Bot::CheckBodyParts (edict_t *target) {
  // this function checks visibility of a bot target

  // darkness blocks acquiring a new target, never drops a tracked one
  const bool dark_hidden = target != enemy_ && IsEnemyInDarkAreaCached (target);

  if (IsEnemyHidden (target) || IsEnemyInvincible (target) || IsEnemyNoTarget (target) || dark_hidden) {
    enemy_parts_ = Visibility::None;
    enemy_origin_.clear ();

    return false;
  }

  // hitboxes requested ?
  if (game.Is (GameFlags::HasStudioModels) && cv_use_hitbox_enemy_targeting && hitbox_enumerator_) {
    return CheckBodyPartsWithHitboxes (target);
  }
  return CheckBodyPartsWithOffsets (target);
}

bool Bot::CheckBodyPartsWithOffsets (edict_t *target) {
  Trace::Result result {};
  const ystl::Vector eyes = GetEyesPos ();

  auto spot = target->v.origin;
  auto self = Ent ();

  // look through glass only when the cvar allows it
  const auto ignore_flags = cv_aim_trace_consider_glass ? TraceIgnore::Monsters : TraceIgnore::Everything;

  const auto hits_target = [&] () -> bool {
    // (day of defeat: a dense client prop between, a bush or a barrel only the clients draw, hides the target as it hides it from a player)
    if (result.hit == target) {
      return !dod::PropBlocks (eyes, result.end_pos);
    }
    if (result.fraction >= 1.0f) {
      return trace.IsEndpointClear (result) && !dod::PropBlocks (eyes, result.end_pos);
    }
    return false;
  };

  enemy_parts_ = Visibility::None;
  trace.Line (eyes, spot, ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Body;
    enemy_origin_ = result.end_pos;
  }

  // check top of head
  spot.z += 25.0f;
  trace.Line (eyes, spot, ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Head;
    enemy_origin_ = result.end_pos;
  }

  if (enemy_parts_ != Visibility::None) {
    return true;
  }

  constexpr auto kStandFeet = 34.0f;
  constexpr auto kCrouchFeet = 14.0f;
  constexpr auto kEdgeOffset = 13.0f;

  if (target->v.flags & FL_DUCKING) {
    spot.z = target->v.origin.z - kCrouchFeet;
  }
  else {
    spot.z = target->v.origin.z - kStandFeet;
  }
  trace.Line (eyes, spot, ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }
  ystl::Vector dir = (target->v.origin - pev->origin).normalize2d ();

  ystl::Vector perp (-dir.y, dir.x, 0.0f);
  spot = target->v.origin + ystl::Vector (perp.x * kEdgeOffset, perp.y * kEdgeOffset, 0.0f);

  trace.Line (eyes, spot, ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }
  spot = target->v.origin - ystl::Vector (perp.x * kEdgeOffset, perp.y * kEdgeOffset, 0.0f);

  trace.Line (eyes, spot, ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }
  return false;
}

bool Bot::CheckBodyPartsWithHitboxes (edict_t *target) {
  const auto self = Ent ();
  const auto refresh = frame_interval_ * 1.5f;

  Trace::Result result {};
  const ystl::Vector eyes = GetEyesPos ();

  const auto hits_target = [&] () -> bool {
    // (day of defeat: a dense client prop between, a bush or a barrel only the clients draw, hides the target as it hides it from a player)
    if (result.hit == target) {
      return !dod::PropBlocks (eyes, result.end_pos);
    }
    if (result.fraction >= 1.0f) {
      return trace.IsEndpointClear (result) && !dod::PropBlocks (eyes, result.end_pos);
    }
    return false;
  };
  enemy_parts_ = Visibility::None;

  // look through glass only when the cvar allows it
  const auto ignore_flags = TraceIgnore::Everything;

  // get the stomach hitbox
  trace.Line (eyes, hitbox_enumerator_->Get (target, PlayerPart::Stomach, refresh), ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Body;
    enemy_origin_ = result.end_pos;
  }

  // get the stomach hitbox
  trace.Line (eyes, hitbox_enumerator_->Get (target, PlayerPart::Head, refresh), ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Head;
    enemy_origin_ = result.end_pos;
  }

  if (enemy_parts_ != Visibility::None) {
    return true;
  }

  // get the left hitbox
  trace.Line (eyes, hitbox_enumerator_->Get (target, PlayerPart::LeftArm, refresh), ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }

  // get the right hitbox
  trace.Line (eyes, hitbox_enumerator_->Get (target, PlayerPart::RightArm, refresh), ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }

  // get the feet spot
  trace.Line (eyes, hitbox_enumerator_->Get (target, PlayerPart::Feet, refresh), ignore_flags, self, &result);

  if (hits_target ()) {
    enemy_parts_ |= Visibility::Other;
    enemy_origin_ = result.end_pos;

    return true;
  }
  return false;
}

bool Bot::SeesEnemy (edict_t *player) {
  if (game.IsNullEntity (player)) {
    return false;
  }
  if (IsInViewCone (player->v.origin) && frustum.Check (view_frustum_, player) && CheckBodyParts (player)) {
    return true;
  }
  return false;
}

float Bot::NoticeRate (edict_t *player) {
  // an enemy shooting at us is not something to notice, it is already noticed
  if (player->v.button & (IN_ATTACK | IN_ATTACK2)) {
    return 100.0f;
  }

  // a target right in front of the eye registers almost at once, far ones need a beat
  const float distance = ystl::sqrtf (player->v.origin.distance_sq (pev->origin));
  float rate = 12.0f / (1.0f + distance / 200.0f);

  // moving targets draw the eye, still and crouched ones hide, but never below a floor
  const float speed = player->v.velocity.length2d ();

  if (speed > 200.0f) {
    rate *= 2.5f;
  }
  else if (speed > 30.0f) {
    rate *= 1.5f;
  }
  else if (player->v.iuser3 == kDodStanceProne || player->v.iuser3 == kDodStanceProneDeployed) {
    rate *= 0.45f; // day of defeat: a prone player is the hardest to make out (sturmbot sees a prone one with 0.75 of the chance of a standing one)
  }
  else if (player->v.flags & FL_DUCKING) {
    rate *= 0.6f;
  }
  else {
    rate *= 0.8f;
  }

  // the shade hides a still player that does not shoot (the darkness check drops the very dark ones at all, this is the half light before it)
  if (cv_check_darkness && speed <= 200.0f) {
    const int node = graph.GetNearest (player->v.origin);

    if (graph.Exists (node) && graph[node].light < 80.0f) {
      rate *= ystl::max (0.5f, graph[node].light / 80.0f);
    }
  }

  // cover: how much of the body the last part check saw
  if (has_flag (enemy_parts_, Visibility::Body)) {
    rate *= 1.0f;
  }
  else if (has_flag (enemy_parts_, Visibility::Head)) {
    rate *= 0.6f;
  }
  else {
    rate *= 0.4f;
  }

  // skill scales the whole meter, alertness speeds it up
  rate *= 0.7f + 0.6f * (static_cast<float> (Skill ()) / 100.0f);

  if (has_flag (states_, Sense::SuspectEnemy)) {
    rate *= 2.0f;
  }
  return rate;
}

bool Bot::IsEnemyNoticed (edict_t *player) {
  constexpr float kMaxStep = 0.25f; // a long frame gap counts as this much progress at most
  constexpr float kForgetAfter = 1.0f; // out of sight this long, the meter starts over

  if (notice_progress_.size () >= 32) {
    notice_progress_.clear ();
  }
  const float now = game.Time ();
  const bool known = notice_progress_.exists (player);
  auto &progress = notice_progress_[player];

  if (!known || now - progress.seen_time > kForgetAfter) {
    progress.meter = 0.0f;
    progress.seen_time = now;
    return false;
  }
  const float step = ystl::clamp (now - progress.seen_time, 0.0f, kMaxStep);
  progress.seen_time = now;
  progress.meter += NoticeRate (player) * step;

  return progress.meter >= 1.0f;
}

void Bot::TrackEnemies () {
  if (LookupEnemies ()) {
    states_ |= Sense::SeeingEnemy;
  }
  else {
    states_ &= ~Sense::SeeingEnemy;

    enemy_ = nullptr;
    enemy_body_part_set_ = nullptr;
  }

  // recover from knife, if has anything to fire at enemy
  if (has_flag (states_, Sense::SeeingEnemy) && UsesKnife () && !IsKnifeMode () && HasAnyAmmo () && IsOnFloor ()) {
    auto enemy = enemy_;

    if (!game.IsNullEntity (enemy)) {
      const auto distance_sq = pev->origin.distance_sq (enemy->v.origin);

      if (distance_sq > ystl::sqrf (240.f)) {
        SelectBestWeapon ();
      }
    }
  }
}

float Bot::EnemyMemorySpan () const {
  // memory grows with skill, aggression and how close the last contact was
  const float skill = static_cast<float> (Skill ()) / 100.0f;
  const float aggression = ystl::clamp (agression_level_, 0.0f, 1.0f);

  float closeness = 0.0f;

  if (!last_enemy_origin_.empty ()) {
    closeness = ystl::clamp (1.0f - last_enemy_origin_.distance (pev->origin) / 2048.0f, 0.0f, 1.0f);
  }
  return ystl::clamp (3.0f + 3.0f * skill + 1.5f * aggression + 2.0f * closeness, 3.0f, 8.0f);
}

float Bot::EngagementScore (edict_t *enemy) const {
  if (game.IsNullEntity (enemy)) {
    return 0.0f;
  }

  const float distance = pev->origin.distance (enemy->v.origin);
  float score = 800.0f / (distance + 128.0f); // closer is more dangerous

  if (enemy->v.button & IN_ATTACK) {
    score += 2.0f; // actively shooting
  }
  if ((static_cast<uint32_t> (enemy->v.weapons) & dod::SniperMask ()) != 0) {
    score += 1.0f;
  }
  if (enemy->v.health <= 35.0f) {
    score += 1.0f; // easy to finish off
  }
  return score;
}

int Bot::TeammatesEngaging (edict_t *enemy) const {
  int engaged = 0;

  for (auto &mate : bots) {
    if (&mate != this && mate.is_alive_ && mate.team_ == team_ && mate.enemy_ == enemy) {
      ++engaged;
    }
  }
  return engaged;
}

bool Bot::ShouldSwitchFocus (edict_t *current, edict_t *candidate) const {
  if (game.IsNullEntity (current) || game.IsNullEntity (candidate) || current == candidate) {
    return false;
  }

  // don't pile a third bot onto a target the team already saturates
  if (TeammatesEngaging (candidate) >= 2) {
    return false;
  }

  // concentration is good, but it must clearly beat the target we already have
  const float current_value = EngagementScore (current) + 1.5f * static_cast<float> (TeammatesEngaging (current));
  const float candidate_value = EngagementScore (candidate) + 1.5f * static_cast<float> (TeammatesEngaging (candidate)) + 0.5f;

  return candidate_value > current_value * 1.2f;
}

bool Bot::HasCloserThreat (float current_distance) const {
  // a point-blank foe outranks a distant target; a small distance gap is not worth a switch
  constexpr float kCloseThreatRange = 400.0f;
  constexpr float kCloseThreatBias = 300.0f;

  if (current_distance <= kCloseThreatRange + kCloseThreatBias) {
    return false;
  }
  const float close_distance_sq = ystl::sqrf (kCloseThreatRange);

  for (const auto &client : clients) {
    if (!client.IsUsedAndAlive () || client.IsSameTeam (team_)) {
      continue;
    }
    const float distance_sq = pev->origin.distance_sq (client.ent->v.origin);

    if (distance_sq < close_distance_sq && current_distance - ystl::sqrtf (distance_sq) > kCloseThreatBias) {
      return true;
    }
  }
  return false;
}

bool Bot::LookupEnemies () {
  // this function tries to find the best suitable enemy for the bot

  enemy_parts_ = Visibility::None;
  enemy_origin_.clear ();

  // do not search for enemies while shooting is disabled by user
  if (!enemy_ignore_timer_.elapsed () || cv_ignore_enemies) {
    return false;
  }
  edict_t *player, *new_enemy = nullptr;
  float nearest_distance_sq = ystl::sqrf (view_distance_);

  // clear suspected flag
  if (!game.IsNullEntity (enemy_) && has_flag (states_, Sense::SeeingEnemy)) {
    states_ &= ~Sense::SuspectEnemy;
  }
  else if (game.IsNullEntity (enemy_) && see_enemy_timer_.less_than (EnemyMemorySpan ()) && game.IsAliveEntity (last_enemy_)) {
    states_ |= Sense::SuspectEnemy;

    const bool deny_last_enemy = pev->velocity.length_sq2d () > 0.0f && last_enemy_origin_.distance_sq (pev->origin) < ystl::sqrf (256.0f) &&
                                 shoot_time_ + 1.5f > game.Time ();

    if (!has_flag (aim_flags_, AimFlags::Enemy | AimFlags::PredictPath | AimFlags::Danger) && !deny_last_enemy &&
        SeesEntity (last_enemy_origin_, true)) {

      aim_flags_ |= AimFlags::LastEnemy;
    }
  }

  if (!game.IsNullEntity (enemy_)) {
    player = enemy_;

    // a foe closing in deserves an early look, not the end of the scan window
    if (!enemy_update_timer_.elapsed () && enemy_update_timer_.remaining_time () > 0.25f && has_flag (states_, Sense::SeeingEnemy) &&
        HasCloserThreat (pev->origin.distance (player->v.origin))) {

      enemy_update_timer_.start (0.25f);
    }

    // is player is alive; re-arming the timer here would keep the scan window from ever expiring
    if (!enemy_update_timer_.elapsed () && player->v.origin.distance_sq (pev->origin) < nearest_distance_sq && game.IsAliveEntity (player) &&
        SeesEnemy (player)) {

      new_enemy = player;
    }
  }

  // the old enemy is no longer visible or
  if (game.IsNullEntity (new_enemy)) {
    uint8_t *set = nullptr;

    // setup potential visibility set from engine
    if (cv_use_engine_pvs_check) {
      set = game.GetVisibilitySet (this, true);
    }

    if (cv_attack_monsters) {
      // search the world for monsters
      for (const auto &interesting : game_state.GetInterestingEntities ()) {
        if (interesting.kind != EntityKind::Monster) {
          continue;
        }
        const auto ent = interesting.ent;

        // check the engine pvs
        if (cv_use_engine_pvs_check && !game.CheckVisibility (ent, set)) {
          continue;
        }

        // see if bot can see the monster
        if (SeesEnemy (ent)) {
          // higher priority for big monsters
          const float scale_factor = (1.0f / CalculateScaleFactor (ent));
          const float distance_sq = ent->v.origin.distance_sq (pev->origin) * scale_factor;

          if (distance_sq < nearest_distance_sq) {
            nearest_distance_sq = distance_sq;
            new_enemy = ent;
          }
        }
      }
    }

    // search the world for players
    for (const auto &client : clients) {
      if (!client.IsUsedAndAlive () || client.IsSameTeam (team_)) {
        continue;
      }
      player = client.ent;

      const float distance_sq = player->v.origin.distance_sq (pev->origin);

      if (distance_sq >= nearest_distance_sq) {
        continue;
      }

      // check the engine pvs
      if (cv_use_engine_pvs_check && !game.CheckVisibility (player, set)) {
        continue;
      }

      // see if bot can see the player
      if (SeesEnemy (player)) {
        // a fresh target has to be noticed first, the current enemy already is
        if (cv_notice_model && player != enemy_ && !IsEnemyNoticed (player)) {
          continue;
        }

        nearest_distance_sq = distance_sq;
        new_enemy = player;
      }
    }

    // focus fire: join a nearby mate's target only when it clearly beats our own
    // (and is not already saturated); the cooldown stops target flip-flop
    if (!game.IsNullEntity (new_enemy)) {
      edict_t *focus = nullptr;
      float focus_score = 0.0f;

      for (auto &mate : bots) {
        if (&mate == this || !mate.is_alive_ || mate.team_ != team_ || game.IsNullEntity (mate.enemy_) || mate.enemy_ == new_enemy) {
          continue;
        }

        if (mate.pev->origin.distance_sq (pev->origin) >= ystl::sqrf (900.0f) || !SeesEnemy (mate.enemy_) ||
            !ShouldSwitchFocus (new_enemy, mate.enemy_)) {
          continue;
        }

        // several mates may offer a target, take the most threatening one
        const float score = EngagementScore (mate.enemy_);

        if (focus == nullptr || score > focus_score) {
          focus = mate.enemy_;
          focus_score = score;
        }
      }

      if (focus != nullptr && target_switch_timer_.elapsed ()) {
        new_enemy = focus;
        target_switch_timer_.start (1.5f);
      }
    }
    enemy_update_timer_.start (UsesKnife () ? 1.25f : 0.85f);
  }

  if (new_enemy != nullptr && (game.IsPlayerEntity (new_enemy) || (cv_attack_monsters && game.IsMonsterEntity (new_enemy)))) {
    bots.SetEnemySpotted (true);

    aim_flags_ |= AimFlags::Enemy;
    states_ |= Sense::SeeingEnemy;

    // if enemy is still visible and in field of view, keep it keep track of when we last saw an enemy
    if (new_enemy == enemy_) {
      see_enemy_timer_.start ();

      // zero out reaction time
      actual_reaction_time_ = 0.0f;
      last_enemy_ = new_enemy;
      last_enemy_origin_ = new_enemy->v.origin;

      // keep the shared team contact fresh while the enemy stays in sight
      bots.ReportTeamContact (team_, new_enemy, new_enemy->v.origin, 1);

      return true;
    }
    else {
      // the notice meter has already taken the time to make the enemy out (with the skill in it), only a short start of the hand is left then
      enemy_surprise_timer_.start (cv_notice_model ? ystl::min (actual_reaction_time_, 0.15f) : actual_reaction_time_);

      // zero out reaction time
      actual_reaction_time_ = 0.0f;
      enemy_ = new_enemy;
      last_enemy_ = new_enemy;
      enemy_body_part_set_ = nullptr;
      last_enemy_origin_ = new_enemy->v.origin;
      enemy_reachable_timer_.invalidate ();

      // broadcast the fresh contact to the rest of the team
      bots.ReportTeamContact (team_, new_enemy, new_enemy->v.origin, NumEnemiesNear (new_enemy->v.origin, 1024.0f));

      // keep track of when we last saw an enemy
      see_enemy_timer_.start ();

      if (!(old_buttons_ & IN_ATTACK)) {
        return true;
      }

      // alert teammates watching this bot that have no enemy of their own
      for (auto &other : bots) {
        if (!other.is_alive_ || other.team_ != team_ || &other == this) {
          continue;
        }

        if (other.see_enemy_timer_.greater_than (2.0f) && game.IsNullEntity (other.last_enemy_) && util.IsVisible (pev->origin, other.Ent ()) &&
            other.IsInViewCone (pev->origin)) {

          other.last_enemy_ = new_enemy;
          other.last_enemy_origin_ = new_enemy->v.origin;
          other.see_enemy_timer_.start ();
          other.states_ |= (Sense::SuspectEnemy | Sense::HearingEnemy);
          other.aim_flags_ |= AimFlags::LastEnemy;
        }
      }
      return true;
    }
  }
  else if (!game.IsNullEntity (enemy_)) {
    new_enemy = enemy_;
    last_enemy_ = new_enemy;

    if (!game.IsAliveEntity (new_enemy)) {
      enemy_ = nullptr;
      enemy_body_part_set_ = nullptr;

      // shoot at dying players if no new enemy to give some more human-like illusion
      if (see_enemy_timer_.less_than (0.1f)) {
        if (!UsesSniper ()) {
          shoot_at_dead_timer_.start (ystl::clamp (agression_level_ * 1.25f, 0.15f, 0.25f));
          actual_reaction_time_ = 0.0f;
          states_ |= Sense::SuspectEnemy;

          return true;
        }
        return false;
      }

      else if (!shoot_at_dead_timer_.elapsed ()) {
        actual_reaction_time_ = 0.0f;
        states_ |= Sense::SuspectEnemy;

        return true;
      }
      return false;
    }
  }

  return false;
}

ystl::Vector Bot::GetBodyOffsetError (edict_t *target, float distance) {
  if (game.IsNullEntity (target)) {
    return nullptr;
  }

  if (aim_error_timer_.elapsed ()) {
    // noob (0) -> divisor 640, easy (1) -> 1280, normal (2) -> 2560, etc
    const float hit_error = distance / (ystl::max (0.5f + static_cast<float> (difficulty_), 1.0f) * 1280.0f);
    const auto &maxs = target->v.maxs, &mins = target->v.mins;

    aim_last_error_ = ystl::Vector (rg (mins.x * hit_error, maxs.x * hit_error), rg (mins.y * hit_error, maxs.y * hit_error),
      rg (mins.z * hit_error * 0.5f, maxs.z * hit_error * 0.5f));

    const auto &aim_error = difficulty_data_->aim_error;
    aim_last_error_ += ystl::Vector (rg (-aim_error.x, aim_error.x), rg (-aim_error.y, aim_error.y), rg (-aim_error.z, aim_error.z));

    aim_error_timer_.start (rg (0.4f, 0.8f));
  }
  return aim_last_error_;
}

ystl::Vector Bot::GetAimFocusOffset (edict_t *target, float distance) {
  // per difficulty (noob..expert): half-life of the focus, gain from sweep rate to focus, cap in degrees
  struct FocusTune {
    float half_life;
    float gain;
    float cap;
  };
  static constexpr FocusTune kTune[] = {
    { 1.6f, 0.35f, 10.0f }, // noob
    { 1.2f, 0.30f, 8.0f  }, // easy
    { 0.9f, 0.25f, 6.0f  }, // normal
    { 0.6f, 0.20f, 4.0f  }, // hard
    { 0.3f, 0.15f, 2.0f  }, // expert
  };
  if (game.IsNullEntity (target)) {
    return nullptr;
  }
  const auto &tune = kTune[ystl::clamp (ystl::to_underlying (difficulty_), 0, 4)];
  const float now = game.Time ();
  const float dt = ystl::clamp (now - aim_focus_time_, 0.0f, 0.25f);
  aim_focus_time_ = now;

  // the focus fades while the target stays still in our view
  aim_focus_deg_ = ystl::max (0.0f, aim_focus_deg_ * (1.0f - dt / tune.half_life));

  // a target sweeping across our view raises the focus; for small steps the chord between unit vectors is the angle
  const ystl::Vector dir = (target->v.origin - GetEyesPos ()).normalize ();

  if (!aim_focus_dir_.empty () && dt > 0.0f) {
    const float sweep_deg = (dir - aim_focus_dir_).length () * 57.2958f / dt;
    aim_focus_deg_ = ystl::min (tune.cap, ystl::max (aim_focus_deg_, sweep_deg * tune.gain));
  }
  aim_focus_dir_ = dir;

  // the error rotates around the view axis, re-rolled on a short timer so it does not look like a fixed offset
  if (aim_focus_turn_timer_.elapsed ()) {
    aim_focus_theta_ = rg (0.0f, 6.2831853f);
    aim_focus_turn_timer_.start (rg (0.4f, 0.8f));
  }
  const float radius = distance * ystl::deg2rad (aim_focus_deg_);

  return ystl::Vector (ystl::cosf (aim_focus_theta_) * radius, ystl::sinf (aim_focus_theta_) * radius, 0.0f);
}

ystl::Vector Bot::GetEnemyBodyOffset () {
  // the purpose of this function, is to make bot aiming not so ideal

  // without visibility data reuse the last known enemy origin
  if (!enemy_parts_) {
    if (enemy_origin_.empty () && !last_enemy_origin_.empty () && !game.IsNullEntity (last_enemy_) && has_flag (states_, Sense::SuspectEnemy)) {
      return last_enemy_origin_ + GetBodyOffsetError (last_enemy_, last_enemy_origin_.distance (pev->origin));
    }
    return enemy_origin_.empty () ? last_enemy_origin_ : enemy_origin_;
  }
  const float distance = enemy_->v.origin.distance (pev->origin);

  // work on a local copy so we don't corrupt visibility state for other code
  auto vis_parts = enemy_parts_;

  // do not aim at head, at long distance (only if not using sniper weapon)
  if (has_flag (vis_parts, Visibility::Body) && !UsesSniper () && distance > 1000.0f + static_cast<float> (Skill ()) * 10.0f) {
    vis_parts &= ~Visibility::Head;
  }

  // do not aim at head while close enough to enemy and having sniper
  else if (distance < 800.0f && UsesSniper ()) {
    vis_parts &= ~Visibility::Head;
  }

  ystl::Vector spot = enemy_->v.origin;

  // velocity-based lead prediction for non-sniper non-knife at distance
  ystl::Vector compensation = nullptr;

  if (!UsesSniper () && !UsesKnife () && distance > kSprayDistance) {
    compensation = (enemy_->v.velocity - pev->velocity) * frame_interval_ * 1.8f;
    compensation.z = 0.0f;
  }

  // get the correct head origin
  const auto head_origin = [&] (edict_t *e) -> ystl::Vector {
    return ystl::Vector { e->v.origin.x, e->v.origin.y, e->v.absmin.z + e->v.size.z * 0.81f };
  };

  if (game.IsPlayerEntity (enemy_)) {
    // now take in account different parts of enemy body
    if (has_flag (vis_parts, Visibility::Head) && has_flag (vis_parts, Visibility::Body)) {
      auto headshot_pct = difficulty_data_->headshot_pct;

      // cache pause state to avoid multiple expensive calls
      const bool should_pause = NeedToPauseFiring (distance);
      const bool recoil_high = IsRecoilHigh ();

      // with too much recoil, shotgun, or when pause is needed, reduce headshot chance
      if (recoil_high || should_pause) {
        headshot_pct = distance > kSprayDistance ? 6 : ystl::min (headshot_pct, 20);
      }

      // re-roll head or body choice on a slow timer to keep aim steady
      if (enemy_body_part_set_ != enemy_) {
        if (head_roll_timer_.elapsed ()) {
          head_roll_timer_.start (rg (0.5f, 1.0f));
          enemy_body_part_set_ = rg.chance (headshot_pct) ? enemy_ : nullptr;
        }
      }
      else if (recoil_high || should_pause) {
        enemy_body_part_set_ = nullptr; // break head lock for the duration of the spray
      }

      if (enemy_body_part_set_ == enemy_) {
        spot = head_origin (enemy_);

        if (UsesSniper ()) {
          spot.z -= pev->view_ofs.z * 0.15f;
        }
      }
      else {
        spot = enemy_->v.origin;

        // expert aims high on body (toward neck), use enemy's size rather than bot's own view offset
        if (difficulty_ == Difficulty::Expert) {
          spot.z += enemy_->v.size.z * 0.1f;
        }
      }
    }
    else if (has_flag (vis_parts, Visibility::Body)) {
      spot = enemy_->v.origin;
    }
    else if (has_flag (vis_parts, Visibility::Other)) {
      spot = enemy_origin_;
    }
    else if (has_flag (vis_parts, Visibility::Head)) {
      spot = head_origin (enemy_);
    }
  }
  spot += compensation;

  // knife always aims center mass for skilled bots
  if (UsesKnife () && difficulty_ >= Difficulty::Normal) {
    spot = enemy_origin_;
  }

  // weapon/stance bias applies to the whole enemy, not just the head
  if (game.IsPlayerEntity (enemy_)) {
    spot += GetAimBias (distance);
  }

  // add recoil compensation for non-sniper weapons before setting m_lastenemyorigin
  if (!UsesSniper () && !UsesKnife () && distance > kSprayDistance) {
    // pull aim down to counter recoil using smoothed punch angle
    const float target = ystl::tanf (ystl::deg2rad (pev->punchangle.x)) * distance;
    recoil_compensation_ += (target - recoil_compensation_) * ystl::min (1.0f, frame_interval_ * 10.0f);

    spot.z -= recoil_compensation_;
  }
  else {
    recoil_compensation_ = 0.0f;
  }

  last_enemy_origin_ = spot;

  // add some error to unskilled bots
  if (difficulty_ < Difficulty::Normal) {
    spot += GetBodyOffsetError (enemy_, distance);
  }

  // every bot's eye lags behind a target that sweeps across its view
  spot += GetAimFocusOffset (enemy_, distance);
  return spot;
}

ystl::Vector Bot::GetAimBias (float distance) const {
  AimProfile profile {};
  profile.weapon = weapon_type_;
  profile.distance = distance;
  profile.stance = IsDucking () ? AimStance::Crouching : (pev->velocity.length2d () > 50.0f ? AimStance::Moving : AimStance::Standing);
  profile.exposure = IsDucking () ? AimExposure::Hidden : (has_flag (aim_flags_, AimFlags::Camp) ? AimExposure::Peek : AimExposure::Open);

  const float skill = static_cast<float> (Skill ()) / 100.0f;
  return aim_layer_.Compute (profile) * (1.0f - 0.5f * skill);
}

bool Bot::IsFriendInLineOfFire (float distance) const {
  // bot can't hurt teammates if friendly fire is disabled
  if (!mp_friendlyfire) {
    return false;
  }

  const ystl::Vector eye_pos = GetEyesPos ();
  const ystl::Vector forward = pev->v_angle.forward ();
  const ystl::Vector trace_end = eye_pos + forward * distance;

  // also check if any teammate is within the firing cone, incl. ones just behind the cover we're firing through
  const float distance_sq = ystl::sqrf (distance + 256.0f);

  // fixed cone (~18 degrees); deriving it from the endpoint on the view ray degenerates to a single line
  constexpr float kFriendlyFireConeDot = 0.95f;

  for (const auto &client : clients) {
    if (!client.IsTeammate (team_, Ent ())) {
      continue;
    }

    const ystl::Vector &friend_origin = client.ent->v.origin;
    const float friend_dist_sq = friend_origin.distance_sq (pev->origin);

    // check if friend is within range and in the firing cone
    if (friend_dist_sq <= distance_sq && util.ViewDot (Ent (), friend_origin) >= kFriendlyFireConeDot) {
      return true;
    }
  }

  // trace line to check for direct hits on teammates
  Trace::Result tr {};
  trace.Line (eye_pos, trace_end, TraceIgnore::None, Ent (), &tr);

  if (game.IsPlayerEntity (tr.hit) && tr.hit != Ent ()) {
    if (game.GetPlayerTeam (tr.hit) == team_ && game.IsAliveEntity (tr.hit)) {
      return true;
    }
  }
  return false;
}

void Bot::FocusEnemy () {
  if (game.IsNullEntity (enemy_)) {
    return;
  }

  // aim for the head and/or body
  look_at_ = GetEnemyBodyOffset ();

  if (!enemy_surprise_timer_.elapsed ()) {
    return;
  }
  const float distance_sq = look_at_.distance_sq2d (GetEyesPos ()); // how far away is the enemy scum?

  const float dot = util.ViewDot (Ent (), enemy_origin_);
  const float enemy_dot = util.ViewDot (enemy_, pev->origin);

  if (distance_sq < ystl::sqrf (128.0f) && !UsesSniper ()) {
    if (UsesKnife ()) {
      if (distance_sq < ystl::sqrf (80.0f)) {
        wants_to_fire_ = true;
      }
      else {
        wants_to_fire_ = false;
      }
    }
    else if (dot > 0.80f) {
      wants_to_fire_ = true;
    }
    else {
      wants_to_fire_ = false;
    }
  }
  else {
    if (dot < 0.90f) {
      wants_to_fire_ = false;
    }
    else {
      if (UsesKnife ()) {
        wants_to_fire_ = true;
      }
      else {
        // enemy faces bot?
        if (enemy_dot >= 0.90f) {
          wants_to_fire_ = true;
        }
        else {
          if (dot > 0.99f) {
            wants_to_fire_ = true;
          }
          else {
            wants_to_fire_ = false;
          }
        }
      }
    }

    // fire anyway at close distance
    if (distance_sq < ystl::sqrf (90.0f)) {
      wants_to_fire_ = true;
    }
  }
}

void Bot::AttackMovement () {
  // no enemy? no need to do strafing
  if (game.IsNullEntity (enemy_)) {
    return;
  }

  // use enemy as dest origin if with knife
  if (UsesKnife ()) {
    dest_origin_ = enemy_->v.origin;
  }

  if (last_used_nodes_timer_.elapsed_time () < -frame_interval_) {
    return;
  }

  // use actual distance to enemy, not to aim point (which has error/compensation offset)
  const auto distance_sq = pev->origin.distance_sq (enemy_->v.origin);

  auto approach = 0;

  if (UsesKnife ()) {
    approach = 100;
  }
  else if (has_flag (states_, Sense::SuspectEnemy) && !has_flag (states_, Sense::SeeingEnemy)) {
    approach = 49;
  }
  else if (reload_data_.is_reloading) {
    approach = 29;
  }
  else {
    approach = static_cast<int> (health_value_ * agression_level_);

    // snipers should hold position, not rush
    if (UsesSniper () && approach > 49) {
      approach = 49;
    }
  }
  const bool is_enemy_cone = IsInViewCone (enemy_->v.origin);

  // only take cover when the enemy can see the bot
  if (!IsKnifeMode ()) {
    if (has_flag (states_, Sense::SeeingEnemy) && approach < 30 && cover_search_timer_.elapsed () &&
        (is_enemy_cone || reload_data_.is_reloading)) {

      StartTask (TaskId::SeekCover, TaskPri::kSeekCover, kInvalidNodeIndex, 0.0f, true);

      if (!CheckWallOnBehind ()) {
        move_speed_ = -MaxSpeed ();
      }
    }
    else if (approach < 50) {
      move_speed_ = 0.0f;
    }
    else {
      move_speed_ = MaxSpeed ();
    }
  }
  const bool is_full_view = all_flags (enemy_parts_, Visibility::Head | Visibility::Body);

  if (fight_style_check_timer_.elapsed ()) {
    // snipers should stay put when they have a shot lined up
    if (UsesSniper () && !reload_data_.is_reloading && !sniper_stop_timer_.elapsed ()) {
      fight_style_ = Fight::Stay;
    }
    else if (UsesRifle () || UsesSubmachine () || UsesHeavy ()) {
      const auto rand = rg (1, 100);
      const bool enemy_weapon_is_sniper = (static_cast<uint32_t> (enemy_->v.weapons) & dod::SniperMask ()) != 0;
      const auto group_of_enemies = distance_sq < ystl::sqrf (768.0f) && IsGroupOfEnemies (enemy_->v.origin, 384.0f);

      if (distance_sq < ystl::sqrf (768.0f)) {
        fight_style_ = Fight::Strafe;
      }
      else if (distance_sq < ystl::sqrf (1024.0f)) {
        if (group_of_enemies || (enemy_weapon_is_sniper && is_enemy_cone)) {
          fight_style_ = Fight::Strafe;
        }
        else if (rand < (UsesSubmachine () ? 50 : 30)) {
          fight_style_ = Fight::Strafe;
        }
        else {
          fight_style_ = Fight::Stay;
        }
      }
      else {
        if (group_of_enemies || (enemy_weapon_is_sniper && is_enemy_cone)) {
          fight_style_ = Fight::Strafe;
        }
        else if (rand < (UsesSubmachine () ? 80 : 90)) {
          fight_style_ = Fight::Stay;
        }
        else {
          fight_style_ = Fight::Strafe;
        }
      }
    }
    else if (UsesKnife ()) {
      fight_style_ = Fight::Strafe;
    }
    else {
      fight_style_ = Fight::Stay;
    }

    // do not try to strafe while ducking
    if ((IsDucking () || IsInNarrowPlace ()) || (!is_full_view && !fire_hurts_friend_)) {
      fight_style_ = Fight::Stay;
    }
    const auto pistol_strafe_distance = kSprayDistanceX2;

    // fire hurts friend value here is from previous frame, but acceptable, and saves us alot of cpu cycles
    if (approach < 30 || fire_hurts_friend_ ||
        (UsesPistol () && distance_sq < ystl::sqrf (pistol_strafe_distance) && is_enemy_cone)) {
      fight_style_ = Fight::Strafe;
    }
    fight_style_check_timer_.start (rg (1.0f, 3.0f));
  }

  if (distance_sq < ystl::sqrf (96.0f) && !UsesKnife ()) {
    move_speed_ = -MaxSpeed ();
  }

  // knife: always strafe when close to dodge, keep running forward when far
  if ((UsesKnife () && is_enemy_cone)) {
    if (distance_sq < ystl::sqrf (100.0f)) {
      fight_style_ = Fight::Strafe;
    }
  }

  if (fight_style_ == Fight::Strafe) {
    auto swap_dodge_direction = [&] () {
      dodge_strafe_dir_ = (dodge_strafe_dir_ == Dodge::Left ? Dodge::Right : Dodge::Left);
    };

    // record strafe start time and origin for stuck detection
    auto commit_strafe = [&] () {
      combat_stuck_check_timer_.start ();
      last_combat_strafe_origin_ = pev->origin;
    };

    auto strafe_update_delay = [] () {
      return ystl::rg (0.3f, 0.8f);
    };

    // to start strafing, we have to first figure out if the target is on the left side or right side
    if (strafe_set_timer_.elapsed ()) {
      const ystl::Vector dir_to_point = (pev->origin - enemy_->v.origin).normalize2d ();
      const ystl::Vector right_side = enemy_->v.v_angle.right ().normalize2d ();

      if ((dir_to_point | right_side) < 0.0f) {
        dodge_strafe_dir_ = Dodge::Right;
      }
      else {
        dodge_strafe_dir_ = Dodge::Left;
      }

      if (rg.chance (30)) {
        swap_dodge_direction ();
      }
      strafe_set_timer_.start (strafe_update_delay ());
      commit_strafe ();
    }
    const float wall_check_dist = ystl::min (134.0f, ystl::sqrtf (distance_sq) * 0.25f);

    const bool wall_on_right = CheckWallOnRight (wall_check_dist);
    const bool wall_on_left = CheckWallOnLeft (wall_check_dist);

    if (dodge_strafe_dir_ == Dodge::Left) {
      if (!wall_on_left) {
        strafe_speed_ = -MaxSpeed ();
      }
      else if (!wall_on_right) {
        swap_dodge_direction ();

        strafe_set_timer_.start (strafe_update_delay ());
        commit_strafe ();
        strafe_speed_ = MaxSpeed ();
      }
      else {
        strafe_speed_ = 0.0f;
        strafe_set_timer_.start (strafe_update_delay ());
        commit_strafe ();
      }
    }
    else {
      if (!wall_on_right) {
        strafe_speed_ = MaxSpeed ();
      }
      else if (!wall_on_left) {
        swap_dodge_direction ();

        strafe_set_timer_.start (strafe_update_delay ());
        commit_strafe ();
        strafe_speed_ = -MaxSpeed ();
      }
      else {
        strafe_speed_ = 0.0f;
        strafe_set_timer_.start (strafe_update_delay ());
        commit_strafe ();
      }
    }

    // detect if combat strafe is stuck (not actually moving sideways since direction was committed)
    if (combat_stuck_check_timer_.greater_than (0.25f) && !ystl::fzero (strafe_speed_)) {
      const float strafe_moved = last_combat_strafe_origin_.distance_sq2d (pev->origin);

      if (strafe_moved < 4.0f && pev->velocity.length2d () > 0.0f) {
        swap_dodge_direction ();
        commit_strafe ();
        strafe_set_timer_.start (strafe_update_delay ());
      }
    }

    // do not move if inside "corridor"
    if (wall_on_right && wall_on_left && !UsesKnife ()) {
      strafe_speed_ = 0.0f;
      move_speed_ = 0.0f;

      strafe_set_timer_.start (3.0f);
      dodge_strafe_dir_ = Dodge::None;
    }

    // we're setting strafe speed regardless of move angles, so not resetting forward move here cause bots to behave strange
    if (!UsesKnife () && approach >= 30) {
      move_speed_ = 0.0f;
    }

    if (difficulty_ >= Difficulty::Normal && distance_sq < ystl::sqrf (kSprayDistance) && (reload_data_.is_reloading || health_value_ < 35.0f) &&
        jump_time_ + 5.0f < game.Time () && IsOnFloor () && pev->velocity.length2d () > 150.0f && !UsesSniper () && is_enemy_cone) {

      pev->button |= IN_JUMP;
    }
  }
  else if (fight_style_ == Fight::Stay) {
    // a knife bot that settled into stay at point-blank range just
    // stands still next to the enemy, keep closing the gap instead
    if ((UsesKnife ()) && distance_sq < ystl::sqrf (128.0f)) {
      move_speed_ = MaxSpeed ();
      strafe_speed_ = 0.0f;
    }
    else {
      const bool already_ducking = !duck_timer_.elapsed () || IsDucking () || ((pev->button | pev->oldbuttons) & IN_DUCK);

      if (already_ducking) {
        duck_timer_.start (frame_interval_ * 3.0f);
      }
      else if ((distance_sq > ystl::sqrf (kSprayDistanceX2) && HasPrimaryWeapon ()) && is_full_view && GetTaskId () != TaskId::SeekCover &&
               GetTaskId () != TaskId::Hunt) {

        // skilled bots duck at long range for accuracy, noobs don't think of it
        if (difficulty_ >= Difficulty::Normal) {
          const int enemy_nearest_index = graph.GetNearest (enemy_->v.origin);

          if (vistab.VisibleBothSides (current_node_index_, enemy_nearest_index, VisIndex::Crouch)) {
            duck_timer_.start (frame_interval_ * 3.0f);
          }
        }
      }
      move_speed_ = 0.0f;
      strafe_speed_ = 0.0f;
    }
  }

  // day of defeat: a far enemy is closed in on from cover to cover (the bots stood in the open and shot at the enemies across the map)
  DodAdvance (distance_sq, approach);

  if (reload_data_.is_reloading) {
    move_speed_ = -MaxSpeed ();

    // only force unduck if we're not behind cover, ducking while reloading behind cover is beneficial
    if (is_enemy_cone) {
      duck_timer_.invalidate ();
    }
  }

  if (!IsInWater () && !IsOnLadder () && (!ystl::fzero (move_speed_) || !ystl::fzero (strafe_speed_))) {
    ystl::Vector right {}, forward {};
    pev->v_angle.angle_vectors (&forward, &right, nullptr);

    const ystl::Vector front = forward * move_speed_ * 0.2f;
    const ystl::Vector side = right * strafe_speed_ * 0.2f;
    const ystl::Vector spot = pev->origin + front + side + pev->velocity * frame_interval_;

    if (IsNotSafeToMove (spot)) {
      // try reversing strafe first, only reverse forward if strafe alone doesn't help
      const ystl::Vector strafe_fix = pev->origin + front + right * -strafe_speed_ * 0.2f + pev->velocity * frame_interval_;

      if (!IsNotSafeToMove (strafe_fix)) {
        strafe_speed_ = -strafe_speed_;
      }
      else {
        strafe_speed_ = -strafe_speed_;
        move_speed_ = -move_speed_;
      }
      pev->button &= ~IN_JUMP;
    }
  }
  IgnoreCollision ();
}

bool Bot::IsKnifeMode () {
  return (UsesKnife () && !HasAnyWeapons ()) ||
         (has_flag (states_, Sense::SeeingEnemy) && UsesKnife () && !HasAnyAmmo ());
}

bool Bot::IsGroupOfEnemies (const ystl::Vector &location, float radius) {
  int num_players = 0;

  // needs a square radius
  const float radius_sq = ystl::sqrf (radius);

  // search the world for enemy players
  for (const auto &client : clients) {
    if (!client.IsUsedAndAlive () || client.IsSameTeam (team_)) {
      continue;
    }

    if (client.IsInRadius (location, radius_sq)) {
      if (!SeesEntity (client.origin)) {
        continue;
      }
      ++num_players;
    }
  }

  if (num_players < 2) {
    return false;
  }
  return true;
}

float Bot::CalculateScaleFactor (edict_t *ent) const {
  const ystl::Vector ent_size = ent->v.maxs - ent->v.mins;
  const float ent_area = 2.0f * (ent_size.x * ent_size.y + ent_size.y * ent_size.z + ent_size.x * ent_size.z);

  const ystl::Vector bot_size = pev->maxs - pev->mins;
  const float bot_area = 2.0f * (bot_size.x * bot_size.y + bot_size.y * bot_size.z + bot_size.x * bot_size.z);

  return ent_area / bot_area;
}

bool Bot::IsEnemyInSight (ystl::Vector &end_pos) {
  Trace::Result aim_hit_tr {};
  trace.Model (GetEyesPos (), GetEyesPos () + pev->v_angle.forward () * kInfiniteDistance, 0, enemy_, &aim_hit_tr);

  if (aim_hit_tr.hit != enemy_) {
    return false;
  }
  end_pos = aim_hit_tr.end_pos;
  return true;
}

bool Bot::IsEnemyNoticeable (float range) {
  // no attention to spare while climbing
  if (IsOnLadder ()) {
    return false;
  }
  const float speed_sq = enemy_->v.velocity.length_sq ();

  // sprinting enemies give themselves away at any distance
  if (speed_sq > ystl::sqrf (200.0f)) {
    return true;
  }

  // spotting odds {near, far} by gait and posture
  struct GaitOdds {
    float near_chance;
    float far_chance;
  };

  static constexpr GaitOdds kOdds[2][2] = {
    { { 100.0f, 10.0f }, { 80.0f, 5.0f }  },
    { { 100.0f, 75.0f }, { 90.0f, 60.0f } },
  };

  const bool walking = speed_sq > ystl::sqrf (30.0f);
  const bool crouching = (enemy_->v.flags & FL_DUCKING) == FL_DUCKING;
  const auto odds = kOdds[walking][crouching];

  // obvious up close, fading with distance
  const float distance_share = ystl::clamp ((range - 300.0f) / 700.0f, 0.0f, 1.0f);
  float chance = odds.near_chance + (odds.far_chance - odds.near_chance) * distance_share;

  // only the visible share of the target counts
  float shown = 0.0f;

  if (has_flag (enemy_parts_, Visibility::Body)) {
    shown += 40.0f;
  }

  if (has_flag (enemy_parts_, Visibility::Head)) {
    shown += 10.0f;
  }

  if (has_flag (enemy_parts_, Visibility::Other)) {
    shown += rg (10.0f, 25.0f);
  }
  chance *= shown / 100.0f;

  // skill sets the floor, alertness raises the ceiling
  chance += 0.5f + 0.5f * static_cast<float> (Skill ());

  if (agression_level_ > fear_level_) {
    chance += 50.0f;
  }
  chance = ystl::max (0.1f, chance * ystl::abs (agression_level_ - fear_level_));

  return rg (0.0f, 100.0f) < chance;
}

bool Bot::IsEnemyThreat () {
  if (game.IsNullEntity (enemy_) || has_flag (states_, Sense::SuspectEnemy) || GetTaskId () == TaskId::SeekCover) {
    return false;
  }

  // if bot is camping, he should be firing anyway and not leaving his position
  if (GetTaskId () == TaskId::Camp) {
    return false;
  }

  auto is_on_attack_distance = [&] (edict_t *e, const float distance) -> bool {
    const float distance_sq = e->v.origin.distance_sq (pev->origin);

    if (distance_sq < ystl::sqrf (distance)) {
      return true;
    }

    // knife users need to chase from further away to close the gap
    if (UsesKnife () && distance_sq < ystl::sqrf (distance)) {
      return true;
    }
    return false;
  };

  // if enemy is near or facing us directly
  if (is_on_attack_distance (enemy_, 256.0f) || (!UsesKnife () && IsInViewCone (enemy_->v.origin))) {
    return true;
  }
  return false;
}

bool Bot::ReactOnEnemy () {
  // the purpose of this function is check if task has to be interrupted because an enemy is near (run attack actions then)

  if (!IsEnemyThreat ()) {
    return false;
  }

  // enemy could have disconnected between isenemythreat and here
  if (game.IsNullEntity (enemy_)) {
    is_enemy_reachable_ = false;
    return false;
  }

  if (enemy_reachable_timer_.elapsed ()) {
    const auto line_dist = enemy_->v.origin.distance (pev->origin);

    if (IsEnemyNoticeable (line_dist)) {
      is_enemy_reachable_ = true;
    }
    else {
      int own_index = current_node_index_;

      if (own_index == kInvalidNodeIndex) {
        own_index = FindNearestNode ();
      }
      const auto enemy_index = graph.GetNearest (enemy_->v.origin);
      const auto path_dist = planner.PreciseDistance (own_index, enemy_index);

      is_enemy_reachable_ = (path_dist - line_dist <= 112.0f) && !IsOnLadder ();
    }
    enemy_reachable_timer_.start (0.75f);
  }

  if (is_enemy_reachable_) {
    nav_timer_.start (); // override existing movement by attack movement
    return true;
  }
  return false;
}

} // namespace bot
