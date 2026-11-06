//
// YaPB test host: Tier0 pure-logic cases (no engine boot).
//
// SPDX-License-Identifier: Unlicense
//
// Weapon data invariants: initWeapons() is pure data plus optional file
// overlays (absent under the harness CWD), so the resulting tables plus
// the constexpr id names and bitmasks can be checked without a server.
//

#include <yapb.h>

#include <ystl/test.h>
#include "fake_engine.h"
#include "test_host.h"

namespace bot {

} // namespace bot
