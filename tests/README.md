# YaPB test host

Fake engine executable + fake game library. Tests only, native gcc/clang/msvc,
x64. No std::* in harness code (ystl only).

## Layout

- `host/fake_engine.{h,cpp}` — fake GoldSource engine: `enginefuncs_t` +
  `globalvars_t`, edict pool, string table, cvars, scriptable traces,
  `Initialise()` resets everything (foolsgoldsource-inspired).
- `host/fake_game/fake_game.cpp` — the fake server library (`fake_game.so` /
  `fake_game.dll`, the name of the target is historical): staged as
  `gamedir/dod/dlls/dod_<platform>`, the file the bot loads as the server
  library of day of defeat. It is a baseline `gamefuncs_t` that yapb
  intercepts via `GetEntityAPI`; it logs every call, observable through
  `host/fake_game_api.h` via the platform loader.
- `host/host_main.cpp` — ystl framework runner (`--list-tests`, filter).
- `host/test_host.h` — shared helpers: `FakeGameApi` resolution,
  `HOST_REQUIRE`, entry-point declarations, `testhost::PumpBots`,
  `testhost::FindBot`, `testhost::GameCalls`, `InstallEngineTables`,
  `testhost::SetTeam` (the team of a client is `pev->team`: 1 allies,
  2 axis, 3 spectators; the allies are `Team::Allies` of the bot, the axis
  `Team::Axis`).
- `host/scenarios/` — one file per covered production file, one or more
  `TEST_CASE("area/name")` in it. The prefixes: `unit/<prod>_<word>` for
  the files of the bot (`engine`, `game`, `graph`, `analyze`, `navigate`,
  `planner`, `tasks`, `behavior`, `combat`, `vision`, `manager`, `message`,
  `config`, `control`, `chatlib`, `sounds`, `support`, `practice`,
  `vistable`, `dod_*` for the day of defeat code, ...), `boot/`,
  `forward/`, `scenario/` for the full lifecycle smoke tests. The list of
  the cases is `yapb_testhost --list-tests`.

## Configure / build / run

### Windows x64 (native MSVC/clang-cl)

```sh
cmake --preset windows-tests
cmake --build --preset windows-tests --target yapb_testhost
ctest --test-dir build/windows-tests --output-on-failure
```

### Linux x64 (native gcc/clang)

```sh
cmake --preset linux-tests
cmake --build --preset linux-tests --target yapb_testhost
ctest --test-dir build/linux-tests --output-on-failure
```

The preset pins `64BIT=ON`, `BUILD_TESTS=ON`, `WITH_TLS=OFF`, `LTO=OFF`,
`STATIC_LINKENT=ON`, `CMAKE_BUILD_TYPE=Debug`. Run it from a developer prompt
where `cl`/`clang-cl` and Ninja are on `PATH`.

### Linux (from WSL, run from the repo root)

```sh
cmake -S . -B build-host \
  -G Ninja -D64BIT=ON -DWITH_TLS=OFF -DLTO=OFF -DSTATIC_LINKENT=ON \
  -DBUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++

cmake --build build-host --target yapb_testhost
cd build-host && ctest --output-on-failure
```

With AddressSanitizer add `-DSANITIZE=address` (both gcc and clang;
the prod shared lib link under clang+ASan is a known upstream gap —
build only the `yapb_testhost` target there).

Flags rationale:

- `64BIT=ON` — the harness assumes the 64-bit `string_t` layout.
- `WITH_TLS=OFF` — no vendored mbedtls weight for tests.
- `STATIC_LINKENT=ON` — `EntityLinkHook::initialize()` becomes a no-op,
  so no process-wide `dlsym` detour fights the harness (and ASan).
  First-class build option, test builds only.
- `YB_SINGLE_THREADED=1` (set by ctest) — disables the bot thread pool.

## How a scenario works

```cpp
testhost::FakeEngine engine;
engine.initialise (YAPB_TEST_GAMEDIR "/dod"); // "<gamedir>/<mod>"

GiveFnptrsToDll (&engine.funcs (), &engine.globals ()); // postload + game binary load
GetEntityAPI (&table, 140);                             // install bot hooks
table.pfnServerActivate (engine.edictList (), engine.edictCount (), 16);

for (int i = 0; i < 100; ++i) {
   engine.advanceTime (0.01f);
   table.pfnStartFrame ();
}
```

- The harness runs with CWD at a per-case scratch dir under the staged
  gamedir (ctest sets `WORKING_DIRECTORY`), like a real server: the install
  root layout stays intact while fixtures and saves never leak across cases.
- `fake_game.so` is staged automatically after build into
  `<build>/tests/host/gamedir/dod/dlls/`.
- ystl `REQUIRE` only records failures, it never aborts: hard
  prerequisites must return early (`BOOT_REQUIRE` in test_boot.cpp).
- One scenario per process (separate ctest entries with filters later):
  bot singletons have no reset, so scenarios must not share a process.

## Adding a scenario

1. New file in `host/scenarios/` (one file per covered prod file,
   one or more `TEST_CASE("area/name")` per file).
2. That is it: sources are globbed (`CONFIGURE_DEPENDS`) and ctest entries
    are generated from the binary's own registry
    (the `discover_yapb_tests` target runs `--list-tests` via
    `tests/cmake/DiscoverTests.cmake`). Every case runs in its own process with its own `gamedir/work/<id>` directory.
3. Drive via `FakeEngine` (trace hooks, cvars, `spawnClient`), assert via
   public bot API + `engine.calls()/heardSounds()/messages()` + FakeGame log.

Run one case with the name printed by `--list-tests`:

```sh
yapb_testhost                                         # all cases, one process each
yapb_testhost --filter=unit/engine_game
yapb_testhost --color=always                           # force ANSI colors
yapb_testhost --quiet                                  # failures + summary only
yapb_testhost --reporter=junit --output=results.xml    # CI reporter (single filter)
```

The bot singletons cannot be reset, so the host runs one case per process:
with no/loose filter it re-execs itself per case (like ctest), and a single
`--filter=` runs in-process.

Each case runs in its own scratch dir (`gamedir/work/<case>`, game dll
mirrored), so `ctest -j` is safe: fixtures and saves never cross cases.

## Conventions

- File header names every case: `unit/<prod>_<suffix>` (one `TEST_CASE`
  per prod area; `boot/`, `forward/`, `tier0/`, `gamedll/`, `scenario/`
  prefixes for the non-unit ones).
- Shared harness helpers live in `host/test_host.h` (`FakeGameApi`
  resolution, `HOST_REQUIRE`, entry-point declarations,
  `installEngineTables`, `testhost::pumpBots`, `testhost::findBot`,
  `testhost::csCalls`): no per-file copies.
- Per-file helpers use short names inside `namespace {`:
  `boot<X>` (full server prefix + file fixtures), `build<X>Graph`,
  plus whatever the cases need (`createHuman`, `runCmd`, ...).
- Full boots all assert `gamedll.entered () != 0` after `GiveFnptrsToDll`;
  tables-only boots use `installEngineTables` instead.
- Private prod access goes through one `Bot<X>Hook` struct per file,
  friended in prod headers as `// test-only accessor (defined in
  tests/, no production code)`; hook methods with no callers get
  deleted, not kept "for later".
- `HOST_REQUIRE` evaluates once (actions must never run twice);
  plain `CHECK` for the rest. Containers/strings stay bare (`Array`,
  `String`, `SmallArray`); `ystl::` qualification only where bare
  names don't resolve (`UniquePtr`, `Lambda`, `abs`).
- 3-space indent, ≤145 columns, no tabs, no trailing whitespace,
  `// ...` section comments inside long cases.
