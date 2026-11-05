//
// YaPB test host: unit/message_{dispatch,items,round}.
//
// SPDX-License-Identifier: Unlicense
//
// Per-file coverage for message.cpp through the public MessageDispatcher
// API only (no production-code changes): registration/plumbing, per-bot
// item/state messages, and round-flow messages (wins, plant, scores,
// death, hltv, reset).
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

namespace {

// engine ids used inside the tests (arbitrary, registered per case)
constexpr int32_t kCurWeapon = 12;
constexpr int32_t kAmmo = 13;
constexpr int32_t kWeaponList = 14;
constexpr int32_t kDamage = 15;
constexpr int32_t kStatusIcon = 16;
constexpr int32_t kScreenFade = 17;
constexpr int32_t kVGUIMenu = 18;
constexpr int32_t kShowMenu = 19;
constexpr int32_t kBarTime = 20;
constexpr int32_t kItemStatus = 21;
constexpr int32_t kNVGToggle = 22;
constexpr int32_t kFlashBat = 23;
constexpr int32_t kTextMsg = 24;
constexpr int32_t kTeamInfo = 25;
constexpr int32_t kScoreInfo = 26;
constexpr int32_t kScoreAttrib = 27;
constexpr int32_t kDeathMsg = 28;
constexpr int32_t kHLTV = 29;
constexpr int32_t kResetHUD = 30;
constexpr int32_t kSayText = 31; // registered without a handler

// minimal chain, enough for BotManager::create
void BuildMsgGraph () {
  graph.Reset ();

  for (int i = 0; i < 4; ++i) {
    Path path {};
    path.origin = ystl::Vector (100.0f * i, 0.0f, 0.0f);
    path.number = i;
    path.light = kInvalidLightLevel;

    for (auto &link : path.links) {
      link.index = kInvalidNodeIndex;
    }
    graph.paths_.push (path);
  }

  auto link = [] (int from, int to) {
    for (auto &slot : graph.paths_[static_cast<size_t> (from)].links) {
      if (slot.index == kInvalidNodeIndex) {
        slot.index = static_cast<int16_t> (to);
        slot.distance = 100;
        return;
      }
    }
    HOST_REQUIRE (false);
  };

  link (0, 1);
  link (1, 0);
  link (1, 2);
  link (2, 1);
  link (2, 3);
  link (3, 2);

  graph.PopulateNodes ();
  planner.Init ();
}

void BootMessages (testhost::FakeEngine &engine, testhost::FakeCSApi &cs) {
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  HOST_REQUIRE (testhost::ResolveFakeCs (YAPB_TEST_GAMEDLL, cs));
  cs.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (cs.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }
  BuildMsgGraph ();

  HOST_REQUIRE (!graph.HasChanged ());
  HOST_REQUIRE (!analyzer.IsAnalyzing ());

  bots.InitQuota ();
  cv_quota.Set (10);
}

void SendLongs (edict_t *ent, int32_t type, std::initializer_list<int32_t> values) {
  msgs.Start (ent, type);

  for (const auto value : values) {
    msgs.Collect (value);
  }
  msgs.Stop ();
}

void SendText (edict_t *ent, int32_t type, int32_t first, const char *text) {
  msgs.Start (ent, type);
  msgs.Collect (first);
  msgs.Collect (text);
  msgs.Stop ();
}

} // namespace

TEST_CASE ("unit/message_dispatch") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootMessages (engine, cs);

  // cold dispatcher knows nothing
  CHECK (msgs.Id (NetMsg::TextMsg) == -1);

  // stop/collect outside a message are safe no-ops
  msgs.Stop ();
  msgs.Collect<int32_t> (5);

  // registration maps names to engine ids, unknown names pass through
  CHECK (msgs.Add ("TextMsg", kTextMsg) == kTextMsg);
  CHECK (msgs.Add ("NoSuchMessage", 77) == 77);
  CHECK (msgs.Id (NetMsg::TextMsg) == kTextMsg);

  // metatmod refresh is a no-op once ids exist
  msgs.EnsureMessages ();
  CHECK (msgs.Id (NetMsg::TextMsg) == kTextMsg);

  // no winner by default, so neither team gets the winner bonus
  CHECK (bots.GetLastWinner () == Team::Invalid);

  bots.Addbot ("DispBot", Difficulty::Normal, Personality::Normal, Team::CT, Skin::Urban, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *bot = testhost::FindBot ("DispBot");
  HOST_REQUIRE (bot != nullptr);

  edict_t *human = game.CreateFakeClient ("DispHuman");
  HOST_REQUIRE (!game.IsNullEntity (human));
  human->v.flags &= ~FL_FAKECLIENT;

  // messages for strangers are dropped, handler-less messages and unknown engine ids too
  CHECK (msgs.Add ("SayText", kSayText) == kSayText);
  SendLongs (human, kSayText, { 1, 2, 3 });
  SendLongs (human, 200, { 1 });

  // live strangers drop everything, even the texts that nobody handles
  SendText (human, kTextMsg, 2, "#clan_ready_rules");
  CHECK (bots.GetLastWinner () == Team::Invalid);

  bots.Destroy ();
}

