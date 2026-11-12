//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

Config::Config () {
  constexpr auto chat_size = ystl::to_underlying (Chat::Count);

  chat_.resize (chat_size);
  chat_order_.resize (chat_size);
  chat_pos_.resize (chat_size);
}

ystl::StringRef Config::PickRandomFromChatBank (Chat chat_type) {
  const auto id = ystl::to_underlying (chat_type);
  auto &bank = chat_[id];

  if (bank.empty ()) {
    return "";
  }
  auto &order = chat_order_[id];
  auto &pos = chat_pos_[id];

  if (order.size () != bank.size () || pos >= order.size ()) {
    order.clear (); // rebuild shuffled cycle

    for (size_t i = 0; i < bank.size (); ++i) {
      order.push (i);
    }
    order.shuffle ();
    pos = 0;
  }
  return bank[order[pos++]];
}

ystl::StringRef Config::GetGameName () const {
  // the game name for the %d chat placeholder
  return ystl::rg.chance (30) ? "DoD" : "Day of Defeat";
}

void Config::LoadConfigs () {
  SetupMemoryFiles ();

  LoadCustomConfig ();
  LoadNamesConfig ();
  LoadChatConfig ();
  LoadLanguageConfig ();
  LoadAvatarsConfig ();
  LoadDifficultyConfig ();
}

void Config::LoadMainConfig (bool is_first_load) {
  SetupMemoryFiles ();

  auto needs_to_ignore_var = [] (ystl::Array<ystl::String> &list, const char *needle) {
    return ystl::find_if (list, [&] (const auto &var) {
      return var == needle;
    }) != nullptr;
  };

  auto store_var_value = [] (cvar_t *c, ystl::StringRef value) {
    auto &list = cvars.Get ();

    for (auto &var : list) {
      if (var.name == c->name) {
        var.value = value;
        engfuncs.pfnCvar_DirectSet (c, value.chars ());

        break;
      }
    }
  };

  ystl::String line {};
  ystl::MemFile file {};

  auto ignore = ystl::String (cv_ignore_cvars_on_changelevel.As<ystl::StringRef> ()).split (",");

  // this is does the same as exec of engine, but not overwriting values of cvars specified in cv_ignore_cvars_on_changelevel
  if (OpenConfig (product.name_lower, "Bot main config file is not found.", &file, false)) {
    while (file.get_line (line)) {
      line.trim ();

      if (IsCommentLine (line)) {
        continue;
      }

      if (is_first_load) {
        game.ServerCommand (line.chars ());
        continue;
      }
      auto keyval = line.split (" ");

      if (keyval.size () > 1) {
        auto key = keyval[0].trim ().chars ();
        auto cvar = engfuncs.pfnCVarGetPointer (key);

        if (cvar != nullptr) {
          auto value = const_cast<char *> (keyval[1].trim ().trim ("\"").trim ().chars ());

          if (needs_to_ignore_var (ignore, key) && !ystl::strings.matches (value, cvar->string)) {

            // preserve quota number if it's zero
            if (cv_quota.Name () == cvar->name && cv_quota.As<int> () <= 0) {
              store_var_value (cvar, value);
              continue;
            }
            ctrl.Msg ("Bot CVAR '%s' differs from the stored in the config (%s/%s). Ignoring.", cvar->name, cvar->string, value);

            // ensure cvar will have old value
            store_var_value (cvar, cvar->string);
          }
          else {
            store_var_value (cvar, value);
          }
        }
        else {
          game.ServerCommand (line.chars ());
        }
      }
    }
    file.close ();
  }
  else {
    game.ServerCommand (ystl::strings.format ("%s cvars save", product.cmd_pri));
  }

  // android is a bit hard to play, lower the difficulty by default
  if (ystl::plat.android && cv_difficulty.As<int> () > 3) {
    cv_difficulty.Set (3);
  }

  // preload custom config
  conf.LoadCustomConfig ();

  // startup the sockets on windows and check if our host is available
  if (is_first_load) {
    ystl::http.startup (
      conf.FetchCustom ("CheckConnectivityHost"), "Bot is unable to check network availability. Networking features are disabled.");
  }

  // bind the correct menu key for bot menu
  if (!game.IsDedicatedServer ()) {
    auto val = cv_bind_menu_key.As<ystl::StringRef> ();

    if (!val.empty ()) {
      game.ServerCommand ("bind \"%s\" \"%s menu\"", val, product.cmd_pri);
    }
  }
  static const bool disable_log_write = conf.FetchCustom ("DisableLogFile").starts_with ("yes");

  // disable logger if requested
  ystl::logger.set_log_write_enabled (!disable_log_write);

  if (disable_log_write) {
    game.Print ("Bot logging is disabled.");
  }
}

