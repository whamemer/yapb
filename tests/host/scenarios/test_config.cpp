//
// YaPB test host: unit/config_{lookups,files}.
//
// SPDX-License-Identifier: Unlicense
//
// Per-file coverage for config.cpp: weapon id/type/team/noise lookups,
// table accessors, price tweaks, def application, snapshot/version
// machinery, names, chat banks, custom values and translations.
// Randomness is pinned via exact modes and extreme
// chances, never asserted on.
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

struct ConfigHook {
  static Noise LookupNoise (ystl::StringRef value) {
    return Config::LookupNoiseFlags (value);
  }
  static void ApplySounds (const ystl::ConfNode *root) {
    conf.ApplySoundDefs (root);
  }
  static uint32_t HashLang (ystl::StringRef str) {
    return conf.HashLangString (str);
  }
  static ystl::String MakeLabel (ystl::StringRef original, uint32_t hash) {
    return Config::MakeTranslateLabel (original, hash);
  }
  static const SoundTemplate *ClassifySound (ystl::StringRef sample) {
    return sounds.Classify (sample);
  }
  static ConfigRead ReadText (ystl::StringRef file_name, ystl::StringRef error_if_not_exists, ystl::String &out_text, bool language_dependant) {
    return conf.ReadConfigText (file_name, error_if_not_exists, out_text, language_dependant);
  }
  static void ForgetSnapshot (ystl::StringRef file_name) {
    conf.ForgetConfigSnapshot (file_name);
  }
  static void MarkApplied (ystl::StringRef file_name, ystl::StringRef text) {
    conf.MarkConfigApplied (file_name, text);
  }
  static bool CheckVersion (ystl::StringRef file_name, ystl::StringRef text) {
    return conf.CheckConfigVersion (file_name, text);
  }
};

namespace {

void BootConfig (testhost::FakeEngine &engine, testhost::FakeGameApi &gamedll) {
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDLL, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }
}

ystl::String ConfFile (ystl::StringRef name) {
  return ystl::strings.join_path (bstor.GetRunningPathVfs (), folders.config, ystl::strings.format ("%s.%s", name, kConfigExtension));
}

ystl::String ConfLangFile (ystl::StringRef name) {
  return ystl::strings.join_path (
    bstor.GetRunningPathVfs (), folders.config, folders.lang, ystl::strings.format ("%s.%s", name, kConfigExtension));
}

void WriteConfFile (const ystl::String &path, ystl::StringRef text) {
  ystl::File::make_path (ystl::String (path.substr (0, path.find_last_of (kPathSeparator))).chars ());

  ystl::File file (path, "wb");
  HOST_REQUIRE (!!file);
  file.write (text.chars (), text.size (), 1);
  file.close ();
}

ystl::String MapSpecificFile () {
  return ystl::strings.join_path (bstor.GetRunningPath (), folders.config, "maps", ystl::strings.format ("de_test.%s", kConfigExtension));
}

void WriteWaveFile (const ystl::String &path) {
  testhost::MakeDirs (path.substr (0, path.find_last_of ("/\\")));

  // 8000 Hz 8-bit mono, 8000 frames: exactly one second of detectable audio...
  ystl::String wav {};

  wav += "RIFF";

  auto push_le32 = [&] (uint32_t value) {
    wav += static_cast<char> (value & 0xffu);
    wav += static_cast<char> ((value >> 8) & 0xffu);
    wav += static_cast<char> ((value >> 16) & 0xffu);
    wav += static_cast<char> ((value >> 24) & 0xffu);
  };

  auto push_le16 = [&] (uint32_t value) {
    wav += static_cast<char> (value & 0xffu);
    wav += static_cast<char> ((value >> 8) & 0xffu);
  };

  push_le32 (8036u); // chunk size: header remainder plus 8000 frames
  wav += "WAVE";
  wav += "fmt ";
  push_le32 (16u);
  push_le16 (1u); // pcm
  push_le16 (1u); // mono
  push_le32 (8000u); // sample rate
  push_le32 (8000u); // byte rate
  push_le16 (1u); // block align
  push_le16 (8u); // bits per sample
  wav += "data";
  push_le32 (8000u);

  for (int i = 0; i < 8000; ++i) {
    wav += static_cast<char> (0x80);
  }
  ystl::File file (path, "wb");
  HOST_REQUIRE (!!file);
  file.write (wav.chars (), wav.size (), 1);
  file.close ();
}

} // namespace

