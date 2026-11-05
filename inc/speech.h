//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// the shouts of the team: the voice commands of the game go through the arbiter of the manager (Manager::TryTeamSpeech)
namespace bot {

// how urgent a shout is and what it is about
enum class SpeechPriority : int32_t {
  Social,
  Normal,
  Critical
};

enum class SpeechTopic : int32_t {
  Enemy,
  Sniper,
  Objective,
  Social,
  Count
};

} // namespace bot
