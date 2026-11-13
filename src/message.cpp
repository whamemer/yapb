//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

void MessageDispatch::NetMsgAmmoX () {
  // this message is sent whenever ammo amounts are adjusted (up or down)

  enum args {
    arg_index = 0,
    value = 1,
    min = 2
  };

  // check the minimum states
  if (args_.size () < min || !bot_) {
    return;
  }
  const auto ammo_index = args_[arg_index].long_;

  if (ammo_index >= 0 && ammo_index < MAX_AMMO_SLOTS) {
    bot_->ammo_[ammo_index] = args_[value].long_; // store it away
  }
}

void MessageDispatch::NetMsgDeathMsg () {
  // this message gets sent when player kills player

  enum args {
    killer = 0,
    victim = 1,
    min = 2
  };

  // check the minimum states
  if (args_.size () < min) {
    return;
  }

  // the tilt of the bots of day of defeat: the deaths in a row without a kill make a bot change its class
  if (args_[victim].long_ > 0) {
    if (auto *dead_bot = bots[game.EntityOfIndex (args_[victim].long_)]) {
      ++dead_bot->dod_deaths_row_;

      // the spot the bot held learns it (dod::SpotValueCost)
      dead_bot->DodSpotNote (DodSpotEvent::Death);
    }
  }

  if (args_[killer].long_ > 0 && args_[killer].long_ != args_[victim].long_) {
    if (auto *killer_bot = bots[game.EntityOfIndex (args_[killer].long_)]) {
      killer_bot->dod_deaths_row_ = 0;

      // a kill of an enemy from the spot of the bot counts for the spot (not a team kill)
      if (args_[victim].long_ > 0 && clients[game.EntityOfIndex (args_[victim].long_)].team != killer_bot->team_) {
        killer_bot->DodSpotNote (DodSpotEvent::Kill);
      }
    }
  }

  auto killer_entity = game.EntityOfIndex (args_[killer].long_);
  auto victim_entity = game.EntityOfIndex (args_[victim].long_);

  if (game.IsNullEntity (killer_entity) || game.IsNullEntity (victim_entity) || victim_entity == killer_entity) {
    return;
  }
  bots.HandleDeath (killer_entity, victim_entity);
}

void MessageDispatch::NetMsgHltv () {
  // the game sends this message to the spectators (the proxies of hltv); two zeros mean that a new round is started

  enum args {
    players = 0,
    fov = 1,
    min = 2
  };

  // check the minimum states
  if (args_.size () < min) {
    return;
  }

  // need to start new round ? (we're tracking fov reset message)
  if (args_[players].long_ == 0 && args_[fov].long_ == 0) {
    game_state.RoundStart ();
  }
}

void MessageDispatch::NetMsgRoundState () {
  // the state of the round of the game, sent to everybody when it changes: 0 the players wait, 1 running, 3 allies won, 4 axis won, 5 draw

  enum args {
    state = 0,
    min = 1
  };

  if (args_.size () < min) {
    return;
  }
  game_state.SetRoundState (args_[state].long_);
}

void MessageDispatch::NetMsgTimerStatus () {
  // the round timer of the map, sent when it starts, stops, every 30 seconds and to a player that joins: is it running, the seconds left

  enum args {
    running = 0,
    seconds = 1,
    min = 2
  };

  if (args_.size () < min) {
    return;
  }

  // a stopped timer tells nothing about the end of the round
  if (args_[running].long_ != 0 && args_[seconds].float_ > 0.0f) {
    game_state.SetRoundTimer (args_[seconds].float_);
  }
}

void MessageDispatch::NetMsgInitObj () {
  // the points of the map for the hud: their count, then for each the entity, the index, the owner, the visibility, three icons and x, y
  if (args_.empty ()) {
    return;
  }
  const int count = args_[0].long_;

  for (int i = 0; i < count; ++i) {
    const size_t at = 1 + static_cast<size_t> (i) * 9;

    if (at + 2 >= args_.size ()) {
      break;
    }
    dod::TellPointOwner (args_[at].long_, args_[at + 1].long_, args_[at + 2].long_);
  }
}

void MessageDispatch::NetMsgSetObj () {
  // the owner of a point changes: its index, the owner, a zero
  if (args_.size () < 2) {
    return;
  }
  dod::TellPointOwner (-1, args_[0].long_, args_[1].long_);
}

void MessageDispatch::NetMsgResetHud () {
  if (bot_) {
    bot_->hud_initialized_ = true;
    bot_->Spawned ();
  }
  game_state.SetResetHud (true);
}