void Config::LoadNamesConfig () {
  SetupMemoryFiles ();

  ystl::String text {};

  constexpr auto kMaxNameLen = 32;
  constexpr auto kInvalidBotName = -1;

  // refresh unchanged configs without reallocating, only reset usage and reshuffle
  const auto refresh_names = [&] () {
    for (auto &name : bot_names_) {
      name.used_by = -1;
    }
    bot_names_.shuffle ();
  };
  const auto rc = ReadConfigText ("names", "Name configuration file not found. Falling back to built-in names.", text);

  if (rc == ConfigRead::Unchanged) {
    refresh_names ();
    return;
  }

  // naming initialization (shared across languages)
  if (rc == ConfigRead::Ready) {
    ystl::ConfParser parser;

    if (!parser.parse (text)) {
      ystl::logger.error ("names.%s: %s", kConfigExtension, parser.error ().chars ());
    }
    else if (const auto *names = parser.document ().find ("Names")) {
      bot_names_.clear ();

      for (const auto &node : names->children ()) {
        if (!node->is_item ()) {
          continue;
        }
        auto name = node->value ();

        // max botname is 32 characters
        if (name.size () > kMaxNameLen - 1) {
          name = name.substr (0, kMaxNameLen - 1);
        }
        bot_names_.emplace (name, kInvalidBotName);
      }
    }
  }

  // built-in bot names, used as a fallback when the names config is missing, empty, or comments-only
  static constexpr ystl::StringRef kDefaultBotNames[] = { ".e7`~Silent", "007", "AttAckA", "BDM-WhiteViper", "Deadlynome", "DrEdGe FuEgO",
    "FatManMGS2", "Firestorm", "Gilroy", "Helios", "Magnus", "RAGE OF THE BOY", "Shadow-Death", "Tator", "Texas", "The BiG SMUT", "Zachalicious",
    "alldritc", "bjaren", "bunkerking111", "hoop", "iamblazed", "intangible", "joem91606", "kirby", "simslater", "sk8_sam_101", "thunder",
    "waeldreegia", "wiggles", "wind", "xUTxJackFrost", "$$$KH9I3b_FOBOS$$$", "4epalno", "Aracurd", "BigMann", "DEZ'0", "Danger", "DeadlyHunter",
    "Diman", "EDDY", "FXtrt", "Inf3ktRo", "KBAC", "MaximAnohin", "N4K3d", "Nicolay.Myasnikov", "No_Entry", "Put", "SPorT", "SpiseeCoics",
    "Vanes", "Yo", "ZiGNoff", "aka.", "buredos", "demiurg", "lkfun", "radist", "shalatonchik", "slava", "trouble", "zeddd", "~ASUS~" };

  // built-in fallback when names config is missing, empty, or comments-only
  if (bot_names_.empty ()) {
    for (const auto &name : kDefaultBotNames) {
      bot_names_.emplace (name, kInvalidBotName);
    }
  }
  refresh_names ();
  MarkConfigApplied ("names", text);
}

