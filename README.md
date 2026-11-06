## YaPB for Day of Defeat

A fork of [YaPB](https://github.com/yapb/yapb): computer controlled players (bots) for Day of Defeat 1.3, played with the restored server library of the game on Xash3D FWGS (or on the goldsrc server). The bots take the control points and the objects of the maps, hold the places of the annotation of the map (snipers, machine guns, launchers), answer the voice commands of the players, throw the grenades, lie down on the bipod, change the class after the deaths in a row and so on. The code of Counter-Strike (the economy, the bomb, the hostages, the radio, the buy menus, the weapon table of the game) is cut out.

The allies are the `Team::CT` side of the bot code and the axis are `Team::Terrorist`; the graph file format is the one of YaPB.

## ☉ Layout

* `src/` and `inc/`: the bot. The files `dod*.cpp` are the code of the game (the points and the objects, the class choice, the spots of the annotation, the voice orders and callouts, the nests of the machine guns, the values of the spots).
* `cfg/addons/yapb/conf/`: the config files (`yapb.cfg` cvars, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg` sound templates and sentences, `lang/` translations and the chat file `en_chat_dod.cfg`).
* `tests/`: the test host with a fake engine and a fake server library, see [tests/README.md](tests/README.md).

## ☉ License
YaPB descends from POD-Bot by Count Floyd, whose 2003 source release grants "you're free to use it and abuse it like you want" - no license attached. We can't license other people's work under our own, so the code is released into the public domain under the [Unlicense](UNLICENSE).