MessageDispatch::MessageDispatch () {
  Reset ();

  // initialize engine lookup array with none
  engine_to_net_msg_.fill (NetMsg::None);

  // keep registration dynamic, msvc x64 fails library load on a local static array
  auto register_entry = [&] (ystl::StringRef name, NetMsg id, MsgFunc handler) -> void {
    entries_[name] = { id, handler, MessageEntry::none };
  };

  // we want to handle next messages
  register_entry ("TextMsg", NetMsg::TextMsg, &MessageDispatch::NetMsgDodTextMsg);
  register_entry ("WeaponList", NetMsg::WeaponList, &MessageDispatch::NetMsgDodWeaponList);
  register_entry ("CurWeapon", NetMsg::CurWeapon, &MessageDispatch::NetMsgDodCurWeapon);
  register_entry ("AmmoX", NetMsg::AmmoX, &MessageDispatch::NetMsgAmmoX);
  register_entry ("DeathMsg", NetMsg::DeathMsg, &MessageDispatch::NetMsgDeathMsg);
  register_entry ("HLTV", NetMsg::HLTV, &MessageDispatch::NetMsgHltv);
  register_entry ("ResetHUD", NetMsg::ResetHUD, &MessageDispatch::NetMsgResetHud);
  register_entry ("GameRules", NetMsg::GameRules, &MessageDispatch::NetMsgGameRules);
  register_entry ("RoundState", NetMsg::RoundState, &MessageDispatch::NetMsgRoundState);
  register_entry ("TimerStatus", NetMsg::TimerStatus, &MessageDispatch::NetMsgTimerStatus);
  register_entry ("InitObj", NetMsg::InitObj, &MessageDispatch::NetMsgInitObj);
  register_entry ("SetObj", NetMsg::SetObj, &MessageDispatch::NetMsgSetObj);

  // we're need next messages ids but we're won't handle them, so they will be removed from wanted list as soon as they get engine ids
  register_entry ("ShowMenu", NetMsg::ShowMenu, nullptr);
  register_entry ("ScreenShake", NetMsg::ScreenShake, nullptr);
}

int32_t MessageDispatch::Add (ystl::StringRef name, int32_t id) {
  auto entry = entries_.find (name);

  if (!entry) {
    return id;
  }

  // store engine message id in the entry
  entry->engine_id = id;

  // map engine id to our message id for fast lookup during message processing
  if (id >= 0 && id < 256) {
    engine_to_net_msg_[id] = entry->id;
  }
  return id;
}

void MessageDispatch::Start (edict_t *ent, int32_t type) {
  Reset ();

  if (game.Is (GameFlags::Metamod)) {
    EnsureMessages ();
  }

  // search if we need to handle this message using fast array lookup
  if (type >= 0 && type < 256) {
    const auto msg = engine_to_net_msg_[type];

    if (msg != NetMsg::None) {
      // find entry by iterating (small fixed set, fast enough)
      for (const auto &item : entries_) {
        if (item.second.id == msg && item.second.HasHandler ()) {
          current_ = msg;
          break;
        }
      }
    }
  }

  // no message no processing
  if (current_ == NetMsg::None) {
    return;
  }

  // message for bot bot?
  if (!game.IsNullEntity (ent) && !(ent->v.flags & FL_DORMANT)) {
    bot_ = bots[ent];

    if (!bot_) {
      StopCollection ();
      return;
    }
  }
  args_.clear (); // clear previous args
}

void MessageDispatch::Stop () {
  if (current_ == NetMsg::None) {
    return;
  }

  // find handler by iterating entries
  for (const auto &item : entries_) {
    if (item.second.id == current_ && item.second.HasHandler ()) {
      (this->*item.second.handler) ();
      break;
    }
  }

  StopCollection ();
}

void MessageDispatch::EnsureMessages () {
  // refresh metamod message ids lost on unload and reload

  // check if we have engine ids registered
  bool has_ids = false;

  for (const auto &item : entries_) {
    if (item.second.HasEngineId ()) {
      has_ids = true;
      break;
    }
  }

  if (has_ids) {
    return;
  }

  // re-register our message
  for (const auto &item : entries_) {
    Add (item.first, MUTIL_GetUserMsgID (PLID, item.first.chars (), nullptr));
  }
}

int32_t MessageDispatch::Id (NetMsg msg) {
  // find engine id for this message
  for (const auto &item : entries_) {
    if (item.second.id == msg) {
      return item.second.engine_id;
    }
  }
  return MessageEntry::none;
}

} // namespace bot
