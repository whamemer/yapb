//
// YaPB test host: fake game library observation API.
//
// SPDX-License-Identifier: Unlicense
//
// Implemented by fake_game/fake_game.cpp, consumed by the host through the
// platform loader (yapb loads the fake gamedll with local visibility, so
// plain linking against it is impossible by design).
//

#pragma once

#if defined(__cplusplus)
namespace bot {

extern "C" {
#endif

// number of recorded baseline gamedll calls
int FakeGameCallCount ();

// recorded call description by index: "FuncName detail"
const char *FakeGameCallAt (int index);

// clear the call log
void FakeGameReset ();

// 1 when the gamedll entry points were reached at all
int FakeGameEntered ();

#if defined(__cplusplus)
} // extern "C"
#endif

} // namespace bot