void Config::LoadChatConfig () {
  SetupMemoryFiles ();

  ystl::String text {};

  const auto reset_cycles = [&] () {
    for (size_t i = 0; i < chat_.size (); ++i) {
      chat_order_[i].clear (); // force rebuild of shuffled cycle on next pick
      chat_pos_[i] = 0;
    }
  };
  const ystl::StringRef chat_file = "chat_dod";
  const auto rc = ReadConfigText (chat_file, "Couldn't open chat configuration.", text, true);

  if (rc == ConfigRead::Missing) {
    cv_chat.Set (0);

    return;
  }

  if (rc == ConfigRead::Unchanged) {
    return; // keep current cycles, so map change doesn't reset variety
  }
  ystl::ConfParser parser {};

  if (!parser.parse (text)) {
    ystl::logger.error ("chat.%s: %s", kConfigExtension, parser.error ().chars ());
    cv_chat.Set (0);

    return;
  }
  const auto *chat = parser.document ().find ("Chat");

  if (!chat) {
    chat = &parser.document ();
  }

  // clear all the stuff before loading new one
  for (auto &item : chat_) {
    item.clear ();
  }
  replies_.clear ();
  keyword_index_.clear ();

  // chat section names (matches block names in chat.cfg)
  static constexpr struct ChatSection {
    ystl::StringRef name {};
    Chat id {};
  } kSections[] = {
    { "Killed",     Chat::Kill       },
    { "DeadChat",   Chat::Dead       },
    { "Welcome",    Chat::Hello      },
    { "TeamAttack", Chat::TeamAttack },
    { "TeamKill",   Chat::TeamKill   },
    { "Unknown",    Chat::NoKeyword  }
  };

  for (const auto &node : chat->children ()) {
    if (!node->is_block ()) {
      ystl::logger.error ("chat.%s: unexpected entry '%s'. Entry ignored.", kConfigExtension, node->name ().chars ());

      continue;
    }

    if (ystl::strings.matches (node->name ().chars (), "Replies")) {
      // reply groups: 'key' scalars for keywords, anonymous raw block for verbatim replies
      for (const auto &group : node->children ()) {
        if (!group->is_block ()) {
          ystl::logger.error ("chat.%s: unexpected entry '%s' in Replies. Entry ignored.", kConfigExtension, group->name ().chars ());

          continue;
        }
        ystl::Array<ystl::String> keywords {};
        ystl::Array<ystl::String> replies {};

        for (const auto &entry : group->children ()) {
          if (entry->is_block ()) {
            for (const auto &item : entry->children ()) {
              replies.emplace (item->value ());
            }

            if (!keywords.empty () && !replies.empty ()) {
              replies_.emplace (keywords, replies);
            }
            keywords.clear ();
            replies.clear ();
          }
          else if (ystl::strings.matches (entry->name ().chars (), "key") && !entry->value ().empty ()) {
            keywords.emplace (ystl::utf8tools.str_to_upper (entry->value ()));
          }
          else if (!ystl::strings.matches (entry->name ().chars (), "key")) {
            ystl::logger.error ("chat.%s: unexpected entry '%s' in reply group. Entry ignored.", kConfigExtension, entry->name ().chars ());
          }
        }
      }
      continue;
    }

    for (const auto &section : kSections) {
      if (!ystl::strings.matches (node->name ().chars (), section.name.chars ())) {
        continue;
      }
      auto *chat_array = &chat_[ystl::to_underlying (section.id)];

      for (const auto &item : node->children ()) {
        chat_array->push (item->value ());
      }
      break;
    }
  }

  reset_cycles ();

  // build keyword index for fast lookup
  BuildKeywordIndex ();

  MarkConfigApplied (chat_file, text);
}

void Config::BuildKeywordIndex () {
  // map each keyword hash to reply indices for fast lookup

  keyword_index_.clear ();

  for (size_t i = 0; i < replies_.size (); ++i) {
    const auto &reply = replies_[i];

    for (const auto &keyword : reply.keywords) {
      size_t start = 0, end = keyword.size ();

      while (start < end && keyword[start] == ' ') { // trim padding, so " BOT " indexes as "BOT"
        ++start;
      }
      while (end > start && keyword[end - 1] == ' ') {
        --end;
      }

      if (end <= start) {
        continue;
      }
      const auto hash = ystl::detail::fnv1a32_n (keyword.chars () + start, end - start);

      if (!keyword_index_.exists (hash)) {
        keyword_index_[hash] = ystl::SmallArray<size_t> {};
      }
      keyword_index_[hash].push (i);
    }
  }
}

void Config::LoadLanguageConfig () {
  SetupMemoryFiles ();
  missing_translations_.clear (); // new language, fresh missing strings list

  ystl::String text {};

  const auto rc = ReadConfigText ("lang", "Specified language not found.", text, true);

  if (rc == ConfigRead::Missing) {
    if (cv_language.As<ystl::StringRef> () != "en") {
      ystl::logger.error ("Couldn't load language configuration.");
    }
    return;
  }

  if (rc == ConfigRead::Unchanged) {
    return; // translations intact, missing list already cleared above
  }
  ystl::ConfParser parser {};

  if (!parser.parse (text)) {
    ystl::logger.error ("lang.%s: %s", kConfigExtension, parser.error ().chars ());
    return;
  }
  const auto *lang = parser.document ().find ("Lang");

  if (!lang) {
    lang = &parser.document ();
  }

  // joins raw block lines back into the multi-line string
  auto join_lines = [] (const ystl::ConfNode *block) {
    ystl::String result {};

    for (const auto &item : block->children ()) {
      if (!result.empty ()) {
        result += '\n';
      }
      result += item->value ();
    }
    return result;
  };

  // clear all the translations before new load
  language_.clear ();

  for (const auto &entry : lang->children ()) {
    if (!entry->is_block ()) {
      ystl::logger.error ("lang.%s: unexpected entry '%s'. Entry ignored.", kConfigExtension, entry->name ().chars ());

      continue;
    }
    const auto *original = entry->find ("Original");
    const auto *translated = entry->find ("Translated");

    if (!original || !translated || original->size () == 0 || translated->size () == 0) {
      continue;
    }
    auto key = join_lines (original);

    language_[HashLangString (key.chars ())] = join_lines (translated);
  }
  MarkConfigApplied ("lang", text);
}