TEST_CASE ("unit/config_lookups") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  // noise flags combine comma and space lists, unknowns empty out...
  // ...noise flags combine comma and space lists, unknowns empty out...
  CHECK (ConfigHook::LookupNoise ("WeaponFire") == Noise::WeaponFire);
  CHECK (ConfigHook::LookupNoise ("WeaponFire, Explosion") == (Noise::WeaponFire | Noise::Explosion));
  CHECK (ConfigHook::LookupNoise ("WeaponFire Explosion") == (Noise::WeaponFire | Noise::Explosion));
  CHECK (ConfigHook::LookupNoise ("Bogus") == Noise (0));

  // ...custom values fall back to defaults, then to empty...
  conf.LoadCustomConfig ();
  CHECK (conf.FetchCustom ("AMXParachuteCvar") == "sv_parachute");
  CHECK (conf.FetchCustom ("NoSuchKey") == "");
  CHECK (conf.GetRandomAvatar () == "");

  // ...sound templates reject flagless entries, novel prefixes apply...
  CHECK (ConfigHook::ClassifySound ("zzcfgtest-1.wav") == nullptr);

  {
    ystl::ConfParser parser {};
    HOST_REQUIRE (parser.parse ("Noisy { Flags = BogusFlag }\n"));
    ConfigHook::ApplySounds (&parser.document ());
    CHECK (ConfigHook::ClassifySound ("zzcfgtest-1.wav") == nullptr);
  }

  {
    ystl::ConfParser parser {};
    HOST_REQUIRE (parser.parse ("zzcfgtest { Flags = WeaponFire\n Radius = 100.0\n Duration = 0.5 }\n"));
    ConfigHook::ApplySounds (&parser.document ());

    const SoundTemplate *tmpl = ConfigHook::ClassifySound ("zzcfgtest-1.wav");
    HOST_REQUIRE (tmpl != nullptr);
    CHECK (tmpl->base_radius == 100.0f);
    CHECK (tmpl->duration == 0.5f);
    ConfigHook::ApplySounds (nullptr);
  }
}

TEST_CASE ("unit/config_difficulty") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);
  conf.LoadDifficultyConfig ();

  // curve never inverts: higher level aims faster and hits harder...
  const DifficultyData *prev = nullptr;

  for (int i = ystl::to_underlying (Difficulty::Noob); i <= ystl::to_underlying (Difficulty::Expert); ++i) {
    const auto *cur = conf.GetDifficultyTweaks (static_cast<Difficulty> (i));
    HOST_REQUIRE (cur != nullptr);

    if (prev != nullptr) {
      CHECK (cur->reaction[1] <= prev->reaction[1]);
      CHECK (cur->headshot_pct >= prev->headshot_pct);
      CHECK (cur->max_recoil <= prev->max_recoil);
      CHECK (cur->aim_error.length () <= prev->aim_error.length ());
    }
    prev = cur;
  }

  // ...low tiers still fight back: sub-1.5s reactions...
  const auto *noob = conf.GetDifficultyTweaks (Difficulty::Noob);
  HOST_REQUIRE (noob != nullptr);
  CHECK (noob->reaction[1] <= 1.5f);

  // ...top tier stays crisp: zero aim error, sub-0.35s reactions...
  const auto *expert = conf.GetDifficultyTweaks (Difficulty::Expert);
  HOST_REQUIRE (expert != nullptr);
  CHECK (expert->reaction[1] <= 0.35f);
  CHECK (expert->aim_error.length () < 0.01f);
}

