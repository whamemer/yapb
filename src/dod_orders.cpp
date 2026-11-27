//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

namespace {

// the table of the server (s_VoiceCommands of dlls/dod_shared.cpp): the names of the voice commands by their numbers; the server only plays the voice and the hand signal of a command,
// what it means for the bots is decided here (the bots of Sturmbot did the same)
constexpr const char *kVoiceNames[] = { "", "voice_attack", "voice_hold", "voice_fallback", "voice_left", "voice_right", "voice_sticktogether", "voice_cover", "voice_usegrens",
  "voice_ceasefire", "voice_yessir", "voice_negative", "voice_backup", "voice_fireinhole", "voice_grenade", "voice_sniper", "voice_fireleft", "voice_fireright", "voice_areaclear",
  "voice_gogogo", "voice_displace", "voice_enemyahead", "voice_enemybehind", "voice_mgahead", "voice_moveupmg", "voice_needammo", "voice_usebazooka", "voice_bazookaspotted" };

constexpr int kVoiceCount = static_cast<int> (sizeof (kVoiceNames) / sizeof (kVoiceNames[0]));

constexpr float kHearing = 1200.0f; // how far the bots hear a voice command of a player or of a friend
constexpr int kBackupResponders = 2; // how many bots answer the call of a bot for backup

// 1 allies, 2 axis: the number the server uses for the teams
int OrderSide (Team team) {
  return team == Team::Allies ? 1 : 2;
}

struct Heard {
  Bot *bot {};
  float distance {};
};

} // namespace

int dod::VoiceIndex (ystl::StringRef command) {
  for (int i = 1; i < kVoiceCount; ++i) {
    if (command == kVoiceNames[i]) {
      return i;
    }
  }
  return 0;
}

const char *dod::VoiceName (int index) {
  return index > 0 && index < kVoiceCount ? kVoiceNames[index] : nullptr;
}

void Manager::OnPlayerVoice (ystl::StringRef command, ystl::StringRef argument, edict_t *ent) {
  if (game.IsNullEntity (ent)) {
    return;
  }
  const int slot = game.IndexOfPlayer (ent);

  if (slot < 0 || slot >= kGameMaxPlayers) {
    return;
  }
  const float now = game.Time ();
  int voice = 0;

  // the voice menus: the choice is the next menuselect, and the server makes the voice command S + 9 * (menu - 1) of it
  if (command.starts_with ("voice_menu")) {
    const int menu = command.size () > 10 ? static_cast<int> (command.chars ()[10]) - '0' : 0;

    if (menu >= 1 && menu <= 3) {
      voice_menu_[slot] = menu;
      voice_menu_time_[slot] = now;
    }
    return;
  }

  if (command == "menuselect") {
    const int choice = argument.as<int> ();

    if (voice_menu_[slot] > 0 && now - voice_menu_time_[slot] < 8.0f && choice >= 1 && choice <= 9) {
      voice = choice + 9 * (voice_menu_[slot] - 1);
    }
    voice_menu_[slot] = 0;
  }
  else {
    voice = dod::VoiceIndex (command);
  }

  if (voice > 0) {
    GiveVoiceOrder (ent, voice);
  }
}