void Config::LoadAvatarsConfig () {
  SetupMemoryFiles ();

  if (game.Is (GameFlags::Xash3D)) {
    return;
  }
  ystl::String text {};

  const auto rc = ReadConfigText ("avatars", "Avatars config file not found. Avatars will not be displayed.", text);

  if (rc == ConfigRead::Unchanged) {
    return; // avatars intact
  }
  avatars_.clear ();

  if (rc == ConfigRead::Missing) {
    return;
  }
  ystl::ConfParser parser {};

  if (!parser.parse (text)) {
    ystl::logger.error ("avatars.%s: %s", kConfigExtension, parser.error ().chars ());
    return;
  }

  if (auto *root = parser.document ().find ("Avatars")) {
    for (const auto &node : root->children ()) {
      if (node->is_scalar () && !node->value ().empty ()) {
        avatars_.push (ystl::String (node->value ()));
      }
    }
  }
  MarkConfigApplied ("avatars", text);
}

void Config::LoadDifficultyConfig () {
  SetupMemoryFiles ();

  ystl::String text {};

  const auto rc = ReadConfigText ("difficulty", "Difficulty config file not found. Loading defaults.", text);

  if (rc == ConfigRead::Unchanged) {
    return; // tweaks intact
  }

  // initialize defaults
  difficulty_[Difficulty::Noob] = {
    { 1.0f, 1.4f },
    20, 34, { 12.0f, 12.0f, 20.0f }
  };
  difficulty_[Difficulty::Easy] = {
    { 0.7f, 1.0f },
    35, 30, { 8.0f, 8.0f, 14.0f }
  };
  difficulty_[Difficulty::Normal] = {
    { 0.5f, 0.7f },
    50, 27, { 5.0f, 5.0f, 10.0f }
  };
  difficulty_[Difficulty::Hard] = {
    { 0.3f, 0.45f },
    65, 24, { 2.0f, 2.0f, 4.0f }
  };
  difficulty_[Difficulty::Expert] = {
    { 0.15f, 0.3f },
    80, 21, { 0.0f, 0.0f, 0.0f }
  };

  if (rc == ConfigRead::Missing) {
    return;
  }
  ystl::ConfParser parser;

  if (!parser.parse (text)) {
    ystl::logger.error ("difficulty.%s: %s", kConfigExtension, parser.error ().chars ());
    return;
  }

  // each root block is a difficulty level with named tweak values
  for (const auto &level : parser.document ().children ()) {
    if (!level->is_block ()) {
      continue;
    }
    Difficulty id = Difficulty::Invalid;

    if (level->name () == "Noob") {
      id = Difficulty::Noob;
    }
    else if (level->name () == "Easy") {
      id = Difficulty::Easy;
    }
    else if (level->name () == "Normal") {
      id = Difficulty::Normal;
    }
    else if (level->name () == "Hard") {
      id = Difficulty::Hard;
    }
    else if (level->name () == "Expert") {
      id = Difficulty::Expert;
    }
    else {
      ystl::logger.error ("difficulty.%s: unknown difficulty level '%s'. Entry ignored.", kConfigExtension, level->name ().chars ());
      continue;
    }
    auto diff = &difficulty_[id];

    if (auto *value = level->find ("Reaction")) {
      const auto reaction = value->as_list ();

      if (reaction.size () != 2) {
        ystl::logger.error (
          "difficulty.%s: 'Reaction' of '%s' must contain two values. Entry ignored.", kConfigExtension, level->name ().chars ());
      }
      else {
        diff->reaction[0] = reaction[0].as<float> ();
        diff->reaction[1] = reaction[1].as<float> ();
      }
    }
    diff->headshot_pct = level->get_int ("HeadshotChance", diff->headshot_pct);
    diff->max_recoil = level->get_int ("MaxRecoil", diff->max_recoil);

    if (auto *value = level->find ("AimError")) {
      const auto aim_error = value->as_list ();

      if (aim_error.size () != 3) {
        ystl::logger.error (
          "difficulty.%s: 'AimError' of '%s' must contain three values. Entry ignored.", kConfigExtension, level->name ().chars ());
      }
      else {
        diff->aim_error.x = aim_error[0].as<float> ();
        diff->aim_error.y = aim_error[1].as<float> ();
        diff->aim_error.z = aim_error[2].as<float> ();
      }
    }
  }
  MarkConfigApplied ("difficulty", text);
}

void Config::LoadMapSpecificConfig () {
  auto map_specific_config =
    ystl::strings.join_path (folders.config, "maps", ystl::strings.format ("%s.%s", game.GetMapName (), kConfigExtension));

  // check existence of file
  if (ystl::plat.file_exists (ystl::strings.join_path (bstor.GetRunningPath (), map_specific_config).chars ())) {

    auto map_specific_config_for_exec = ystl::strings.join_path (bstor.GetRunningPathVfs (), map_specific_config);
    map_specific_config_for_exec.replace ("\\", "/");

    game.ServerCommand ("exec %s", map_specific_config_for_exec);
    ctrl.Msg ("Executed map-specific config: %s", map_specific_config_for_exec);
  }
}