TEST_CASE ("unit/message_items") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootMessages (engine, cs);

  CHECK (msgs.Add ("CurWeapon", kCurWeapon) == kCurWeapon);
  CHECK (msgs.Add ("AmmoX", kAmmo) == kAmmo);
  CHECK (msgs.Add ("WeaponList", kWeaponList) == kWeaponList);
  CHECK (msgs.Add ("Damage", kDamage) == kDamage);
  CHECK (msgs.Add ("StatusIcon", kStatusIcon) == kStatusIcon);
  CHECK (msgs.Add ("ScreenFade", kScreenFade) == kScreenFade);
  CHECK (msgs.Add ("VGUIMenu", kVGUIMenu) == kVGUIMenu);
  CHECK (msgs.Add ("ShowMenu", kShowMenu) == kShowMenu);
  CHECK (msgs.Add ("BarTime", kBarTime) == kBarTime);
  CHECK (msgs.Add ("ItemStatus", kItemStatus) == kItemStatus);
  CHECK (msgs.Add ("NVGToggle", kNVGToggle) == kNVGToggle);
  CHECK (msgs.Add ("FlashBat", kFlashBat) == kFlashBat);

  bots.Addbot ("ItemBot", Difficulty::Normal, Personality::Normal, Team::CT, Skin::Urban, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *bot = testhost::FindBot ("ItemBot");
  HOST_REQUIRE (bot != nullptr);

  // weapon select stores the weapon and the clip of day of defeat, the state is 1 while the weapon is drawn...
  SendLongs (bot->Ent (), kCurWeapon, { 1, 5, 8 });
  CHECK (bot->dod_weapon_ == 5);
  CHECK (bot->dod_clip_ == 8);

  // ...a shrinking clip keeps the weapon...
  SendLongs (bot->Ent (), kCurWeapon, { 1, 5, 7 });
  CHECK (bot->dod_weapon_ == 5);
  CHECK (bot->dod_clip_ == 7);

  // ...holstered updates keep the old gun and short ones are ignored...
  SendLongs (bot->Ent (), kCurWeapon, { 0, 5, 50 });
  CHECK (bot->dod_weapon_ == 5);
  CHECK (bot->dod_clip_ == 7);
  SendLongs (bot->Ent (), kCurWeapon, { 1, 3 });
  CHECK (bot->dod_weapon_ == 5);

  // ...and the empty hands clear it
  SendLongs (bot->Ent (), kCurWeapon, { 0, 0, 0 });
  CHECK (bot->dod_weapon_ == 0);
  CHECK (bot->dod_clip_ == 0);

  // ammo stores by slot, out of range is dropped
  SendLongs (bot->Ent (), kAmmo, { 3, 45 });
  CHECK (bot->ammo_[3] == 45);
  SendLongs (bot->Ent (), kAmmo, { -1, 5 });
  SendLongs (bot->Ent (), kAmmo, { MAX_AMMO_SLOTS, 5 });
  CHECK (bot->ammo_[3] == 45);
  SendLongs (bot->Ent (), kAmmo, { 4 });
  CHECK (bot->ammo_[3] == 45);

  // weapon list publishes the metadata of the weapon of the server (no class name in front of the numbers)
  msgs.Start (bot->Ent (), kWeaponList);
  for (const auto value : { int32_t (2), int32_t (90), int32_t (0), int32_t (0), int32_t (1), int32_t (2), int32_t (5), int32_t (8), int32_t (30) }) {
    msgs.Collect (value);
  }
  msgs.Stop ();

  const auto &prop = dod::WeaponProp (5);
  CHECK (prop.known);
  CHECK (prop.ammo1 == 2);
  CHECK (prop.ammo1_max == 90);
  CHECK (prop.slot == 1);
  CHECK (prop.pos == 2);
  CHECK (prop.flags == 8);
  CHECK (prop.max_clip == 30);

  // an ammo index above the slots means no ammo of its own, short lists and bad ids keep the old
  msgs.Start (bot->Ent (), kWeaponList);
  for (const auto value : { int32_t (200), int32_t (0), int32_t (0), int32_t (0), int32_t (1), int32_t (3), int32_t (6), int32_t (0), int32_t (5) }) {
    msgs.Collect (value);
  }
  msgs.Stop ();
  CHECK (dod::WeaponProp (6).ammo1 == -1);

  msgs.Start (bot->Ent (), kWeaponList);
  msgs.Collect (1);
  msgs.Collect (2);
  msgs.Stop ();
  CHECK (dod::WeaponProp (5).ammo1_max == 90);

  msgs.Start (bot->Ent (), kWeaponList);
  for (const auto value : { int32_t (1), int32_t (1), int32_t (0), int32_t (0), int32_t (1), int32_t (1), int32_t (99), int32_t (0), int32_t (5) }) {
    msgs.Collect (value);
  }
  msgs.Stop ();
  CHECK (dod::WeaponProp (5).ammo1_max == 90);

  bots.Destroy ();
}

