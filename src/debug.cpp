//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

ystl::StringRef DebugPanel::NoiseName (Noise noise) {
  // pick the most descriptive flag set on the noise, single-bit lookup
  struct NoiseName {
    Noise flag;
    ystl::StringRef name;
  };

  static constexpr NoiseName kNames[] {
    { Noise::WeaponFire, "WeaponFire" },
    { Noise::Explosion,  "Explosion"  },
    { Noise::Ricochet,   "Ricochet"   },
    { Noise::Footstep,   "Footstep"   },
    { Noise::HitFall,    "HitFall"    },
    { Noise::Pickup,     "Pickup"     },
    { Noise::Door,       "Door"       },
    { Noise::Broke,      "Broke"      },
    { Noise::Ammo,       "Ammo"       },
    { Noise::Misc,       "Misc"       },
  };

  for (const auto &entry : kNames) {
    if (has_flag (noise, entry.flag)) {
      return entry.name;
    }
  }
  return "None";
}

ystl::StringRef DebugPanel::PersonalityName (Personality personality) {
  switch (personality) {
  case Personality::Rusher:
    return "Rusher";

  case Personality::Careful:
    return "Careful";

  case Personality::Normal:
  default:
    return "Normal";
  }
}

ystl::String DebugPanel::KeysName (int buttons) {
  // build a space separated list of the movement/action keys currently held
  ystl::String result {};

  struct KeyName {
    int button;
    ystl::StringRef name;
  };

  static constexpr KeyName kKeys[] {
    { IN_FORWARD,   "Fwd"    },
    { IN_BACK,      "Back"   },
    { IN_MOVELEFT,  "Left"   },
    { IN_MOVERIGHT, "Right"  },
    { IN_JUMP,      "Jump"   },
    { IN_DUCK,      "Duck"   },
    { IN_ATTACK,    "Fire"   },
    { IN_ATTACK2,   "Fire2"  },
    { IN_USE,       "Use"    },
    { IN_RELOAD,    "Reload" },
  };

  for (const auto &key : kKeys) {
    if (buttons & key.button) {
      if (!result.empty ()) {
        result.append (' ');
      }
      result.append (key.name);
    }
  }
  return result.empty () ? ystl::String ("-") : result;
}

ystl::String DebugPanel::AimFlagsName (AimFlags flags) {
  // build a pipe separated list of the active aim flags
  ystl::String result {};

  struct AimName {
    AimFlags flag;
    ystl::StringRef name;
  };

  static constexpr AimName kNames[] {
    { AimFlags::Nav,         "NAV"      },
    { AimFlags::Camp,        "CAMP"     },
    { AimFlags::PredictPath, "PREDICT"  },
    { AimFlags::LastEnemy,   "LAST"     },
    { AimFlags::Entity,      "ENTITY"   },
    { AimFlags::Enemy,       "ENEMY"    },
    { AimFlags::Grenade,     "GRENADE"  },
    { AimFlags::Override,    "OVERRIDE" },
    { AimFlags::Danger,      "DANGER"   },
  };

  for (const auto &entry : kNames) {
    if (has_flag (flags, entry.flag)) {
      if (!result.empty ()) {
        result.append ('|');
      }
      result.append (entry.name);
    }
  }
  return result.empty () ? ystl::String ("NONE") : result;
}

ystl::String DebugPanel::SenseName (Sense states) {
  // build a pipe separated list of the active sense flags
  ystl::String result {};

  struct SenseName {
    Sense flag;
    ystl::StringRef name;
  };

  static constexpr SenseName kNames[] {
    { Sense::SeeingEnemy,    "SEE"     },
    { Sense::HearingEnemy,   "HEAR"    },
    { Sense::SuspectEnemy,   "SUSPECT" },
    { Sense::PickupItem,     "PICKUP"  },
  };

  for (const auto &entry : kNames) {
    if (has_flag (states, entry.flag)) {
      if (!result.empty ()) {
        result.append ('|');
      }
      result.append (entry.name);
    }
  }
  return result.empty () ? ystl::String ("NONE") : result;
}

void DebugPanel::Reset () {
  for (auto &channel : rows_) {
    for (auto &row : channel) {
      row.clear ();
    }
  }
}