TEST_CASE ("unit/config_files") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  // missing files never open...
  ystl::MemFile missing {};
  CHECK (!conf.OpenConfig ("nosuchconfig", "gone", &missing, false));

  // ...snapshots flip Ready/Unchanged on content, versions gate entry...
  WriteConfFile (ConfFile ("testcfg"), "hello test\n");

  ystl::String text {};
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);

  // snapshots are recorded by loaders, not reads...
  ConfigHook::MarkApplied ("testcfg", text);
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Unchanged);

  WriteConfFile (ConfFile ("testcfg"), "hello changed\n");
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);

  ConfigHook::ForgetSnapshot ("testcfg");
  ConfigHook::MarkApplied ("testcfg", text);
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Unchanged);
  ConfigHook::ForgetSnapshot ("testcfg");
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);

  CHECK (ConfigHook::CheckVersion ("testcfg", "plain handmade config"));
  CHECK (!ConfigHook::CheckVersion ("testcfg", "; @version 0.1\nold = 1\n"));
  CHECK (ConfigHook::CheckVersion ("testcfg", "; @version 99.99\nnew = 1\n"));
  ystl::plat.remove_file (ConfFile ("testcfg").chars ());
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Missing);

  // ...a single-name roster is fully deterministic...
  WriteConfFile (ConfFile ("names"), "raw Names {\n   Solo\n}\n");
  conf.LoadNamesConfig ();

  Name *first = conf.PickBotName ();
  HOST_REQUIRE (first != nullptr && !first->name.empty ());
  CHECK (first->name == "Solo");

  conf.SetBotNameUsed (0, first->name);
  CHECK (conf.PickBotName () == nullptr); // the only name is taken

  // direct bot for the index-keyed release (manager-less, like navigate)
  graph.Reset ();

  for (int i = 0; i < 5; ++i) {
    Path path {};
    path.origin = ystl::Vector (100.0f * i, 0.0f, 0.0f);
    path.number = i;
    path.light = kInvalidLightLevel;

    for (auto &link : path.links) {
      link.index = kInvalidNodeIndex;
    }
    graph.paths_.push (path);
  }
  graph.PopulateNodes ();

  edict_t *ent = game.CreateFakeClient ("CfgBot");
  HOST_REQUIRE (!game.IsNullEntity (ent));

  auto bot = ystl::make_unique<Bot> (ent, Difficulty::Normal, Personality::Normal, Team::Allies, false);
  HOST_REQUIRE (bot.get () != nullptr && bot->Index () == 0);

  conf.ClearUsedName (bot.get ());
  Name *freed = conf.PickBotName ();
  HOST_REQUIRE (freed != nullptr);
  CHECK (freed->name == "Solo");
  ystl::plat.remove_file (ConfFile ("names").chars ());

  // ...chat banks cycle their lines, empty banks stay quiet...
  CHECK (!conf.HasChatBank (Chat::Kill));
  CHECK (conf.PickRandomFromChatBank (Chat::Kill) == "");

  WriteConfFile (ConfLangFile ("en_chat_dod"), "raw Killed {\n   phi one\n   phi two\n}\n");
  conf.LoadChatConfig ();
  CHECK (conf.HasChatBank (Chat::Kill));
  CHECK (!conf.HasChatBank (Chat::Dead));

  bool saw_one = false, saw_two = false;

  for (int i = 0; i < 2; ++i) {
    const auto line = conf.PickRandomFromChatBank (Chat::Kill);
    saw_one = saw_one || line == "phi one";
    saw_two = saw_two || line == "phi two";
  }
  CHECK (saw_one && saw_two);
  ystl::plat.remove_file (ConfLangFile ("en_chat_dod").chars ());

  // ...custom values override defaults from a fixture...
  WriteConfFile (ConfFile ("custom"), "TestSection {\n   TestKey = TestValue\n}\n");
  conf.LoadCustomConfig ();
  CHECK (conf.FetchCustom ("TestKey") == "TestValue");
  CHECK (conf.FetchCustom ("AMXParachuteCvar") == "sv_parachute");
  ystl::plat.remove_file (ConfFile ("custom").chars ());
  conf.LoadCustomConfig ();

  // ...english is the source language, it has no language file...
  conf.LoadLanguageConfig ();
  CHECK (ystl::StringRef (conf.Translate ("Hello test")) == "Hello test");
  CHECK (conf.MissingTranslations ().empty ());
  CHECK (conf.WriteMissingTranslations () == 0);
  conf.ResetMissingTranslations ();

  CHECK (ConfigHook::HashLang ("abc") == ConfigHook::HashLang ("abc"));
  CHECK (ConfigHook::MakeLabel ("hello world", 1) == "HelloWorld");

  // ...everything else loads (or skips) without a crash...
  conf.LoadDifficultyConfig ();
  conf.LoadAvatarsConfig ();
  conf.LoadMapSpecificConfig ();
  conf.LoadMainConfig (false);
  conf.LoadGameDefConfig ();

  // ...full load falls back to builtins with no files around...
  conf.LoadConfigs ();
  HOST_REQUIRE (conf.PickBotName () != nullptr);
}

namespace {

struct IncludeFixture {
  const char *name {};
  const char *text {};

  static ystl::String Load (ystl::StringRef path, ystl::StringRef, void *user) {
    auto *files = static_cast<const IncludeFixture *> (user);

    for (int i = 0; files[i].name != nullptr; ++i) {
      if (path == files[i].name) {
        return ystl::String (files[i].text);
      }
    }
    return {};
  }
};

} // namespace