void Config::LoadCustomConfig () {
  ystl::String text {};

  const auto rc = ReadConfigText ("custom", "Custom config file not found. Loading defaults.", text);

  if (rc == ConfigRead::Unchanged) {
    return; // custom values intact
  }

  // refill in place so the buckets survive across map loads
  auto set_defaults = [&] () {
    static constexpr struct CustomDefault {
      ystl::StringRef key {};
      ystl::StringRef value {};
    } kDefaults[] = {
      { "AMXParachuteCvar",      "sv_parachute"                       },
      { "ModeWallClassname",     "test_effect"                        },
      { "EnableFakeBotFeatures", "no"                                 },
      { "DisableLogFile",        "no"                                 },
      { "DisableSpawnControl",   "no"                                 },
      { "UnlockThinkFPS",        "no"                                 },
      { "BlockedClientCommands", "lastinv"                            },
      { "CheckConnectivityHost", GraphUrlResolver::kConnectivityHost  },
      { "GraphGithubDownload",   GraphUrlResolver::kGithubDownloadUrl },
      { "GraphRussiaDownload",   GraphUrlResolver::kRussiaDownloadUrl },
      { "GraphWorkersUpload",    GraphUrlResolver::kWorkersBaseUrl    },
      { "GraphRussiaWorker",     GraphUrlResolver::kRussiaWorkerUrl   },
      { "GraphLegacyBase",       GraphUrlResolver::kLegacyBaseUrl     },
      { "GraphLegacyUpload",     GraphUrlResolver::kLegacyUploadUrl   }
    };

    custom_.clear ();

    for (const auto &def : kDefaults) {
      custom_[ystl::String (def.key)] = ystl::String (def.value);
    }
  };
  auto rebuild_blocked = [&] () {
    blocked_client_commands_.clear ();

    for (auto part : FetchCustom ("BlockedClientCommands").split (",")) {
      for (auto token : part.split (" ")) {
        const auto cleaned = ystl::Tokenizer::trim (token, " \t\r\n");

        if (!cleaned.empty ()) {
          blocked_client_commands_.push (ystl::String (cleaned));
        }
      }
    }
  };
  set_defaults ();
  rebuild_blocked ();

  if (rc == ConfigRead::Missing) {
    return;
  }
  ystl::ConfParser parser {};

  if (!parser.parse (text)) {
    ystl::logger.error ("custom.%s: %s", kConfigExtension, parser.error ().chars ());
    return;
  }

  for (const auto &node : parser.document ().children ()) {
    if (node->is_scalar ()) {
      if (!node->name ().empty ()) {
        custom_[ystl::String (node->name ())] = ystl::String (node->value ());
      }
      continue;
    }

    for (const auto &entry : node->children ()) {
      if (entry->is_scalar () && !entry->name ().empty ()) {
        custom_[ystl::String (entry->name ())] = ystl::String (entry->value ());
      }
    }
  }
  rebuild_blocked ();
  MarkConfigApplied ("custom", text);
}

void Config::SetupMemoryFiles () {
  static bool set_memory_pointers = true;

  auto wrap_load_file = [] (const char *filename, int *length) {
    return engfuncs.pfnLoadFileForMe (filename, length);
  };

  auto wrap_free_file = [] (void *buffer) {
    engfuncs.pfnFreeFile (buffer);
  };

  if (set_memory_pointers) {
    ystl::FileLoader::instance ().initialize (ystl::move (wrap_load_file), ystl::move (wrap_free_file));
    set_memory_pointers = false;
  }
}

Name *Config::PickBotName () {
  if (bot_names_.empty ()) {
    return nullptr;
  }

  for (size_t i = 0; i < bot_names_.size () * 2; ++i) {
    auto bn = &bot_names_.random ();

    if (bn->name.empty () || bn->used_by != -1) {
      continue;
    }
    return bn;
  }
  return nullptr;
}

void Config::ClearUsedName (Bot *bot) {
  for (auto &bn : bot_names_) {
    if (bn.used_by == bot->Index ()) {
      bn.used_by = -1;
      break;
    }
  }
}

void Config::SetBotNameUsed (const int index, ystl::StringRef name) {
  for (auto &bn : bot_names_) {
    if (bn.name == name) {
      bn.used_by = index;
      break;
    }
  }
}