TEST_CASE ("unit/message_clan_ready") {
  // day of defeat: the server asks the teams for the ready signal of the clan match with a center message to everybody (#clan_ready_rules, the signal is its third argument), and the bots of the
  // teams that have no human answer it with the signal
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootMessages (engine, cs);
  game.AddGameFlag (GameFlags::DayOfDefeat);

  CHECK (msgs.Add ("TextMsg", kTextMsg) == kTextMsg);

  bots.Addbot ("ClanAllies", Difficulty::Normal, Personality::Normal, Team::CT, Skin::Urban, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 1));

  Bot *allies = testhost::FindBot ("ClanAllies");
  HOST_REQUIRE (allies != nullptr);

  clients.Update ();
  testhost::SetTeam (allies->Ent (), Team::CT);
  allies->team_ = Team::CT;

  const int base = testhost::CsCalls (cs, "ClientCommand");

  // another text to everybody asks nothing
  SendText (nullptr, kTextMsg, 4, "#clan_warmup_rules");

  engine.AdvanceTime (12.0f);
  bots.UpdateClanReady ();
  CHECK (testhost::CsCalls (cs, "ClientCommand") == base);

  // the ask: a byte (the center print), the text and the signal
  msgs.Start (nullptr, kTextMsg);
  msgs.Collect (4);
  msgs.Collect ("#clan_ready_rules");
  msgs.Collect ("ready");
  msgs.Stop ();

  engine.AdvanceTime (12.0f);
  bots.UpdateClanReady ();
  CHECK (testhost::CsCalls (cs, "ClientCommand") == base + 1);

  game.ClearGameFlag (GameFlags::DayOfDefeat);
  bots.Destroy ();
}

TEST_CASE ("unit/message_round") {
  testhost::FakeEngine engine;
  testhost::FakeCSApi cs {};

  BootMessages (engine, cs);

  CHECK (msgs.Add ("TextMsg", kTextMsg) == kTextMsg);
  CHECK (msgs.Add ("TeamInfo", kTeamInfo) == kTeamInfo);
  CHECK (msgs.Add ("ScoreInfo", kScoreInfo) == kScoreInfo);
  CHECK (msgs.Add ("ScoreAttrib", kScoreAttrib) == kScoreAttrib);
  CHECK (msgs.Add ("DeathMsg", kDeathMsg) == kDeathMsg);
  CHECK (msgs.Add ("HLTV", kHLTV) == kHLTV);
  CHECK (msgs.Add ("ResetHUD", kResetHUD) == kResetHUD);

  // no winner by default
  CHECK (bots.GetLastWinner () == Team::Invalid);

  bots.Addbot ("RoundA", Difficulty::Normal, Personality::Normal, Team::Terrorist, Skin::Terror, true);
  bots.Addbot ("RoundB", Difficulty::Normal, Personality::Normal, Team::CT, Skin::Urban, true);
  HOST_REQUIRE (testhost::PumpBots (engine, 2));

  Bot *a = testhost::FindBot ("RoundA");
  Bot *b = testhost::FindBot ("RoundB");
  HOST_REQUIRE (a != nullptr && b != nullptr);

  a->pev->health = 100.0f;
  b->pev->health = 100.0f;
  clients.Update ();

  testhost::SetTeam (a->Ent (), Team::Terrorist);
  testhost::SetTeam (b->Ent (), Team::CT);

  // death messages route into the manager
  a->is_alive_ = true;
  b->is_alive_ = true;
  const int32_t a_idx = game.IndexOfEntity (a->Ent ());
  const int32_t b_idx = game.IndexOfEntity (b->Ent ());
  SendLongs (nullptr, kDeathMsg, { a_idx, a_idx }); // suicide is ignored
  CHECK (a->is_alive_);
  SendLongs (nullptr, kDeathMsg, { a_idx, b_idx });
  CHECK (!b->is_alive_);
  CHECK (a->last_victim_ == b->Ent ());
  SendLongs (nullptr, kDeathMsg, { a_idx }); // too short
  CHECK (a->is_alive_);

  // hltv only restarts the round on the fov reset
  const float round_start = game_state.GetRoundStartTime ();
  SendLongs (nullptr, kHLTV, { 1, 1 });
  CHECK (game_state.GetRoundStartTime () == round_start);
  SendLongs (nullptr, kHLTV, { 0, 0 });
  CHECK (game_state.GetRoundStartTime () != round_start);

  // reset hud respawns the carrier and raises the flag
  a->is_alive_ = false;
  SendLongs (a->Ent (), kResetHUD, {});
  CHECK (game_state.IsResetHud ());
  SendLongs (nullptr, kResetHUD, {});
  CHECK (game_state.IsResetHud ());

  bots.Destroy ();
}

} // namespace bot
