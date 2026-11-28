//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

// the classes of the server (g_ClassInfo, g_ParaClassInfo) the bot takes: the number, the command, the cvar of the limit, the role, the faction;
// left out: the mortars (9, 20, 26), the server does not let anybody choose them
static constexpr DodClassEntry kDodClassTable[] = {
  { 1, "cls_garand", "mp_limitalliesgarand", DodClassRole::Rifle, DodFaction::Us },
  { 2, "cls_carbine", "mp_limitalliescarbine", DodClassRole::Rifle, DodFaction::Us },
  { 3, "cls_tommy", "mp_limitalliesthompson", DodClassRole::Smg, DodFaction::Us },
  { 4, "cls_grease", "mp_limitalliesgreasegun", DodClassRole::Smg, DodFaction::Us },
  { 5, "cls_spring", "mp_limitalliesspring", DodClassRole::Sniper, DodFaction::Us },
  { 6, "cls_bar", "mp_limitalliesbar", DodClassRole::Machinegun, DodFaction::Us },
  { 7, "cls_30cal", "mp_limitallies30cal", DodClassRole::Machinegun, DodFaction::Us },
  { 8, "cls_bazooka", "mp_limitalliesbazooka", DodClassRole::Rocket, DodFaction::Us },

  { 10, "cls_k98", "mp_limitaxiskar", DodClassRole::Rifle, DodFaction::Axis },
  { 11, "cls_k43", "mp_limitaxisk43", DodClassRole::Rifle, DodFaction::Axis },
  { 12, "cls_mp40", "mp_limitaxismp40", DodClassRole::Smg, DodFaction::Axis },
  { 13, "cls_mp44", "mp_limitaxismp44", DodClassRole::Smg, DodFaction::Axis },
  { 14, "cls_k98s", "mp_limitaxisscopedkar", DodClassRole::Sniper, DodFaction::Axis },
  { 15, "cls_fg42", "mp_limitaxisfg42", DodClassRole::Machinegun, DodFaction::Axis },
  { 16, "cls_fg42_s", "mp_limitaxisfg42s", DodClassRole::Sniper, DodFaction::Axis },
  { 17, "cls_mg34", "mp_limitaxismg34", DodClassRole::Machinegun, DodFaction::Axis },
  { 18, "cls_mg42", "mp_limitaxismg42", DodClassRole::Machinegun, DodFaction::Axis },
  { 19, "cls_pschreck", "mp_limitaxispschreck", DodClassRole::Rocket, DodFaction::Axis },

  { 21, "cls_enfield", "mp_limitbritlight", DodClassRole::Rifle, DodFaction::Brit },
  { 22, "cls_sten", "mp_limitbritassault", DodClassRole::Smg, DodFaction::Brit },
  { 23, "cls_enfields", "mp_limitbritsniper", DodClassRole::Sniper, DodFaction::Brit },
  { 24, "cls_bren", "mp_limitbritmg", DodClassRole::Machinegun, DodFaction::Brit },
  { 25, "cls_piat", "mp_limitbritpiat", DodClassRole::Rocket, DodFaction::Brit },
};

// the composition of the team the bots keep to, in the order of DodClassRole: rifles, submachine guns, machine guns, snipers, launchers
static constexpr float kDodRoleRatio[] = { 0.40f, 0.30f, 0.15f, 0.08f, 0.07f };

const DodClassEntry *dod::FindClass (int index) {
  for (const auto &entry : kDodClassTable) {
    if (entry.index == index) {
      return &entry;
    }
  }
  return nullptr;
}