void Manager::GiveVoiceOrder (edict_t *caller, int voice) {
  auto order = DodOrder::None;

  int cap = 0;
  float seconds = 0.0f;
  bool release = false;

  switch (voice) {
  case kDodVoiceStickTogether:
    order = DodOrder::Follow;
    cap = 4;
    seconds = 120.0f;
    break;

  case kDodVoiceBackup:
    order = DodOrder::Backup;
    cap = 5;
    seconds = 25.0f;
    break;

  case kDodVoiceHold:
    order = DodOrder::Hold;
    cap = 5;
    seconds = 90.0f;
    break;

  case kDodVoiceFallback:
    order = DodOrder::Fallback;
    cap = 8;
    seconds = 20.0f;
    break;

  // the rest of the orders send the bots on to the goals of the map
  case kDodVoiceAttack:
  case kDodVoiceGoGoGo:
  case kDodVoiceDisplace:
    release = true;
    break;

  default:
    return;
  }

  if (!game.IsAliveEntity (caller)) {
    return;
  }
  const Team team = clients[caller].team;

  if (team != Team::Allies && team != Team::Axis) {
    return;
  }
  const ystl::Vector origin = caller->v.origin;

  // the bots of the team that hear it, the nearest first
  ystl::Array<Heard> heard {};

  for (auto &bot : bots_) {
    if (!bot.is_alive_ || bot.team_ != team) {
      continue;
    }
    const float distance = bot.pev->origin.distance (origin);

    if (distance <= kHearing) {
      heard.push (Heard { &bot, distance });
    }
  }

  for (size_t i = 1; i < heard.size (); ++i) {
    const Heard item = heard[i];

    size_t at = i;

    while (at > 0 && heard[at - 1].distance > item.distance) {
      heard[at] = heard[at - 1];
      --at;
    }
    heard[at] = item;
  }

  if (release) {
    for (auto &item : heard) {
      if (item.bot->dod_order_ != DodOrder::None) {
        item.bot->DodDropOrder ();
      }
    }
    return;
  }
  int taken = 0;

  for (auto &item : heard) {
    if (taken >= cap) {
      break;
    }

    if (!item.bot->DodCanTakeOrder ()) {
      continue;
    }
    item.bot->DodTakeOrder (order, caller, origin, seconds);

    // the nearest bot that took it answers: "yes sir"
    if (taken++ == 0) {
      item.bot->DodVoice ("voice_yessir", 0.5f, true);
    }
  }
}

void Manager::CallBackup (Bot *caller) {
  // a bot that cannot take the point alone calls for backup: the nearest two bots that are free go to it
  if (!caller || !caller->is_alive_) {
    return;
  }
  ystl::Array<Heard> heard {};

  for (auto &bot : bots_) {
    // (a bot that carries out the order of a player does not leave it for the call of a bot)
    if (&bot == caller || !bot.is_alive_ || bot.team_ != caller->team_ || bot.dod_order_ != DodOrder::None || !bot.DodCanTakeOrder ()) {
      continue;
    }
    const float distance = bot.pev->origin.distance (caller->pev->origin);

    if (distance <= kHearing) {
      heard.push (Heard { &bot, distance });
    }
  }

  for (int taken = 0; taken < kBackupResponders; ++taken) {
    int best = -1;

    for (size_t i = 0; i < heard.size (); ++i) {
      if (heard[i].bot && (best < 0 || heard[i].distance < heard[static_cast<size_t> (best)].distance)) {
        best = static_cast<int> (i);
      }
    }

    if (best < 0) {
      break;
    }
    heard[static_cast<size_t> (best)].bot->DodTakeOrder (DodOrder::Backup, caller->Ent (), caller->pev->origin, 25.0f);
    heard[static_cast<size_t> (best)].bot = nullptr;
  }
}

bool Bot::DodCanTakeOrder () const {
  // a bot with a post of its own (the guard of a point, a spot of its role, the breakable it shoots, an object it carries or sends home, a machine gun deployed) does not leave it
  return is_alive_ && !dod_carry_ && !dod_defend_ && dod_spot_ < 0 && !dod_recover_ && dod_destroy_ < 0 && !IsDodMgDeployed ();
}

void Bot::DodTakeOrder (DodOrder order, edict_t *owner, const ystl::Vector &pos, float seconds) {
  dod_order_ = order;
  dod_order_owner_ = owner;
  dod_order_pos_ = pos;
  dod_order_until_ = game.Time () + seconds;
  dod_order_fresh_ = true;

  dod_order_watch_.clear ();

  // fall back: to the spawn of the side
  if (order == DodOrder::Fallback) {
    const auto &spawn = dod::SpawnCenter (OrderSide (team_));

    dod_order_owner_ = nullptr;
    dod_order_pos_ = spawn.empty () ? pos : spawn;
  }

  // hold: the bot watches the way the player looked when he gave the order
  if (order == DodOrder::Hold && !game.IsNullEntity (owner)) {
    dod_order_watch_ = owner->v.origin + owner->v.view_ofs + owner->v.v_angle.forward () * 800.0f;
  }
}