TEST_CASE ("unit/config_include") {
  IncludeFixture files[] = {
    { "common.cfg", "Shared {\n  Key = value\n}\n"          },
    { "nested.cfg", "@include \"common.cfg\"\nNested = 1\n" },
    { nullptr,      nullptr                                 },
  };

  // quoted target, merged into the outer document
  ystl::ConfParser parser {};
  parser.set_include_loader (&IncludeFixture::Load, files);
  HOST_REQUIRE (parser.parse ("@include \"common.cfg\"\nOwn = 2\n", "root.cfg"));

  const auto &doc = parser.document ();
  HOST_REQUIRE (doc.find ("Shared") != nullptr);
  CHECK (doc.find ("Shared")->find ("Key")->value () == "value");
  CHECK (doc.find ("Own")->as_int () == 2);

  // nested include via a bare path
  ystl::ConfParser nested {};
  nested.set_include_loader (&IncludeFixture::Load, files);
  HOST_REQUIRE (nested.parse ("@include nested.cfg\n"));
  CHECK (nested.document ().find ("Nested")->as_int () == 1);
  CHECK (nested.document ().find ("Shared") != nullptr);

  // a missing target fails the parse with an error
  ystl::ConfParser missing {};
  missing.set_include_loader (&IncludeFixture::Load, files);
  CHECK (!missing.parse ("@include \"nope.cfg\"\n"));
  CHECK (!missing.error ().empty ());

  // a quoted target may contain spaces
  IncludeFixture spaced[] = {
    { "my file.cfg", "Spaced = 5\n" },
    { nullptr,       nullptr        },
  };
  ystl::ConfParser spaced_parser {};
  spaced_parser.set_include_loader (&IncludeFixture::Load, spaced);
  HOST_REQUIRE (spaced_parser.parse ("@include \"my file.cfg\"\n"));
  CHECK (spaced_parser.document ().find ("Spaced")->as_int () == 5);

  // a recursive include stops at the depth limit instead of looping
  IncludeFixture loop[] = {
    { "loop.cfg", "@include loop.cfg\n" },
    { nullptr,    nullptr               },
  };
  ystl::ConfParser loop_parser {};
  loop_parser.set_include_loader (&IncludeFixture::Load, loop);
  CHECK (!loop_parser.parse ("@include loop.cfg\n"));
  CHECK (!loop_parser.error ().empty ());
}

TEST_CASE ("unit/config_listen") {
  testhost::FakeEngine engine;
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  // listen server: the first load binds the bot menu key
  engine.SetDedicatedServer (false);
  engine.SetCvar ("bind_menu_key", "g");

  testhost::FakeGameApi gamedll {};
  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDLL, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  // pfnGameInit is where the first main-config load runs
  table.pfnGameInit ();

  CHECK (!game.IsDedicatedServer ());

  bool saw_bind = false;

  for (const auto &cmd : engine.ServerCommands ()) {
    if (cmd.find ("bind") != ystl::String::InvalidIndex && cmd.find ("menu") != ystl::String::InvalidIndex) {
      saw_bind = true;
    }
  }
  CHECK (saw_bind);

  testhost::CloseFakeGame (gamedll);
}

TEST_CASE ("unit/config_mainstay") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  // listen boot: the dedicated flag is cached on first query, unlock before anything asks...
  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");
  engine.SetDedicatedServer (false);

  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDLL, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  // fixtures next: the server activation runs the first main load, which samples the disable flag...
  WriteConfFile (ConfFile ("custom"), "DisableLogFile = yes\n");
  WriteConfFile (ConfFile ("yapb"), "; main config fixture\n\nyb_debug 1\nyb_quota 5\nyb_autovacate 0\nyb_no_such_cvar hello\n");

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }

  // pin the ignore list and quota: re-apply deterministically on top of whatever the boot left...
  const ystl::String ignore_before = cv_ignore_cvars_on_changelevel.As<ystl::StringRef> ();
  cv_ignore_cvars_on_changelevel.Set ("yb_quota,yb_autovacate");
  cv_quota.Set (9);

  // the boot load already applied the fixture: stored values stick, ignored ones keep theirs...
  conf.LoadMainConfig (false);

  // ...a stored debug value applies, ignored cvars keep their live values...
  CHECK (cv_debug.As<int> () == 1);
  CHECK (cv_quota.As<int> () == 9);
  CHECK (cv_autovacate.As<int> () == 1);

  bool saw_bind = false;

  for (const auto &cmd : engine.ServerCommands ()) {
    if (cmd.find ("bind") != ystl::String::InvalidIndex && cmd.find ("menu") != ystl::String::InvalidIndex) {
      saw_bind = true;
    }
  }
  CHECK (saw_bind);

  // ...zero quota preserves the incoming value instead of the live one...
  cv_quota.Set (0);
  WriteConfFile (ConfFile ("yapb"), "; quota fixture\nyb_quota 5\n");
  conf.LoadMainConfig (false);
  CHECK (cv_quota.As<int> () == 5);
  cv_quota.Set (9);

  // ...the first load executes every line verbatim...
  WriteConfFile (ConfFile ("yapb"), "; first load fixture\nyb_debug 0\n");
  conf.LoadMainConfig (true);

  bool saw_debug = false;

  for (const auto &cmd : engine.ServerCommands ()) {
    if (cmd.find ("yb_debug 0") != ystl::String::InvalidIndex) {
      saw_debug = true;
    }
  }
  CHECK (saw_debug);

  // ...a missing file falls back to saving cvars...
  ystl::plat.remove_file (ConfFile ("yapb").chars ());
  conf.LoadMainConfig (false);

  ystl::plat.remove_file (ConfFile ("custom").chars ());
  conf.LoadCustomConfig ();

  ystl::logger.set_log_write_enabled (true);
  cv_debug.Set (0);
  cv_quota.Set (9);
  cv_ignore_cvars_on_changelevel.Set (ignore_before.chars ());
  engine.SetDedicatedServer (true);

  bots.Destroy ();
}