void DebugPanel::Render (edict_t *overlay_entity, ystl::StringRef spectating_name) {
  if (game.IsNullEntity (overlay_entity)) {
    return;
  }

  constexpr float kTopInset = 0.25f;
  constexpr float kSideInset = 0.015f;

  const auto make_params = [] (float x, float y, int channel, int r, int g, int b) {
    hudtextparms_t params {
      .x = x,
      .y = y,
      .effect = 0,
      .r1 = static_cast<uint8_t> (r),
      .g1 = static_cast<uint8_t> (g),
      .b1 = static_cast<uint8_t> (b),
      .a1 = 1,
      .r2 = static_cast<uint8_t> (r),
      .g2 = static_cast<uint8_t> (g),
      .b2 = static_cast<uint8_t> (b),
      .a2 = 1,
      .fadeinTime = 0.0f,
      .fadeoutTime = 0.0f,
      .holdTime = kHoldTime,
      .fxTime = 0.0f,
      .channel = channel,
    };
    return params;
  };

  // compose each column: append its channels and their rows
  for (auto &panel : panels_) {
    panel.clear ();
  }

  // center column gets a small header with the spectated bot name
  panels_[ystl::to_underlying (DebugColumn::Center)].appendf ("Debug panel\nspectating %s\n", spectating_name);

  // walk channels in fixed order so the layout stays stable
  for (const auto &info : kChannels) {
    auto &panel = panels_[ystl::to_underlying (info.column)];
    const auto channel = ystl::to_underlying (info.channel);

    panel.appendf ("\n%s\n", info.title);

    for (const auto &row : rows_[channel]) {
      if (!row.empty ()) {
        panel.append (row);
        panel.append ('\n');
      }
      else {
        panel.append ('\n');
      }
    }
  }

  // parse overlay color from the cvar, fall back to white on bad input
  int r = 255, g = 255, b = 255;
  auto color = ystl::String (cv_debug_overlay_color.As<ystl::StringRef> ()).split (" ");

  if (color.size () >= 3) {
    r = ystl::clamp (color[0].as<int> (), 0, 255);
    g = ystl::clamp (color[1].as<int> (), 0, 255);
    b = ystl::clamp (color[2].as<int> (), 0, 255);
  }

  // send the three panels to their screen columns, channel 0 means auto-slot rotation
  game.SendHudMessage (overlay_entity, make_params (kSideInset, kTopInset, 1, r, g, b), panels_[ystl::to_underlying (DebugColumn::Left)]);
  game.SendHudMessage (overlay_entity, make_params (-1.0f, kTopInset, 2, r, g, b), panels_[ystl::to_underlying (DebugColumn::Center)]);
  game.SendHudMessage (
    overlay_entity, make_params (1.0f - kSideInset, kTopInset, 3, r, g, b), panels_[ystl::to_underlying (DebugColumn::Right)]);
}