Noise Config::LookupNoiseFlags (ystl::StringRef value) {
  // noise classification names
  static constexpr struct {
    ystl::StringRef name {};
    Noise flag {};
  } kNames[] = {
    { "HitFall",    Noise::HitFall    },
    { "Pickup",     Noise::Pickup     },
    { "Ammo",       Noise::Ammo       },
    { "Broke",      Noise::Broke      },
    { "Door",       Noise::Door       },
    { "WeaponFire", Noise::WeaponFire },
    { "Footstep",   Noise::Footstep   },
    { "Explosion",  Noise::Explosion  },
    { "Ricochet",   Noise::Ricochet   },
    { "Misc",       Noise::Misc       }
  };

  Noise result {};
  const auto has_comma = value.find (",") != ystl::String::InvalidIndex;

  for (auto &token : value.split<ystl::String> (has_comma ? "," : " ")) {
    token.trim ();

    if (token.empty ()) {
      continue;
    }
    bool matched = false;

    for (const auto &entry : kNames) {
      if (ystl::strings.matches (token.chars (), entry.name.chars ())) {
        result |= entry.flag;
        matched = true;

        break;
      }
    }

    if (!matched) {
      ystl::logger.error ("gamedef.%s: unknown noise flag '%s'.", kConfigExtension, token.chars ());
    }
  }
  return result;
}

ConfigRead Config::ReadConfigText (
  ystl::StringRef file_name, ystl::StringRef error_if_not_exists, ystl::String &out_text, bool language_dependant) {
  ystl::MemFile file {};

  if (!OpenConfig (file_name, error_if_not_exists, &file, language_dependant)) {

    // gone files must re-run their fallback every load (and reparse if they reappear)
    ForgetConfigSnapshot (file_name);
    return ConfigRead::Missing;
  }

  // file is already fully loaded in memory (pfnloadfileforme), hand it over in a single copy
  out_text.assign (file.view ());

  if (!CheckConfigVersion (file_name, out_text)) {
    ForgetConfigSnapshot (file_name);
    return ConfigRead::Missing;
  }

  const auto hash = out_text.hash ();
  const auto size = out_text.size ();

  for (const auto &snap : config_snapshots_) {
    if (snap.name == file_name) {
      return (snap.hash == hash && snap.size == size) ? ConfigRead::Unchanged : ConfigRead::Ready;
    }
  }
  return ConfigRead::Ready;
}

void Config::MarkConfigApplied (ystl::StringRef file_name, ystl::StringRef text) {
  const auto hash = text.hash ();
  const auto size = text.size ();

  for (auto &snap : config_snapshots_) {
    if (snap.name == file_name) {
      snap.hash = hash;
      snap.size = size;

      return;
    }
  }
  ConfigSnapshot snap {};

  snap.name = file_name;
  snap.hash = hash;
  snap.size = size;

  config_snapshots_.push (ystl::move (snap));
}

void Config::ForgetConfigSnapshot (ystl::StringRef file_name) {
  config_snapshots_.erase_if ([&file_name] (const ConfigSnapshot &snap) {
    return snap.name == file_name;
  });
}

bool Config::CheckConfigVersion (ystl::StringRef file_name, ystl::StringRef text) {
  // rejects configs saved by outdated bot versions, before they reach the parser

  const auto marker = text.find ("@version");

  if (marker == ystl::String::InvalidIndex) {
    return true; // no version marker, assume a hand-made config
  }

  // only scan a small window after the marker, config headers are short
  const auto length = text.size ();
  const auto limit = ystl::min (marker + 64, length);

  auto major = 0, minor = 0;
  auto ch = marker + 8; // length of "@version"

  while (ch < limit && (text[ch] < '0' || text[ch] > '9')) {
    ++ch;
  }

  while (ch < limit && text[ch] >= '0' && text[ch] <= '9') {
    major = major * 10 + (text[ch] - '0');
    ++ch;
  }

  if (ch < limit && text[ch] == '.') {
    ++ch;

    while (ch < limit && text[ch] >= '0' && text[ch] <= '9') {
      minor = minor * 10 + (text[ch] - '0');
      ++ch;
    }
  }

  if (major < kMinimalConfigVersionMajor || (major == kMinimalConfigVersionMajor && minor < kMinimalConfigVersionMinor)) {
    ystl::logger.error (
      "%s.%s: configuration is from an outdated bot version (found %d.%d, minimum required %d.%d). Please remove or update your "
      "bot configs, so they're regenerated.",
      file_name.chars (), kConfigExtension, major, minor, kMinimalConfigVersionMajor, kMinimalConfigVersionMinor);
    return false;
  }
  return true;
}

void Config::LoadGameDefConfig () {
  SetupMemoryFiles ();

  ystl::String text {};

  if (ReadConfigText ("gamedef", "Game definition config file not found. Loading built-in defaults.", text) != ConfigRead::Ready) {
    return;
  }
  ystl::ConfParser parser;

  if (!parser.parse (text)) {
    ystl::logger.error ("gamedef.%s: %s", kConfigExtension, parser.error ().chars ());
    return;
  }

  // keep the document alive: weapon names/models and sound prefixes reference its strings
  gamedef_ = parser.take_document ();

  ApplySoundDefs (gamedef_.find ("HearableSounds"));

  util.ApplySentenceDefs (gamedef_.find ("Sentences"));
}