TEST_CASE ("unit/config_dialogue") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  const int chat_before = cv_chat.As<int> ();

  // garbage disables chat...
  WriteConfFile (ConfLangFile ("en_chat_dod"), "{{{\n");
  conf.LoadChatConfig ();
  CHECK (cv_chat.As<int> () == 0);
  cv_chat.Set (1);

  // ...the full matrix loads: every section, replies, game names and junk...
  ystl::String chat_v1 = "TopScalar = oops\nBogusSection {\n  x = 1\n}\n";
  chat_v1 += "raw Killed {\n  kill one\n  kill two\n}\nraw DeadChat {\n  dead one\n}\n";
  chat_v1 += "raw Welcome {\n  hello one\n}\nraw TeamAttack {\n  attack one\n}\nraw TeamKill {\n  teamkill one\n}\n";
  chat_v1 += "raw Unknown {\n  unknown one\n}\n";
  chat_v1 += "Replies {\n  GoodGroup {\n    key = hello\n    raw {\n      hi there\n      hello back\n    }\n  }\n";
  chat_v1 += "  BadGroup = oops\n  MixedGroup {\n    key = BOT\n    bogusentry = x\n";
  chat_v1 += "    raw {\n      only reply\n    }\n  }\n  SpaceGroup {\n    key = \" BOT \"\n    raw {\n      spaced reply\n    }\n";
  chat_v1 += "  }\n  PadGroup {\n    key = \"   \"\n    raw {\n      padded reply\n    }\n  }\n}\n";

  WriteConfFile (ConfLangFile ("en_chat_dod"), chat_v1);
  conf.LoadChatConfig ();

  CHECK (conf.HasChatBank (Chat::Kill));
  CHECK (conf.HasChatBank (Chat::Dead));
  CHECK (conf.HasChatBank (Chat::Hello));
  CHECK (conf.HasChatBank (Chat::TeamAttack));
  CHECK (conf.HasChatBank (Chat::TeamKill));
  CHECK (conf.HasChatBank (Chat::NoKeyword));
  CHECK (!conf.GetReplies ().empty ());
  CHECK (!conf.GetKeywordIndex ().empty ());

  // ...identical content keeps the current cycles...
  conf.LoadChatConfig ();
  CHECK (conf.HasChatBank (Chat::Kill));

  // ...a missing file disables chat...
  ystl::plat.remove_file (ConfLangFile ("en_chat_dod").chars ());
  conf.LoadChatConfig ();
  CHECK (cv_chat.As<int> () == 0);
  cv_chat.Set (chat_before);

  bots.Destroy ();
}