void DebugPanel::Update (Bot *bot) {
  if (!bot) {
    return;
  }

  Reset ();

  // EYES: enemy tracking and aim state
  if (!game.IsNullEntity (bot->enemy_)) {
    Set (DebugChannel::Eyes, 0, "Enemy: %s", bot->enemy_->v.netname.chars ());
    Set (DebugChannel::Eyes, 1, "Dist: %.0f", bot->enemy_->v.origin.distance (bot->pev->origin));
  }
  else if (!game.IsNullEntity (bot->last_enemy_)) {
    Set (DebugChannel::Eyes, 0, "Last enemy: %s", bot->last_enemy_->v.netname.chars ());
  }
  else {
    Set (DebugChannel::Eyes, 0, "No enemy");
  }
  Set (DebugChannel::Eyes, 2, "FOV: %.1f", bot->IsInFov (bot->dest_origin_ - bot->GetEyesPos ()));
  Set (DebugChannel::Eyes, 3, "Aim: %s", AimFlagsName (bot->aim_flags_).chars ());

  // EARS: sound memory and heard enemy
  Set (DebugChannel::Ears, 0, "Heard: %s", !game.IsNullEntity (bot->heard_enemy_) ? bot->heard_enemy_->v.netname.chars () : "none");
  Set (DebugChannel::Ears, 1, "States: %s", SenseName (bot->states_).chars ());

  // recent sounds, newest first, with type and age
  const auto now = game.Time ();
  int row = 2;

  for (int i = 0; i < BehaviorData::kSoundMemorySize && row < static_cast<int> (Rows); ++i) {
    const auto index = (bot->sound_memory_head_ - 1 - i + BehaviorData::kSoundMemorySize) % BehaviorData::kSoundMemorySize;
    const auto &mem = bot->sound_memory_[index];

    if (mem.source == nullptr || mem.time + 5.0f < now) {
      continue;
    }
    Set (DebugChannel::Ears, row, "%s @ %.0f (%.1fs)", NoiseName (mem.type), mem.pos.distance (bot->pev->origin), now - mem.time);
    ++row;
  }

  // BODY: stuck / terrain
  Set (DebugChannel::Body, 0, "Stuck: %s", bot->IsStuckState () ? "YES" : "no");
  Set (DebugChannel::Body, 1, "Terrain check: %s", bot->check_terrain_ ? "yes" : "no");
  Set (DebugChannel::Body, 2, "Health: %.0f Armor: %.0f", bot->pev->health, bot->pev->armorvalue);

  // LEGS: buttons and speeds
  Set (DebugChannel::Legs, 0, "Move: %.0f Strafe: %.0f", bot->move_speed_, bot->strafe_speed_);
  Set (DebugChannel::Legs, 1, "Keys: %s", KeysName (bot->pev->button));
  Set (DebugChannel::Legs, 2, "Msec: %.0f Starved: %d", bot->last_command_msec_, bot->starved_commands_);

  // HAND: view angles and weapon
  Set (DebugChannel::Hand, 0, "v_angle (%.1f, %.1f)", bot->pev->v_angle.x, bot->pev->v_angle.y);
  Set (DebugChannel::Hand, 1, "ideal (%.1f, %.1f)", bot->ideal_angles_.x, bot->ideal_angles_.y);
  Set (DebugChannel::Hand, 2, "Weapon: %s", bot->GetWeaponName ());

  // CHAT: current chat buffers
  Set (DebugChannel::Chat, 0, "Say idx: %d", bot->say_text_buffer_.entity_index);
  Set (DebugChannel::Chat, 1, "Buffer: %s", bot->chat_buffer_.chars ());

  // COGNITION: personality, task and desire
  Set (DebugChannel::Cognition, 0, "Personality: %s", PersonalityName (bot->personality_));
  Set (DebugChannel::Cognition, 1, "Task: %s", bot->TaskName (bot->GetTaskId ()).chars ());

  // NAVIGATION: node and path state
  Set (DebugChannel::Navigation, 0, "Node: %d Goal: %d", bot->current_node_index_, bot->chosen_goal_index_);
  Set (DebugChannel::Navigation, 1, "Prev goal: %d", bot->prev_goal_index_);
  Set (DebugChannel::Navigation, 2, "Dest: %.0f %.0f %.0f", bot->dest_origin_.x, bot->dest_origin_.y, bot->dest_origin_.z);
}