int Bot::DodPickClass (int exclude) const {
  // the class for the team as it is now: the role the team has the fewest of by the composition it should have, then a class of the role that
  // the limits and the masks of the server (mp_limit..., mp_alliesclasses, mp_axisclasses, mp_combinemglimits) let the bot take
  constexpr int kRoles = static_cast<int> (DodClassRole::Count);

  const bool allies = team_ == Team::Allies;
  const bool brit = (dod_allies_code_ & 4) != 0;
  const bool axis_para = (dod_axis_code_ & 1) != 0;
  const auto faction = allies ? (brit ? DodFaction::Brit : DodFaction::Us) : DodFaction::Axis;

  // the players by the class they play, the team and the occupancy of every class
  int in_role[kRoles] {};
  int on_class[28] {};
  int team_size = 0;

  for (const auto &client : clients) {
    if (!client.IsUsed () || client.ent == Ent ()) {
      continue;
    }
    int played = client.ent->v.playerclass;

    // a bot that has asked for a class but has not spawned yet counts with the class it asked for: several bots added at once all see the
    // same empty team otherwise and pick independently
    if (const auto *other = bots[client.ent]) {
      if (other->dod_class_ > 0) {
        played = other->dod_class_;
      }
    }

    if (played < 1 || played > 27) {
      continue;
    }
    ++on_class[played];

    if (client.team == team_) {
      if (const auto *entry = dod::FindClass (played)) {
        ++in_role[static_cast<int> (entry->role)];
      }
      ++team_size;
    }
  }
  ConVarRef combine_var ("mp_combinemglimits");
  const bool combine_mg = combine_var.Exists () && combine_var.Value<int> () > 0;

  ConVarRef mask_var (allies ? "mp_alliesclasses" : "mp_axisclasses");
  const int mask = mask_var.Exists () ? ystl::max (mask_var.Value<int> (), -1) : -1;

  auto limit_of = [] (const char *name) {
    ConVarRef var (name);
    return var.Exists () ? var.Value<int> () : -1;
  };

  auto allowed = [&] (const DodClassEntry &entry) {
    if (entry.faction != faction || entry.index == exclude) {
      return false;
    }

    // the fg42, plain and scoped, is a class of the paratroopers
    if ((entry.index == 15 || entry.index == 16) && !axis_para) {
      return false;
    }
    const int shift = allies ? (brit ? entry.index - 21 : entry.index - 1) : entry.index - 10;

    if (((mask >> (shift & 31)) & 1) == 0) {
      return false;
    }
    int limit = limit_of (entry.limit_cvar);
    int existing = on_class[entry.index];

    // the two machine guns of the axis can share their limit
    if (combine_mg && (entry.index == 17 || entry.index == 18)) {
      const auto *other = dod::FindClass (entry.index == 17 ? 18 : 17);

      limit += limit_of (other->limit_cvar);
      existing += on_class[other->index];
    }
    return !(limit >= 0 && limit <= existing);
  };

  // the role the team lacks: the composition it should have with this bot in it, less the players that play the role. A bot that changes its class leaves a hole, and the pick
  // closes the biggest one; the roles within a third of a player of the biggest hole are drawn by their share of the composition, so the teams do not look cloned. A team with
  // a breakable to break (the tanks of dod_jagd) lacks launchers until it has them, the others cannot hurt it: one for a small team, a quarter of a team of three and more
  // and two at least (two launchers of a team of twelve did not get across dod_vicenza to the jeeps alive in ten minutes)
  constexpr int kLauncherRole = static_cast<int> (DodClassRole::Rocket);
  constexpr float kNone = -1000.0f;

  const float launchers =
    dod::NeedsLaunchers (allies ? 1 : 2) ? (team_size >= 3 ? ystl::max (2.0f, ystl::floorf (static_cast<float> (team_size) * 0.25f + 0.5f)) : 1.0f) : 0.0f;

  float lack[kRoles] {};
  float most = kNone;

  for (int role = 0; role < kRoles; ++role) {
    bool available = false;

    for (const auto &entry : kDodClassTable) {
      if (static_cast<int> (entry.role) == role && allowed (entry)) {
        available = true;
        break;
      }
    }
    lack[role] = kNone;

    if (!available) {
      continue;
    }
    lack[role] = kDodRoleRatio[role] * static_cast<float> (team_size + 1) - static_cast<float> (in_role[role]);

    if (role == kLauncherRole) {
      lack[role] = ystl::max (lack[role], launchers - static_cast<float> (in_role[role]));
    }
    most = ystl::max (most, lack[role]);
  }

  if (most <= kNone) {
    return 0;
  }

  // the launchers a team with a breakable needs are taken first and for sure, not drawn among the roles near the biggest hole: the third
  // bazooka of the allies of dod_vicenza went to a rifle and two did not get to the tiger
  if (launchers > static_cast<float> (in_role[kLauncherRole]) && lack[kLauncherRole] > kNone) {
    for (int role = 0; role < kRoles; ++role) {
      lack[role] = role == kLauncherRole ? lack[role] : kNone;
    }
    most = lack[kLauncherRole];
  }
  float total = 0.0f;

  for (int role = 0; role < kRoles; ++role) {
    if (lack[role] > kNone && lack[role] >= most - 0.34f) {
      total += kDodRoleRatio[role];
    }
  }
  float roll = rg (0.0f, total);
  int chosen_role = 0;

  for (int role = 0; role < kRoles; ++role) {
    if (lack[role] <= kNone || lack[role] < most - 0.34f) {
      continue;
    }
    chosen_role = role;
    roll -= kDodRoleRatio[role];

    if (roll <= 0.0f) {
      break;
    }
  }

  // a class of the role, all the same
  int candidates[sizeof (kDodClassTable) / sizeof (kDodClassTable[0])] {};
  int count = 0;

  for (const auto &entry : kDodClassTable) {
    if (static_cast<int> (entry.role) == chosen_role && allowed (entry)) {
      candidates[count++] = entry.index;
    }
  }
  const int picked = count > 0 ? candidates[rg (0, count - 1)] : 0;

  static constexpr const char *kRoleNames[] = { "rifle", "smg", "machinegun", "sniper", "rocket" };

  ctrl.Msg ("Bot %s takes %s (%s) for the %s: the team has %d rifles, %d smg, %d machine guns, %d snipers, %d launchers.", pev->netname.chars (),
    picked ? dod::FindClass (picked)->command : "nothing", kRoleNames[chosen_role],
    allies ? (brit ? "british" : "americans") : "axis", in_role[0], in_role[1], in_role[2], in_role[3], in_role[4]);

  return picked;
}