void Bot::DodDropOrder () {
  dod_order_ = DodOrder::None;
  dod_order_owner_ = nullptr;
  dod_order_fresh_ = true; // the bot drops its walk and its hold at the next think, the goals of the map are chosen again
}

int Bot::DodOrderGoal () {
  if (dod_order_ == DodOrder::None) {
    return kInvalidNodeIndex;
  }
  const bool owner_alive = !game.IsNullEntity (dod_order_owner_) && game.IsAliveEntity (dod_order_owner_);

  // the place: the player (he may move on), or the place the order named
  ystl::Vector target = dod_order_pos_;

  if ((dod_order_ == DodOrder::Follow || dod_order_ == DodOrder::Backup) && owner_alive) {
    target = dod_order_owner_->v.origin;
  }
  float radius = 260.0f;

  switch (dod_order_) {
  case DodOrder::Follow:
    radius = 220.0f;
    break;

  case DodOrder::Backup:
    radius = 180.0f;
    break;

  case DodOrder::Hold:
    radius = 200.0f;
    break;

  default:
    break;
  }

  // (the goal search clears the watch point, the hold sets it again)
  dod_watch_ = dod_order_ == DodOrder::Hold ? dod_order_watch_ : ystl::Vector {};

  return DodNodeNear (target, radius);
}

int Bot::DodNodeNear (const ystl::Vector &target, float radius) {
  // a node near the place that no friend goes to and the bot can walk to; several bots take different ones
  int candidates[16] {};
  int count = 0;

  for (const auto node : graph.GetNearestInRadius (radius, target, 16)) {
    if (count < 16 && graph.Exists (node) && !IsOccupiedNode (node) && DodReachable (node)) {
      candidates[count++] = node;
    }
  }

  if (count > 0) {
    return candidates[rg (0, count - 1)];
  }
  const int nearest = graph.GetNearest (target);

  return graph.Exists (nearest) && DodReachable (nearest) ? nearest : kInvalidNodeIndex;
}

void Bot::DodOrderTick () {
  if (dod_order_ == DodOrder::None && !dod_order_fresh_) {
    return;
  }
  const float now = game.Time ();
  const bool owner_alive = !game.IsNullEntity (dod_order_owner_) && game.IsAliveEntity (dod_order_owner_);

  // the order is over: the time is out, the bot died, the player it follows is dead
  if (dod_order_ != DodOrder::None && (!is_alive_ || now > dod_order_until_ || (dod_order_ == DodOrder::Follow && !owner_alive))) {
    DodDropOrder ();
  }

  // a new order or the end of one: the walk and the hold the bot was in are dropped, the goal is chosen again
  if (dod_order_fresh_) {
    const auto task = GetTaskId ();

    // a bot in a fight (or in any task that is not a walk or a hold) finishes it first: the flag stays and the order takes the bot at the next think that is free
    if (task != TaskId::Normal && task != TaskId::MoveTo && task != TaskId::Camp) {
      return;
    }
    dod_order_fresh_ = false;

    if (task == TaskId::Camp) {
      CompleteTask ();
    }
    ClearSearchNodes ();

    prev_goal_index_ = kInvalidNodeIndex;
    Task ()->data = kInvalidNodeIndex;

    return;
  }

  // the player moved on from the place the bot goes to or stays at: follow
  if ((dod_order_ == DodOrder::Follow || dod_order_ == DodOrder::Backup) && owner_alive) {
    dod_order_pos_ = dod_order_owner_->v.origin;

    const float gap = graph.Exists (chosen_goal_index_) ? graph[chosen_goal_index_].origin.distance2d (dod_order_pos_) : kInfiniteDistance;

    if (gap > 350.0f && now - dod_order_regoal_ > 1.5f && (GetTaskId () == TaskId::Camp || GetTaskId () == TaskId::Normal || GetTaskId () == TaskId::MoveTo)) {
      dod_order_regoal_ = now; // new goals are not chosen more often than that while the player walks

      if (GetTaskId () == TaskId::Camp) {
        CompleteTask ();
      }
      ClearSearchNodes ();

      prev_goal_index_ = kInvalidNodeIndex;
      Task ()->data = kInvalidNodeIndex;
    }
  }
}