void DebugPanel::Summary (Bot *bot) {
  if (!bot) {
    return;
  }
  static constexpr const char *kRoles[] = { "rifle", "smg", "machinegun", "sniper", "rocket" };

  const auto *entry = dod::FindClass (bot->pev->playerclass);

  ctrl.Msg ("   %-18s %-6s class %2d %-10s %-5s hp %3.0f stamina %3.0f%s task %-12s point %2d%s%s%s%s spot %2d breakable %2d object %2d | idle %2.0f s node %d goal %d (%s, task goal %d) at %.0f %.0f %.0f", bot->pev->netname.chars (),
    bot->team_ == Team::Allies ? "allies" : "axis", bot->pev->playerclass, entry ? kRoles[static_cast<int> (entry->role)] : "-", bot->is_alive_ ? "alive" : "dead", bot->pev->health,
    bot->pev->fuser4, bot->dod_sprint_ ? " sprints" : "",
    bot->TaskName (bot->GetTaskId ()).chars (), bot->dod_point_, bot->dod_defend_ ? " guard" : "", bot->dod_dash_ ? " dash" : "", bot->dod_carry_ ? " CARRIES" : "",
    bot->dod_recover_ ? " recovers" : "", bot->dod_spot_, bot->dod_destroy_, bot->dod_object_, bot->dod_idle_, bot->current_node_index_, bot->chosen_goal_index_, bot->dod_goal_why_, bot->Task ()->data, bot->pev->origin.x,
    bot->pev->origin.y, bot->pev->origin.z);

  // the fight: whom it fights, how far, and whether it sees him (a bot held in a fight it cannot finish)
  if (bot->GetTaskId () == TaskId::Attack) {
    ctrl.Msg ("      fights %s %s, %.0f units, %s%s, water level %d; weapon %d clip %d%s%s, max speed %.0f, shot in %.1f s, last shot %.0f s ago, last pull: %s, keys %s.",
      game.IsNullEntity (bot->enemy_) ? "" : bot->enemy_->v.classname.chars (), game.IsNullEntity (bot->enemy_) ? "nobody" : bot->enemy_->v.netname.chars (),
      game.IsNullEntity (bot->enemy_) ? 0.0f : bot->enemy_->v.origin.distance (bot->pev->origin), has_flag (bot->states_, Sense::SeeingEnemy) ? "seen" : "not seen",
      bot->wants_to_fire_ ? ", wants to fire" : "", bot->pev->waterlevel, bot->dod_weapon_, bot->dod_clip_, bot->IsDodRocketRaised () ? ", launcher up" : "",
      bot->fire_hurts_friend_ ? ", friend in the line" : "", bot->pev->maxspeed, bot->shoot_time_ - game.Time (), game.Time () - bot->dod_last_shot_,
      bot->dod_fire_why_ ? bot->dod_fire_why_ : "", KeysName (bot->pev->button).chars ());
  }

  // an order of a player the bot carries out
  if (bot->dod_order_ != DodOrder::None) {
    static constexpr const char *kOrders[] = { "none", "follows", "comes to the backup call of", "holds the place of", "falls back for" };

    ctrl.Msg ("      order: %s %s, %.0f s left.", kOrders[static_cast<int> (bot->dod_order_)],
      game.IsNullEntity (bot->dod_order_owner_) ? "the spawn" : bot->dod_order_owner_->v.netname.chars (), bot->dod_order_until_ - game.Time ());
  }

  // a bot that holds a sandbag zone: what the server needs for the zone (standing in the box, facing within the range of the yaw, a machine gun in the hands, not ducking)
  if (const auto *zone = bot->DodHeldZone ()) {
    float delta = ystl::abs (bot->pev->angles.y - static_cast<float> (zone->yaw));

    while (delta > 360.0f) {
      delta -= 360.0f;
    }

    if (delta > 180.0f) {
      delta = 360.0f - delta;
    }
    ctrl.Msg ("      sandbag zone: node %d (%.0f units from the place to stand), %.0f units from the place, %s, zone flag %.0f, stance %d, %s, weapon %d, face off the yaw by %.0f of %d degrees, %s.",
      zone->node, zone->node >= 0 && graph.Exists (zone->node) ? zone->stand.distance2d (graph[zone->node].origin) : -1.0f, zone->stand.distance2d (bot->pev->origin),
      dod::InSandbagBox (*zone, bot->pev->origin) ? "in the box" : "outside the box", bot->pev->vuser1.x, bot->pev->iuser3, (bot->pev->flags & FL_DUCKING) ? "ducking" : "standing",
      bot->dod_weapon_, delta, zone->range, bot->IsDodMgDeployed () ? "deployed" : "not deployed");
  }
}

