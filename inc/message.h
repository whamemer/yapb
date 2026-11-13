//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// netmessage functions enum
namespace bot {

enum class NetMsg : int32_t {
  None = -1,
  ShowMenu = 2,
  WeaponList = 3,
  CurWeapon = 4,
  AmmoX = 5,
  DeathMsg = 10,
  HLTV = 12,
  TextMsg = 13,
  ResetHUD = 26,
  ScreenShake = 27,
  GameRules = 28,
  RoundState = 29,
  TimerStatus = 30,
  InitObj = 31,
  SetObj = 32
};
YSTL_ENABLE_ENUM_HASH (NetMsg);

class MessageDispatch final : public ystl::Singleton<MessageDispatch> {
private:
  using MsgFunc = void (MessageDispatch::*) ();

private:
  struct Args {
    union {
      float float_;
      int32_t long_;
      const char *chars_;
    };

  public:
    Args (float value) : float_ (value) {}
    Args (int32_t value) : long_ (value) {}
    Args (const char *value) : chars_ (value) {}
  };

  struct MessageEntry {
    static constexpr int32_t none = -1;

    NetMsg id {};
    MsgFunc handler {};
    int32_t engine_id = none;

    bool HasHandler () const {
      return handler != nullptr;
    }

    bool HasEngineId () const {
      return engine_id != none;
    }
  };

private:
  Bot *bot_ {}; // owner of a message
  NetMsg current_ {}; // ongoing message id

  ystl::SmallArray<Args> args_ {}; // args collected from write* functions

  ystl::HashMap<ystl::String, MessageEntry> entries_ {}; // name -> message entry (id, handler, engineid)
  ystl::FixedArray<NetMsg, 256> engine_to_net_msg_ {}; // engine_id -> netmsg

private:
  void NetMsgAmmoX ();
  void NetMsgDeathMsg ();
  void NetMsgHltv ();
  void NetMsgResetHud ();
  void NetMsgRoundState ();
  void NetMsgTimerStatus ();
  void NetMsgInitObj ();
  void NetMsgSetObj ();

  // the messages of the game (src/dod.cpp, src/dod_class.cpp)
  void NetMsgDodWeaponList ();
  void NetMsgDodCurWeapon ();
  void NetMsgDodTextMsg ();
  void NetMsgGameRules ();

private:
public:
  MessageDispatch ();
  ~MessageDispatch () = default;

public:
  int32_t Add (ystl::StringRef name, int32_t id);
  int32_t Id (NetMsg msg);

  void Start (edict_t *ent, int32_t type);
  void Stop ();
  void EnsureMessages ();

public:
  template <typename T> void Collect (const T &value) {
    if (current_ == NetMsg::None) {
      return;
    }
    args_.emplace (value);
  }

  void StopCollection () {
    current_ = NetMsg::None;
  }

private:
  void Reset () {
    StopCollection ();
    bot_ = nullptr;
  }
};

YSTL_EXPOSE_GLOBAL_SINGLETON (MessageDispatch, msgs);

} // namespace bot