TEST_CASE ("unit/config_tongue") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  const ystl::String language_before = cv_language.As<ystl::StringRef> ();
  cv_language.Set ("xx");

  // menus translate their text once...
  ctrl.ShowMenu (MenuId::Main);

  // a missing non-english language only logs...
  conf.LoadLanguageConfig ();
  CHECK (conf.MissingTranslations ().empty ());

  // ...entries load without a Lang wrapper, junk and hollow pairs drop out...
  ystl::String lang_v1 = "Greet {\n  raw Original {\n    Hello test\n    Second line\n  }\n";
  lang_v1 += "  raw Translated {\n    Hola test\n    Segunda linea\n  }\n}\nScalarOops = ignored\n";
  lang_v1 += "NoOrig {\n  raw Translated {\n    x\n  }\n}\n";

  WriteConfFile (ConfLangFile ("xx_lang"), lang_v1);

  ystl::MemFile probe {};
  CHECK (conf.OpenConfig ("lang", "probe-missing", &probe, true));
  probe.close ();

  conf.LoadLanguageConfig ();
  CHECK (ystl::StringRef (conf.Translate ("Hello test\nSecond line")) == "Hola test\nSegunda linea");

  // ...identical content keeps the translations...
  conf.LoadLanguageConfig ();
  CHECK (ystl::StringRef (conf.Translate ("Hello test\nSecond line")) == "Hola test\nSegunda linea");

  // ...a Lang wrapper loads the same way...
  ystl::String lang_v2 = "Lang {\n  Bye {\n    raw Original {\n      Bye now\n    }\n    raw Translated {\n      Adios\n";
  lang_v2 += "    }\n  }\n}\n";

  WriteConfFile (ConfLangFile ("xx_lang"), lang_v2);
  conf.LoadLanguageConfig ();

  // ...garbage never parses, the previous translations survive...
  WriteConfFile (ConfLangFile ("xx_lang"), "{{{\n");
  conf.LoadLanguageConfig ();
  CHECK (ystl::StringRef (conf.Translate ("Bye now")) == "Adios");
  WriteConfFile (ConfLangFile ("xx_lang"), lang_v2);

  // ...unseen strings are collected for the missing list...
  CHECK (ystl::StringRef (conf.Translate ("Unseen phrase xyz")) == "Unseen phrase xyz");
  CHECK (ystl::StringRef (conf.Translate ("!!!")) == "!!!");
  CHECK (conf.MissingTranslations ().size () == 2);

  // ...hashing skips non-letters, labels camelize or fall back to the hash...
  CHECK (ConfigHook::HashLang ("a b!") == ConfigHook::HashLang ("ab"));
  CHECK (ConfigHook::MakeLabel ("!!!", 0x12345678u) == "Entry12345678");
  CHECK (ConfigHook::MakeLabel ("alpha beta gamma delta epsilon zeta", 1) == "AlphaBetaGammaDeltaEpsilon");

  // ...the missing list appends to the existing file with a backup...
  CHECK (conf.WriteMissingTranslations () == 2);
  CHECK (conf.MissingTranslations ().empty ());
  CHECK (ystl::plat.file_exists (ystl::strings.format ("%s.bak", ConfLangFile ("xx_lang").chars ())));

  // ...a corrupt language file fails the write...
  WriteConfFile (ConfLangFile ("xx_lang"), "{{{\n");
  CHECK (ystl::StringRef (conf.Translate ("Garbage miss")) == "Garbage miss");
  CHECK (conf.WriteMissingTranslations () == -1);

  // ...a missing file is created from scratch with a version header...
  ystl::plat.remove_file (ConfLangFile ("xx_lang").chars ());
  CHECK (ystl::StringRef (conf.Translate ("Fresh miss one")) == "Fresh miss one");
  CHECK (conf.WriteMissingTranslations () == 2);
  CHECK (conf.MissingTranslations ().empty ());

  // ...an unwritable file fails the write...
  ystl::plat.remove_file (ConfLangFile ("xx_lang").chars ());
  ystl::plat.create_directory (ConfLangFile ("xx_lang").chars ());
  CHECK (ystl::StringRef (conf.Translate ("Dir miss")) == "Dir miss");
  CHECK (conf.WriteMissingTranslations () == -1);
  ystl::plat.remove_directory (ConfLangFile ("xx_lang").chars ());

  conf.ShowCustomValues ();

  cv_language.Set (language_before.chars ());
  ystl::plat.remove_file (ConfLangFile ("xx_lang").chars ());
  ystl::plat.remove_file (ystl::strings.format ("%s.bak", ConfLangFile ("xx_lang").chars ()));

  bots.Destroy ();
}

