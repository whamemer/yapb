## YaPB for Day of Defeat

The branch `dod` of this repository is a fork of [YaPB](https://github.com/yapb/yapb) that plays Day of Defeat 1.3 instead of Counter-Strike. It is made for the restored server library of the game on Xash3D FWGS and also loads on the goldsrc server. The readme of the original project follows this section unchanged; what it says about Counter-Strike, the documentation site and the graph database belongs to the original project, not to the fork.

### What is changed

* **The game.** Day of Defeat is the only game of the fork. The code of Counter-Strike is cut out: the economy and the buy menus, the bomb, the hostages, the vip, the radio and the chatter, the game modes (csdm, zombie and so on), the weapon table, the network messages and the skins.
* **The sides.** The teams are the allies and the axis, numbered the way the game numbers them in the commands (`1` allies, `2` axis). The class is chosen by the role the team lacks and is changed after the deaths in a row.
* **The weapons.** The weapons of the game with their rules: the bipod of the machine guns (on the ground and on the sandbags), the scope of the sniper rifles, the launchers that fire only from the shoulder, the hand and the stick grenades, the knife and the spade, the stamina and the sprint, the prone.
* **The objectives.** The bots take the control points and the capture areas, carry and plant the objects of the map, break the targets that have to be destroyed, guard the points they own and escort the carrier.
* **The roles.** Snipers, machine gunners and launchers hold the places of the annotation of the map and learn which of them are worth holding; the nests of the enemy machine guns are remembered and walked around.
* **The orders.** The voice commands of the players are orders for the bots, the bots call out what they see, and answer the ready signal of the clan match.
* **The round.** The start and the end of the round come from the messages of the game (`RoundState`, `TimerStatus`), there are no round time cvars.
* **The graph.** The file format is the one of YaPB. The graphs are made by the analysis of the map (`yb graph analyze`, `yb graph batch` for many maps in a row). The download and the upload urls of the graph database of the original project are empty by default, as that database holds the graphs of Counter-Strike maps.
* **The commands.** `yb dodreport`, `yb dodbot`, `yb dodspots` and `yb dodpoints` print the state of the bots, of the spots and of the points of the map.
* **The tests.** The test host boots as Day of Defeat with a fake server library, see [tests/README.md](tests/README.md).

### Layout

* `src/` and `inc/`: the bot. The files `dod*.cpp` are the code of the game (the points and the objects, the class choice, the spots of the annotation, the voice orders and callouts, the nests of the machine guns, the values of the spots).
* `cfg/addons/yapb/conf/`: the config files (`yapb.cfg` cvars, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg` sound templates and sentences, `lang/` translations and the chat file `en_chat_dod.cfg`).
* `tests/`: the test host with a fake engine and a fake server library.

### Install

The bot wraps the server library of the game, Metamod is not needed: put `yapb.dll` (or `yapb.so`) into `dod/addons/yapb/bin/`, the folder `conf` next to it into `dod/addons/yapb/`, and set `gamedll` (`gamedll_linux`) of `dod/liblist.gam` to `addons/yapb/bin/yapb.dll`. The server library of the game stays in `dod/dlls/`.

---

## YaPB
[![Latest YaPB](https://img.shields.io/github/v/release/yapb/yapb)](https://github.com/yapb/yapb/releases/latest) [![Latest YaPB](https://github.com/yapb/yapb/workflows/build/badge.svg)](https://github.com/yapb/yapb/actions) [![YaPB License](https://img.shields.io/github/license/yapb/yapb)](https://github.com/yapb/yapb/blob/master/UNLICENSE) [![Downloads](https://img.shields.io/github/downloads/yapb/yapb/total)](https://github.com/yapb/yapb/releases/latest)

## ☉ About
It's a computer controlled players (bots) for the Counter-Strike b6.5 - 1.6 and Counter-Strike: Condition Zero. Bots allows you to play that games without connecting any game server or even without internet.

## ☉ Documentation
* English: https://yapb.github.io/docs/en/
* Russian: https://yapb.github.io/docs/ru/

## ☉ Waypoints
All requests/bugs regarding bots navigation graph (waypoints) are located in this [repository](https://github.com/yapb/graph). if you have  waypoint request, please post an issue there.

## ☉ License
YaPB descends from POD-Bot by Count Floyd, whose 2003 source release grants "you're free to use it and abuse it like you want" - no license attached. We can't license other people's work under our own, so the code is released into the public domain under the [Unlicense](UNLICENSE).