void Bot::DodVoice (const char *command, float gap, bool force) {
  // a voice command of the game: the server plays the voice and the hand signal for everybody who is near; the bots do not talk all the time (the arbiter of the team speech and a pause
  // of their own), a team that is not allowed to talk stays silent
  const float now = game.Time ();

  if (!is_alive_ || now - dod_voice_time_ < gap || !cv_voice_commands) {
    return;
  }

  if (!force && !bots.TryTeamSpeech (team_, 2.0f, SpeechTopic::Enemy, SpeechPriority::Normal)) {
    return;
  }
  dod_voice_time_ = now;
  dod_voice_said_ = command;

  IssueCommand ("%s", command);
}

void Bot::DodCallouts () {
  // what the bot sees, told to its friends the way a player does: a machine gun, a sniper, an enemy that has spotted the bot (the bots of Sturmbot were fixed for talking too much and
  // for calling what was not there: only when friends are near, once for an enemy, not at once after the last call)
  if (!is_alive_ || game.IsNullEntity (enemy_)) {
    return;
  }
  const float now = game.Time ();

  // the enemy is in view, or the bot has just been hit (by the enemy it knows of: where the fire comes from is told then)
  const bool seen = has_flag (states_, Sense::SeeingEnemy);
  const bool hurt = now - dod_hurt_time_ < 1.2f && game.IsAliveEntity (enemy_);

  if (!seen && !hurt) {
    return;
  }

  if (now - dod_callout_time_ < 3.0f || (dod_callout_enemy_ == enemy_ && now - dod_callout_time_ < 20.0f)) {
    return;
  }

  if (NumFriendsNear (pev->origin, 900.0f) == 0) {
    return;
  }
  const float distance = pev->origin.distance (enemy_->v.origin);
  const auto *entry = dod::FindClass (enemy_->v.playerclass);
  const bool deployed = enemy_->v.iuser3 == kDodStanceProneDeployed || ystl::fequal (enemy_->v.vuser1.x, kDodSandbagDeployed);

  const char *call = nullptr;

  if (seen && entry && entry->role == DodClassRole::Machinegun && (deployed || distance > 500.0f)) {
    call = "voice_mgahead";
  }
  else if (seen && entry && entry->role == DodClassRole::Sniper && distance > 500.0f) {
    call = "voice_sniper";
  }
  else if (seen && distance < 1200.0f && util.ViewDot (enemy_, GetEyesPos ()) > 0.9f) {
    call = "voice_enemyahead"; // the enemy looks at the bot: it has been spotted
  }
  else if (hurt && distance < 1500.0f) {
    // the bot is hit by an enemy that is not in front of it: behind (more than 120 degrees from where the bot looks), or to a side (55..120 degrees)
    const float to_x = enemy_->v.origin.x - pev->origin.x;
    const float to_y = enemy_->v.origin.y - pev->origin.y;
    const float length = ystl::sqrtf (to_x * to_x + to_y * to_y);

    if (length > 1.0f) {
      const float radians = ystl::deg2rad (pev->v_angle.y);
      const float front = (to_x * ystl::cosf (radians) + to_y * ystl::sinf (radians)) / length;
      const float left = (ystl::cosf (radians) * to_y - ystl::sinf (radians) * to_x) / length; // positive: the enemy is on the left hand

      if (front < -0.5f) {
        call = "voice_enemybehind";
      }
      else if (front < 0.57f) {
        call = left > 0.0f ? "voice_fireleft" : "voice_fireright";
      }
    }
  }

  if (!call) {
    return;
  }
  dod_callout_enemy_ = enemy_;
  dod_callout_time_ = now;

  DodVoice (call, 3.0f, false);
}

} // namespace bot