TEST_CASE ("unit/config_staples") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  // the boot fills the fallback roster, so names are always at hand...
  HOST_REQUIRE (conf.PickBotName () != nullptr);

  // ...a lone name resolves, reloads refresh without reallocating...
  WriteConfFile (ConfFile ("names"), "raw Names {\n  Solo\n  ThisNameIsDefinitelyWayTooLongForTheBotLimitXYZ\n}\n");
  conf.LoadNamesConfig ();
  HOST_REQUIRE (conf.PickBotName () != nullptr);
  conf.LoadNamesConfig ();
  HOST_REQUIRE (conf.PickBotName () != nullptr);

  // ...garbage keeps the previous roster...
  WriteConfFile (ConfFile ("names"), "{{{\n");
  conf.LoadNamesConfig ();
  HOST_REQUIRE (conf.PickBotName () != nullptr);

  // ...named entries are skipped, long names are clipped...
  WriteConfFile (ConfFile ("names"), "Names {\n  SoloTwo\n  NamedOops = ignored\n  ThisNameIsDefinitelyWayTooLongForTheBotLimitXYZ\n}\n");
  conf.LoadNamesConfig ();
  HOST_REQUIRE (conf.PickBotName () != nullptr);

  // ...noise lists skip empties...
  CHECK (ConfigHook::LookupNoise ("WeaponFire, ,Explosion") == (Noise::WeaponFire | Noise::Explosion));

  // ...avatars load outside the xash engine...
  WriteConfFile (ConfFile ("avatars"), "Avatars {\n  avatar_one\n  avatar_two\n  NamedAva = avatar_three\n}\n");
  conf.LoadAvatarsConfig ();
  CHECK (!conf.GetRandomAvatar ().empty ());
  conf.LoadAvatarsConfig ();
  WriteConfFile (ConfFile ("avatars"), "{{{\n");
  conf.LoadAvatarsConfig ();

  // ...a missing file clears the banks...
  ystl::plat.remove_file (ConfFile ("avatars").chars ());
  conf.LoadAvatarsConfig ();
  CHECK (conf.GetRandomAvatar ().empty ());

  // ...difficulty parses every level and rejects the junk...
  ystl::String diff_v1 = "StrayScalar = 1\nNoob {\n  Reaction = 1.0 1.2\n  HeadshotChance = 21\n";
  diff_v1 += "  SeenThruWallChance = 11\n  HeardThruWallChance = 12\n  MaxRecoil = 33\n  AimError = 11.0 11.0 19.0\n}\n";
  diff_v1 += "Easy {\n  Reaction = 0.7\n}\nNormal {\n  HeadshotChance = 55\n  AimError = 1.0 2.0\n}\n";
  diff_v1 += "Hard {\n  Reaction = 0.3 0.45\n  HeadshotChance = 65\n}\nExpert {\n  Reaction = 0.15 0.3\n";
  diff_v1 += "  AimError = 1.0 2.0 3.0\n}\nBogus {\n  HeadshotChance = 5\n}\n";

  WriteConfFile (ConfFile ("difficulty"), diff_v1);
  conf.LoadDifficultyConfig ();

  const auto *noob = conf.GetDifficultyTweaks (Difficulty::Noob);
  HOST_REQUIRE (noob != nullptr);
  CHECK (noob->reaction[1] > 1.19f && noob->reaction[1] < 1.21f);
  CHECK (noob->headshot_pct == 21);

  const auto *normal = conf.GetDifficultyTweaks (Difficulty::Normal);
  HOST_REQUIRE (normal != nullptr);
  CHECK (normal->headshot_pct == 55);

  conf.LoadDifficultyConfig ();
  WriteConfFile (ConfFile ("difficulty"), "{{{\n");
  conf.LoadDifficultyConfig ();

  // ...custom values accept bare and named scalars...
  WriteConfFile (ConfFile ("custom"), "TopScalar = topvalue\nBareTopItem\nTestSection {\n  TestKey = TestValue\n  BareInner\n}\n");
  conf.LoadCustomConfig ();
  CHECK (conf.FetchCustom ("TestKey") == "TestValue");
  CHECK (conf.FetchCustom ("TopScalar") == "topvalue");
  conf.LoadCustomConfig ();

  WriteConfFile (ConfFile ("custom"), "{{{\n");
  conf.LoadCustomConfig ();

  ystl::plat.remove_file (ConfFile ("custom").chars ());
  conf.LoadCustomConfig ();

  ystl::plat.remove_file (ConfFile ("avatars").chars ());
  ystl::plat.remove_file (ConfFile ("difficulty").chars ());
  ystl::plat.remove_file (ConfFile ("names").chars ());

  bots.Destroy ();
}

