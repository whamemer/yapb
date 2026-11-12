//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// botname structure definition
namespace bot {

struct Name {
  ystl::String name {};
  int used_by = -1;

public:
  Name () = default;
  Name (ystl::StringRef name, int used_by) : name (name), used_by (used_by) {}
};

// result of reading a config file, with change tracking against the last successfully applied load
enum class ConfigRead : uint8_t {
  Missing, // file not found or rejected, run the fallback path
  Unchanged, // byte-identical to the last applied load, caller may skip re-parsing
  Ready // fresh content in outtext, parse and apply, then markconfigapplied()
};

// content fingerprint of the last successfully applied config load
struct ConfigSnapshot {
  ystl::String name {};
  uint32_t hash {};
  size_t size {};
};

// mostly config stuff, and some stuff dealing with menus
class Config final : public ystl::Singleton<Config> {
public:
  friend struct ConfigHook;

private:
  // fingerprints of applied loads to skip re-parsing unchanged configs
  ystl::Array<ConfigSnapshot> config_snapshots_ {};

  ystl::SmallArray<ystl::Array<ystl::String>> chat_ {};
  ystl::SmallArray<ystl::SmallArray<size_t>> chat_order_ {}; // shuffled index cycle per bank
  ystl::SmallArray<size_t> chat_pos_ {}; // next position in cycle per bank

  ystl::Array<Name> bot_names_ {};

  ystl::Array<ChatKeywords> replies_ {};
  ystl::HashMap<uint32_t, ystl::SmallArray<size_t>> keyword_index_ {}; // keyword hash -> reply indices for fast lookup

  ystl::Array<ystl::String> avatars_ {};

  ystl::HashMap<uint32_t, ystl::String, ystl::Hash<int32_t>> language_ {};
  ystl::HashMap<uint32_t, ystl::String, ystl::Hash<int32_t>> missing_translations_ {}; // untranslated strings, collected at runtime
  ystl::HashMap<Difficulty, DifficultyData> difficulty_ {};
  ystl::HashMap<ystl::String, ystl::String> custom_ {};
  ystl::Array<ystl::String> blocked_client_commands_ {}; // client commands bots must not be forced to run

  // parsed gamedef.cfg document; keeps string storage alive for weapon info and sound templates
  ystl::ConfNode gamedef_ {};


public:
  Config ();
  ~Config () = default;

public:
  // load the configuration files
  void LoadConfigs ();

  // loads main config file
  void LoadMainConfig (bool is_first_load = false);

  // loads bot names
  void LoadNamesConfig ();

  // loads chat config
  void LoadChatConfig ();

  // builds keyword index for fast chat reply lookup
  void BuildKeywordIndex ();

  // loads language config
  void LoadLanguageConfig ();

  // load bots avatars config
  void LoadAvatarsConfig ();

  // load bots difficulty config
  void LoadDifficultyConfig ();

  // loads gamedef.cfg (weapon definitions + sound templates)
  void LoadGameDefConfig ();

  // loads bots map-specific config
  void LoadMapSpecificConfig ();

  // loads custom config
  void LoadCustomConfig ();

  // sets memfile to use engine functions
  void SetupMemoryFiles ();

  // picks random bot name
  Name *PickBotName ();

  // remove bot name from used list
  void ClearUsedName (Bot *bot);

  // set the bot names as used
  void SetBotNameUsed (const int index, ystl::StringRef name);

  // translates bot message into needed language
  const char *Translate (ystl::StringRef input);

  // strings requested for translation, but missing from the language file (see 'yb debug translate')
  const ystl::HashMap<uint32_t, ystl::String, ystl::Hash<int32_t>> &MissingTranslations () const {
    return missing_translations_;
  }

  void ResetMissingTranslations () {
    missing_translations_.clear ();
  }

  // appends missing translations to the language file and counts them
  int WriteMissingTranslations ();

  // display current custom values
  void ShowCustomValues ();

  // opens config helper
  bool OpenConfig (ystl::StringRef file_name, ystl::StringRef error_if_not_exists, ystl::MemFile *out_file, bool language_dependant = false);

private:
  bool IsCommentLine (ystl::StringRef line) const {
    if (line.empty ()) {
      return true;
    }
    return line.substr (0, 1).find_first_of ("#/;") != ystl::String::InvalidIndex;
  };

  // reads whole config file into a text buffer (for the universal parser)
  ConfigRead ReadConfigText (
    ystl::StringRef file_name, ystl::StringRef error_if_not_exists, ystl::String &out_text, bool language_dependant = false);

  // records a successfully applied config load, so the next map can skip re-parsing it
  void MarkConfigApplied (ystl::StringRef file_name, ystl::StringRef text);

  // drops the snapshot (missing file falls back every load, like on first boot)
  void ForgetConfigSnapshot (ystl::StringRef file_name);

  // rejects configs saved by outdated bot versions, before they reach the parser
  bool CheckConfigVersion (ystl::StringRef file_name, ystl::StringRef text);

  // gamedef.cfg name lookups
  static Noise LookupNoiseFlags (ystl::StringRef value);

  // applies gamedef.cfg sound templates onto defaults
  void ApplySoundDefs (const ystl::ConfNode *root);

  // hash the language string, only the letters
  uint32_t HashLangString (ystl::StringRef str);

  // derives a camelcase label from the original text, falling back to the hash
  static ystl::String MakeTranslateLabel (ystl::StringRef original, uint32_t hash);

  // raw blocks have no empty lines, so put them back following the layout of the original text
  static ystl::String RestoreBlankLines (ystl::StringRef original, ystl::StringRef translated);

public:
  // checks whether chat banks contains messages
  bool HasChatBank (Chat chat_type) const {
    return !chat_[chat_type].empty ();
  }

  // pick random phrase from chat bank (shuffled cycle, no repeats until exhausted)
  ystl::StringRef PickRandomFromChatBank (Chat chat_type);

  // game name for the %d chat placeholder
  ystl::StringRef GetGameName () const;

  // get's the replies array
  ystl::Array<ChatKeywords> &GetReplies () {
    return replies_;
  }

  // get's the keyword index for fast lookup
  ystl::HashMap<uint32_t, ystl::SmallArray<size_t>> &GetKeywordIndex () {
    return keyword_index_;
  }

  // get's the difficulty level tweaks
  DifficultyData *GetDifficultyTweaks (Difficulty level) {
    return &difficulty_[level];
  }

  // get's random avatar for player (if any)
  ystl::StringRef GetRandomAvatar () const {
    if (!avatars_.empty ()) {
      return avatars_.random ();
    }
    return "";
  }

  // get custom value
  ystl::StringRef FetchCustom (ystl::StringRef name) {
    // linear scan instead of map lookup, so no string key gets constructed on every call
    for (const auto &[key, val] : custom_) {
      if (name == key) {
        return val;
      }
    }
    ystl::logger.error ("Trying to fetch unknown custom variable: %s", name);

    return "";
  }

  // is the client command blocked for bots (custom.cfg: BlockedClientCommands)
  bool IsClientCommandBlocked (ystl::StringRef command) const {
    for (const auto &blocked : blocked_client_commands_) {
      if (blocked.equals_no_case (command)) {
        return true;
      }
    }
    return false;
  }
};

// expose global
YSTL_EXPOSE_GLOBAL_SINGLETON (Config, conf);

} // namespace bot