void Bot::DodSetClass (int index) {
  const auto *entry = dod::FindClass (index);

  dod_class_refused_ = false;
  dod_class_time_ = game.Time ();
  ++dod_class_tries_;

  // nothing fits the limits of the server: the server picks one itself
  if (!entry) {
    dod_class_ = 0;
    IssueCommand ("cls_random");
    return;
  }
  dod_class_ = entry->index;
  IssueCommand ("%s", entry->command);
}

void Bot::DodJoinClass () {
  // the team is chosen: the class, then the wait for it to be taken (the spawn may take a wave of the team)
  if (!dod_class_chosen_) {
    dod_class_chosen_ = true;
    dod_class_tries_ = 0;
    DodSetClass (DodPickClass (0));

    return;
  }

  // the server said the class is full (two bots asked for it in the same moment): the next one
  if (dod_class_refused_ && dod_class_tries_ < 5) {
    DodSetClass (DodPickClass (dod_class_));
    return;
  }

  // alive, or no answer for long: the class is the business of the server from here
  if (game.IsAliveEntity (Ent ()) || game.Time () - dod_class_time_ > 8.0f) {
    dod_class_tries_ = 0;
    not_started_ = false;

    // the bot is in the game: some of them greet the others when they see somebody
    if (rg.chance (20)) {
      need_to_send_welcome_chat_ = true;
    }
  }
}

void Bot::DodClassTick () {
  // a dead bot: the answer of the server about a class it asked for, and the tilt (the deaths in a row without a kill make it change the class)
  if (dod_class_refused_ && dod_class_tries_ < 5) {
    DodSetClass (DodPickClass (dod_class_));
    return;
  }

  if (dod_deaths_row_ < dod_tilt_limit_) {
    return;
  }
  const int current = pev->playerclass;

  dod_deaths_row_ = 0;
  dod_tilt_limit_ = rg (3, 4);
  dod_class_tries_ = 0;

  // a launcher of a team that has a breakable to break stays a launcher: there is one class of it, the change gave up the tanks of dod_jagd
  if (const auto *entry = dod::FindClass (current); entry && entry->role == DodClassRole::Rocket && dod::NeedsLaunchers (team_ == Team::Allies ? 1 : 2)) {
    return;
  }

  if (const int index = DodPickClass (current)) {
    DodSetClass (index);
  }
}

void MessageDispatch::NetMsgGameRules () {
  // the mode of the map for the player: the allies are british (4) or paratroopers (1), the axis are paratroopers (1)

  enum args {
    allies = 0,
    axis = 1,
    min = 2
  };

  if (args_.size () < min || !bot_) {
    return;
  }
  bot_->dod_allies_code_ = args_[allies].long_;
  bot_->dod_axis_code_ = args_[axis].long_;
}

void MessageDispatch::NetMsgDodTextMsg () {
  // the text the game prints for the player: the answer "the class is full" to a class that was asked for, and the ask of the clan match for the ready signal of the teams (a message
  // to everybody, its third argument is the signal)

  enum args {
    msg = 1,
    signal = 2,
    min = 2
  };

  if (args_.size () < min) {
    return;
  }

  // the second argument is a string in the messages of the game, the pointer is checked so a number never gets read as one
  if (reinterpret_cast<uintptr_t> (args_[msg].chars_) < 0x10000) {
    return;
  }

  if (ystl::StringRef (args_[msg].chars_) == "#clan_ready_rules") {
    const bool has_signal = args_.size () > signal && reinterpret_cast<uintptr_t> (args_[signal].chars_) >= 0x10000;

    bots.OnClanReady (has_signal ? ystl::StringRef (args_[signal].chars_) : ystl::StringRef {});
    return;
  }

  if (ystl::StringRef (args_[msg].chars_) == "#clan_warmup_rules") {
    bots.OnClanWarmup ();
    return;
  }

  if (!bot_) {
    return;
  }

  if (ystl::StringRef (args_[msg].chars_) == "#game_class_limit") {
    bot_->dod_class_refused_ = true;
  }
}

} // namespace bot