TEST_CASE ("unit/config_gamedef") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  engine.Initialise (YAPB_TEST_GAMEDIR "/dod");

  HOST_REQUIRE (testhost::ResolveFakeGame (YAPB_TEST_GAMEDLL, gamedll));
  gamedll.reset ();

  GiveFnptrsToDll (&engine.Funcs (), &engine.Globals ());
  HOST_REQUIRE (gamedll.entered () != 0);

  gamefuncs_t table {};
  HOST_REQUIRE (GetEntityAPI (&table, 140) != 0);

  game.Precache ();
  table.pfnServerActivate (engine.EdictList (), engine.EdictCount (), 16);

  if (analyzer.IsAnalyzing ()) {
    analyzer.Suspend ();
  }

  // garbage keeps the builtins...
  WriteConfFile (ConfFile ("gamedef"), "{{{\n");
  conf.LoadGameDefConfig ();

  // ...sounds need valid flags...
  ystl::String gamedef_v1 = "NonBlockEntry = 5\nHearableSounds {\n  zzcfgtest {\n    Flags = WeaponFire, Explosion\n";
  gamedef_v1 += "    Radius = 100.0\n    Duration = 0.5\n  }\n  badsound {\n    Flags = BogusFlag\n  }\n}\n";
  gamedef_v1 += "Sentences {\n  alpha\n  bravo\n}\n";

  WriteConfFile (ConfFile ("gamedef"), gamedef_v1);
  conf.LoadGameDefConfig ();

  const SoundTemplate *tmpl = ConfigHook::ClassifySound ("zzcfgtest-1.wav");
  HOST_REQUIRE (tmpl != nullptr);
  CHECK (tmpl->base_radius == 100.0f);
  CHECK (tmpl->duration == 0.5f);

  ystl::plat.remove_file (ConfFile ("gamedef").chars ());
  conf.LoadGameDefConfig ();

  bots.Destroy ();
}

TEST_CASE ("unit/config_versions") {
  testhost::FakeEngine engine;
  testhost::FakeGameApi gamedll {};

  BootConfig (engine, gamedll);

  // the game name is the one of day of defeat, the short one under a pinned roll...
  ystl::rg.force_chance (false);
  CHECK (conf.GetGameName () == "Day of Defeat");
  ystl::rg.force_chance (true);
  CHECK (conf.GetGameName () == "DoD");
  ystl::rg.clear_forced ();

  // ...a language file never opens for english...
  ystl::MemFile english {};
  CHECK (!conf.OpenConfig ("lang", "gone", &english, true));

  // ...reads track content until a load snapshots it...
  WriteConfFile (ConfFile ("testcfg"), "hello test\n");

  ystl::String text {};
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);

  ConfigHook::MarkApplied ("testcfg", text);
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Unchanged);

  // ...re-marking with new content updates the stored snapshot...
  ConfigHook::MarkApplied ("testcfg", "hello test changed\n");
  WriteConfFile (ConfFile ("testcfg"), "hello test changed\n");
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Unchanged);

  WriteConfFile (ConfFile ("testcfg"), "hello test other\n");
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Ready);

  // ...outdated versions never reach the parser...
  ConfigHook::ForgetSnapshot ("testcfg");
  WriteConfFile (ConfFile ("testcfg"), "; @version 0.1\nold = 1\n");
  CHECK (ConfigHook::ReadText ("testcfg", "gone", text, false) == ConfigRead::Missing);

  CHECK (ConfigHook::CheckVersion ("testcfg", "plain handmade config"));
  CHECK (!ConfigHook::CheckVersion ("testcfg", "; @version 0.1\nold = 1\n"));
  CHECK (ConfigHook::CheckVersion ("testcfg", "; @version 4.7\nnew = 1\n"));
  CHECK (!ConfigHook::CheckVersion ("testcfg", "; @version 4\nnew = 1\n"));
  CHECK (ConfigHook::CheckVersion ("testcfg", "; @version 99.99\nnew = 1\n"));

  // ...an already open file is closed before reopening...
  WriteConfFile (ConfFile ("testcfg"), "hello test\n");
  ystl::MemFile open_first {};
  HOST_REQUIRE (open_first.open (ConfFile ("testcfg")));
  CHECK (conf.OpenConfig ("testcfg", "gone", &open_first, false));
  open_first.close ();

  // ...a missing translation falls back to english...
  const ystl::String language_before = cv_language.As<ystl::StringRef> ();
  cv_language.Set ("xx");
  WriteConfFile (ConfLangFile ("en_chat_dod"), "raw Killed {\n  hi one\n}\n");
  ystl::MemFile fallback {};
  CHECK (conf.OpenConfig ("chat_dod", "gone", &fallback, true));
  fallback.close ();
  cv_language.Set (language_before.chars ());

  // ...map configs execute when the file exists...
  WriteConfFile (MapSpecificFile (), "yb_quota 9\n");
  conf.LoadMapSpecificConfig ();

  bool saw_exec = false;

  for (const auto &cmd : engine.ServerCommands ()) {
    if (cmd.find ("exec") != ystl::String::InvalidIndex) {
      saw_exec = true;
    }
  }
  CHECK (saw_exec);

  ystl::plat.remove_file (ConfFile ("testcfg").chars ());
  ystl::plat.remove_file (ConfLangFile ("en_chat_dod").chars ());
  ystl::plat.remove_file (MapSpecificFile ().chars ());

  bots.Destroy ();
}

} // namespace bot