void DebugPanel::Dump (Bot *bot) {
  if (!bot) {
    return;
  }
  const auto &pev = bot->pev;
  const auto eyes = bot->GetEyesPos ();

  ctrl.Msg ("Bot %s: %s, class %d, health %.0f, %s, weapon %d (clip %d%s).", pev->netname.chars (), bot->team_ == Team::Allies ? "allies" : "axis", pev->playerclass, pev->health,
    bot->is_alive_ ? "alive" : "dead", bot->dod_weapon_, bot->dod_clip_, bot->reload_data_.is_reloading ? ", reloading" : "");
  ctrl.Msg ("   task %s, node %d, goal %d, previous goal %d, destination %.0f %.0f %.0f, stuck %s.", bot->TaskName (bot->GetTaskId ()).chars (), bot->current_node_index_,
    bot->chosen_goal_index_, bot->prev_goal_index_, bot->dest_origin_.x, bot->dest_origin_.y, bot->dest_origin_.z, bot->IsStuckState () ? "yes" : "no");
  ctrl.Msg ("   at %.0f %.0f %.0f, speed %.0f, commanded move %.0f strafe %.0f, keys %s, %s%s, collision %d probe %d.", pev->origin.x, pev->origin.y, pev->origin.z,
    pev->velocity.length2d (), bot->move_speed_, bot->strafe_speed_, KeysName (pev->button).chars (), bot->IsOnFloor () ? "on the ground" : "off the ground",
    (pev->flags & FL_DUCKING) ? ", ducked" : "", static_cast<int> (bot->collision_state_), bot->coll_state_index_);
  ctrl.Msg ("   view yaw %.0f pitch %.0f, wanted yaw %.0f pitch %.0f, aim flags %s, looks at %.0f %.0f %.0f (%.0f units from the eyes), safe %.0f %.0f %.0f.", pev->v_angle.y, pev->v_angle.x,
    bot->ideal_angles_.y, bot->ideal_angles_.x, AimFlagsName (bot->aim_flags_).chars (), bot->look_at_.x, bot->look_at_.y, bot->look_at_.z, bot->look_at_.distance (eyes),
    bot->look_at_safe_.x, bot->look_at_safe_.y, bot->look_at_safe_.z);
  ctrl.Msg ("   senses %s, enemy %s (%.0f units), last enemy %s, heard %s.", SenseName (bot->states_).chars (),
    game.IsNullEntity (bot->enemy_) ? "none" : bot->enemy_->v.netname.chars (), game.IsNullEntity (bot->enemy_) ? 0.0f : bot->enemy_->v.origin.distance (pev->origin),
    game.IsNullEntity (bot->last_enemy_) ? "none" : bot->last_enemy_->v.netname.chars (), game.IsNullEntity (bot->heard_enemy_) ? "none" : bot->heard_enemy_->v.netname.chars ());
  ctrl.Msg ("   firing: wants %s, shoot time in %.1f s, shooting at a dead enemy %s, friend in the line %s, grenade %s.", bot->wants_to_fire_ ? "yes" : "no",
    bot->shoot_time_ - game.Time (), bot->shoot_at_dead_timer_.elapsed () ? "no" : "yes", bot->fire_hurts_friend_ ? "yes" : "no", bot->is_using_grenade_ ? "yes" : "no");

  ctrl.Msg ("   day of defeat: point %d%s%s, flank %d, breakable %d, object %d%s%s, spot %d (last %d), own class asked %d.", bot->dod_point_, bot->dod_defend_ ? " (guards)" : "",
    bot->dod_dash_ ? " (dash)" : "", bot->dod_flank_, bot->dod_destroy_, bot->dod_object_, bot->dod_carry_ ? " (carries)" : "", bot->dod_recover_ ? " (sends it home)" : "",
    bot->dod_spot_, bot->dod_spot_last_, bot->dod_class_);

  // what the engine sees round the body: the ground under it, the solid it is in, what stops it ahead (the way of the move) and above
  auto name_of = [] (edict_t *ent) -> ystl::String {
    if (ent == nullptr || ent->free) {
      return "nothing";
    }
    ystl::String text {};
    text.assignf ("%s%s%s #%d", ent->v.classname.chars (), ystl::strings.is_empty (ent->v.model.chars ()) ? "" : " ", ent->v.model.chars (), game.IndexOfEntity (ent));
    return text;
  };
  Trace::Result stand {}, crouch {}, ahead {}, above {}, below {};
  trace.Hull (pev->origin, pev->origin, TraceIgnore::Monsters, human_hull, bot->Ent (), &stand);
  trace.Hull (pev->origin, pev->origin, TraceIgnore::Monsters, head_hull, bot->Ent (), &crouch);

  const auto hull = (pev->flags & FL_DUCKING) ? head_hull : human_hull;
  auto way = bot->dest_origin_ - pev->origin;
  way.z = 0.0f;
  const auto step = way.normalize2d () * 24.0f;

  trace.Hull (pev->origin, pev->origin + step, TraceIgnore::Monsters, hull, bot->Ent (), &ahead);
  trace.Hull (pev->origin, pev->origin + ystl::Vector (0.0f, 0.0f, 24.0f), TraceIgnore::Monsters, hull, bot->Ent (), &above);
  trace.Hull (pev->origin, pev->origin - ystl::Vector (0.0f, 0.0f, 64.0f), TraceIgnore::Monsters, hull, bot->Ent (), &below);

  ctrl.Msg ("   engine: ground %s; in the solid standing %s crouched %s; ahead %.2f (%s, normal %.2f %.2f %.2f); above %.2f (%s); below to %.1f (%s, normal z %.2f).",
    name_of (pev->groundentity).chars (), stand.start_solid ? "yes" : "no", crouch.start_solid ? "yes" : "no", ahead.fraction,
    name_of (ahead.hit).chars (), ahead.plane_normal.x, ahead.plane_normal.y, ahead.plane_normal.z, above.fraction, name_of (above.hit).chars (),
    below.end_pos.z, name_of (below.hit).chars (), below.plane_normal.z);
}

} // namespace bot