void Config::ApplySoundDefs (const ystl::ConfNode *root) {
  if (!root) {
    return;
  }
  ystl::Array<SoundTemplate> templates {};

  for (const auto &entry : root->children ()) {
    if (!entry->is_block ()) {
      continue;
    }
    SoundTemplate tmpl {};

    // section name is the sound prefix; string storage is owned by m_gamedef
    tmpl.prefix = entry->name ().chars ();
    tmpl.flags = LookupNoiseFlags (entry->get_string ("Flags"));

    if (tmpl.flags == Noise (0)) {
      ystl::logger.error ("gamedef.%s: sound template '%s' has no valid flags. Entry ignored.", kConfigExtension, entry->name ().chars ());
      continue;
    }
    tmpl.base_radius = entry->get_float ("Radius", 2048.0f);
    tmpl.duration = entry->get_float ("Duration", 2.0f);

    templates.push (tmpl);
  }

  // replace built-in templates only when the section has valid entries
  if (!templates.empty ()) {
    sounds.ApplyTemplates (ystl::move (templates));
  }
}

const char *Config::Translate (ystl::StringRef input) {
  // this function translate input string into needed language

  // english is the source language and has no language file, so there is nothing to translate or collect
  if (language_.empty ()) {
    return input.chars ();
  }
  auto hash = HashLangString (input.chars ());

  if (language_.exists (hash)) {
    auto &translated = language_[hash];

    // translation files lose empty lines on load, restore them once and keep the result
    if (input.find ("\n\n") != ystl::StringRef::InvalidIndex && translated.find ("\n\n") == ystl::String::InvalidIndex) {
      translated = RestoreBlankLines (input, translated);
    }
    return translated.chars ();
  }

  // remember untranslated strings, so they can be listed with 'yb debug translate'
  if (!missing_translations_.exists (hash)) {
    missing_translations_[hash] = input.chars ();
  }
  return input.chars (); // nothing found
}

void Config::ShowCustomValues () {
  ctrl.Msg ("Current values for custom config items:");

  for (const auto &[key, val] : custom_) {
    ctrl.Msg ("  %s = %s", key, val);
  }
}

uint32_t Config::HashLangString (ystl::StringRef str) {
  auto test = [] (const char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
  };

  auto hash = 0x811c9dc5u;
  auto count = size_t (0);

  for (const auto &ch : str) {
    if (!test (ch)) {
      continue;
    }
    hash = ystl::detail::fnv1a32_step (hash, ch);
    ++count;
  }
  return count > 0 ? hash : 0;
}

ystl::String Config::RestoreBlankLines (ystl::StringRef original, ystl::StringRef translated) {
  auto next_line = [] (ystl::StringRef text, size_t &pos) -> ystl::StringRef {
    const auto end = text.find ('\n', pos);
    const auto stop = end == ystl::StringRef::InvalidIndex ? text.size () : end;
    const ystl::StringRef line { text.chars () + pos, stop - pos };

    pos = stop + 1;
    return line;
  };

  auto count_lines = [&] (ystl::StringRef text) {
    size_t count = 0;

    for (size_t pos = 0; pos < text.size ();) {
        if (!next_line (text, pos).empty ()) {
            ++count;
        }
    }
    return count;
};

  // the line counts must match, otherwise the translation has its own layout
  if (count_lines (original) != count_lines (translated)) {
    return ystl::String { translated };
  }
  ystl::String result {};
  size_t orig_pos = 0, tr_pos = 0;
  bool first = true;

  while (orig_pos <= original.size ()) {
    if (!first) {
      result += '\n';
    }
    first = false;

    if (!next_line (original, orig_pos).empty ()) {
      auto line = next_line (translated, tr_pos);

      while (line.empty () && tr_pos < translated.size ()) {
        line = next_line (translated, tr_pos);
      }
      result += line;
    }
  }
  return result;
}

ystl::String Config::MakeTranslateLabel (ystl::StringRef original, uint32_t hash) {
  ystl::String label {};

  for (const auto &word : original.split (" ")) {
    ystl::String clean {};
    auto uppercase = true;

    for (const auto &ch : word) {
      if (ch < '0' || (ch > '9' && ch < 'A') || (ch > 'Z' && ch < 'a') || ch > 'z') {
        continue;
      }
      if (uppercase && ch >= 'a' && ch <= 'z') {
        clean += static_cast<char> (ch - 'a' + 'A');
      }
      else {
        clean += ch;
      }
      uppercase = false;
    }
    if (clean.empty ()) {
      continue;
    }
    label += clean;

    if (label.size () >= 24) {
      break;
    }
  }
  if (label.empty ()) {
    label.assignf ("Entry%08x", hash);
  }
  return label;
}

int Config::WriteMissingTranslations () {
  if (missing_translations_.empty ()) {
    return 0;
  }
  // locate the language file, mirroring openconfig paths
  const auto lang_path = ystl::strings.join_path (bstor.GetRunningPathVfs (), folders.config, folders.lang,
    ystl::strings.format ("%s_%s.%s", cv_language.As<ystl::StringRef> (), "lang", kConfigExtension));

  ystl::String text {};
  ystl::MemFile file {};

  if (file.open (lang_path)) {
    text.assign (file.view ());
    file.close ();
  }
  ystl::ConfParser parser {};

  if (!text.empty () && !parser.parse (text)) {
    ystl::logger.error ("lang.%s: %s", kConfigExtension, parser.error ().chars ());
    return -1;
  }
  auto doc = parser.take_document ();

  // flat layout: entries live at the document root; legacy files keep appending inside Lang block
  auto *lang = doc.find ("Lang");

  if (!lang) {
    lang = &doc;
  }
  auto count = 0;

  for (const auto &[hash, original] : missing_translations_) {
    auto *entry = &lang->add_block (MakeTranslateLabel (original, hash));

    // original acts as the translation until the file gets translated and reloaded
    auto *source = &entry->add_raw_block ("Original");

    for (const auto &line : original.split ("\n")) {
      if (!line.empty ()) {
        source->add_item (line);
      }
    }
    auto *translated = &entry->add_raw_block ("Translated");

    for (const auto &line : original.split ("\n")) {
      if (!line.empty ()) {
        translated->add_item (line);
      }
    }
    ++count;
  }

  // brand-new file has no header yet; writer drops root comments, so attach them to the first entry
  if (text.empty () && !doc.children ().empty ()) {
    // major.minor like in the shipped config headers, but never below the version the bot accepts
    const auto parts = product.version.split (".");
    const auto major = !parts.empty () ? parts[0].as<int> () : 0;
    const auto minor = parts.size () > 1 ? parts[1].as<int> () : 0;

    ystl::String version = ystl::strings.format ("%d.%d", major, minor);

    if (major < kMinimalConfigVersionMajor || (major == kMinimalConfigVersionMajor && minor < kMinimalConfigVersionMinor)) {
      version.assignf ("%d.%d", kMinimalConfigVersionMajor, kMinimalConfigVersionMinor);
    }
    auto *first = doc.children ()[0];

    first->add_comment (ystl::strings.format ("@package: %s", product.name.chars ()));
    first->add_comment (ystl::strings.format ("@version: %s", version.chars ()));
    first->add_comment (ystl::strings.format ("@author: %s", product.author.chars ()));
  }
  const auto serialized = ystl::ConfWriter::write (doc);

  // keep a backup of the previous file before overwriting
  if (!text.empty ()) {
    ystl::File backup {};

    if (backup.open (ystl::strings.format ("%s.bak", lang_path.chars ()), "wb")) {
      backup.write (text.chars (), text.size (), 1);
      backup.close ();
    }
  }
  ystl::File output {};

  if (!output.open (lang_path, "wb")) {
    ystl::logger.error ("Couldn't write language configuration file.");
    return -1;
  }
  output.write (serialized.chars (), serialized.size (), 1);
  output.close ();

  // originals act as translations until the file gets translated and reloaded
  for (const auto &[hash, original] : missing_translations_) {
    language_[hash] = original;
  }
  missing_translations_.clear ();

  return count;
}

bool Config::OpenConfig (
  ystl::StringRef file_name, ystl::StringRef error_if_not_exists, ystl::MemFile *out_file, bool language_dependant /*= false*/) {
  if (*out_file) {
    out_file->close ();
  }

  // save config dir
  auto config_dir = ystl::strings.join_path (bstor.GetRunningPathVfs (), folders.config);

  if (language_dependant) {
    if (file_name.starts_with ("lang") && cv_language.As<ystl::StringRef> () == "en") {
      return false;
    }
    auto lang_config = ystl::strings.join_path (
      config_dir, folders.lang, ystl::strings.format ("%s_%s.%s", cv_language.As<ystl::StringRef> (), file_name, kConfigExtension));

    // check is file is exists for this language
    if (!out_file->open (lang_config)) {
      out_file->open (ystl::strings.join_path (config_dir, folders.lang, ystl::strings.format ("en_%s.%s", file_name, kConfigExtension)));
    }
  }
  else {
    out_file->open (ystl::strings.join_path (config_dir, ystl::strings.format ("%s.%s", file_name, kConfigExtension)));
  }

  if (!*out_file) {
    ystl::logger.error (error_if_not_exists.chars ());
    return false;
  }
  return true;
}

} // namespace bot
