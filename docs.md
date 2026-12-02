<a id="english"></a>
**English** | [Русский](#russian)

# YaPB for Day of Defeat

The branch `dod` of this repository is a fork of [YaPB](https://github.com/yapb/yapb) that is used in **Day of Defeat 1.3** instead of Counter-Strike. It is made for the restored server library of the game ([ReGameDLL_DOD](https://github.com/whamemer/ReGameDLL_DOD)) on [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) and also loads on the goldsrc server with the original library. This page tells what the fork does differently from the original project; the [readme](README.md) of the original stays as it is, and what it says about Counter-Strike, the documentation site and the graph database belongs to the original project.

> **Status.** The bots play every official map of the game. The graphs of the maps and the objectives of both sides are still being debugged map by map: on some maps (dod_charlie, dod_jagd, dod_vicenza, dod_zalec) one side does not reach its objectives reliably yet.

## Install
The bot wraps the server library of the game, Metamod is not needed:
1. Put `yapb.dll` (or `yapb.so`) into `dod/addons/yapb/bin/`.
2. Put the folder `cfg/addons/yapb/conf` of this repository into `dod/addons/yapb/`.
3. Set `gamedll` (`gamedll_linux`) of `dod/liblist.gam` to `addons/yapb/bin/yapb.dll` (`yapb.so`). The server library of the game stays in `dod/dlls/`.
4. Start the server and add the bots: `yb_quota 16`, or `yb add_all` / `yb add_axi` for one side.

## What is different
### The game
* Day of Defeat is the only game of the fork. The code of Counter-Strike is cut out: the economy and the buy menus, the bomb, the hostages, the vip, the radio and the chatter, the game modes (csdm, zombie and so on), the weapon table, the network messages, the skins, the mode walls and the double jump.
* The teams are the allies (the americans or the british) and the axis, numbered the way the game numbers them in the commands (`1` allies, `2` axis).
* The class is chosen by the role the team lacks (riflemen, assault, machine gunners, snipers, launchers) within the class limits of the server, and changed after several deaths in a row. A team that has a target to break takes a quarter of its players as launchers, two at least, and a bot takes a launcher for sure while the team has fewer.
* The start and the end of a round come from the messages of the game (`RoundState`, `TimerStatus`); the respawn comes in waves, as in the game. There are no round time cvars.

### The weapons and the movement
* The weapons of the game with their rules: the bipod of the machine guns (on the ground and on the sandbags), the scope of the sniper rifles, the launchers that fire only from the shoulder and not in the water above the waist (another gun is taken there), the hand and the stick grenades thrown by the arc of the server, the knife, the spade and the bayonet, the reload of the machine guns on the bipod only.
* The stamina of the server (the sprint spends it, the rest gives it back) and the sprint on the long ways when nobody is around, kept through a short stop at a prop, a step or a turn; the prone, the jump limits of the game. The keys the client of the game does not pass (a shot in a jump or in a sprint, a jump with the weapon on the sandbags) are not sent by the bots either.
* The quiet walk (under the 81 units a second the steps are heard from) only for a bot that is not busy with the map and hears an enemy close by, decided once in a few seconds; the walk of Counter-Strike on the places where the team took damage is gone, the front of a map is loud all the time.
* A machine gunner sets the gun on the sandbags with the view limited the way a player sees it, only with somebody to shoot at (an enemy in the view of the sandbags, a recent shot or a fight of the team near), and does not deploy near the own spawn when there is no fight.
* On a ladder the bot faces it square, looks steeply up or down by the end of its way (the game climbs by the keys and the view, a shallow view down holds the player still) and keeps to the middle of it; the foot of a ladder counts as reached on the ladder only, and a node across the ladder (behind the wall it hangs on) is gone round past its end. Inside a ladder thick enough to stand in (over the steep ramp of dod_saints) the bot walks the way it walks the ground. A bot does not get on a ladder while a player is on it (it waited only for a bot at the same node, the next one climbed under the feet of the one at the top and three stood in a column on dod_charlie), does not duck on it, and when its head is against the ceiling on the way up (the hole over the ladder of dod_charlie is narrower than the ladder and off its middle) it moves along the ladder to the free column next to it and pushes off the ladder once with the jump key: a move on a ladder has no way off its face, the player that grabs it again hangs at its edge, not at the wall.
* A turning door that swings into the bot on its way pushes it nowhere: the bot steps away from the hinge for half a second, the door opens and the bot goes on. A bot held off the ground (between the brushes of a pile of rubble) backs off sideways, the side changing every probe; on a face too steep to stand on it goes down the face. A bot under a low ceiling that has a slope ahead (the gap between them is too low to climb, the crouched way by the sandbags of dod_flash) goes along the foot of the slope. A bot that stands on its way for eight seconds (knocked off it into a pocket the graph does not go into, it went straight at its node behind the wall) makes its way again from the nearest node it walks to, and again every six seconds.
* In a fight with a far enemy the riflemen and the assault close in on him from cover to cover: a node nearer to him that he does not see, a short run with the gun on him, a few seconds there.
* A live grenade at the feet is run away from (the fuse of the game is 5 seconds), and the friends near are warned with the voice of the game.
* The dense client props of the map (an `env_model` with no targetname: the server removes it and only the clients draw it, the traces of the server go through it) hide a player from the bots as they hide him from a player: the bushes, the barrels, the crates, the hay, the rubble, the sandbags, the furniture, the tanks and the cars. The box of the model is taken from its file, turned with the model; the trees, the wires, the lamps, the grass, the hedgehogs, the guns, the planes and the hills are seen through. A bot inside the box (the ring of the sandbags) is seen. The report counts them (`Props:`).

### The objectives
* **Control points and capture areas.** The bots go into the area (or touch the flag where the point has no area), with as many players as the area needs, and push the others to the other points. The owner of a point is read from the messages of the server (`InitObj`, `SetObj`), so the points that look the same for both owners are known too. The touch keys of a point are read the way the server reads them (`point_can_allies_touch 1` forbids the touch).
* **Objects.** The charges (tnt, satchels) and the documents are fetched, carried to the area of their group and planted; the carrier keeps to the area it chose and holds no place out of it (a bot that goes to an objective or carries one never takes the goal of a bot it is stuck in); on its way the carrier goes on past the enemies and fights only the near ones (within 320 units, or within 900 units of the one that has just hurt it); the carrier is escorted: up to two bots of the ordinary classes within 1800 units go with him, to a node a second ahead of him, until he is at his area (the others hold the area); an object that no point of the side takes now (the tnt of dod_vicenza, for its walls and doors) is dropped (`dropobject`): a bot took it by the touch at the spawn and walked at half the speed, a launcher with it shot no breakable; a dropped object of the own side is brought back by the touch. One bot fetches an object of the enemy, and up to three quarters of the team (the bots of the ordinary classes with nothing else to take) storm its place with him, the rest defends (the documents of dod_jagd: the fetcher went alone into the base of the axis and was killed there every time); the one who touches it first carries it, the others escort him. When the fetcher is dead, the object is carried or lies somewhere else, the stormers choose their goals again at once, and an object of the enemy nobody goes for is taken up by the nearest bot of an ordinary class.
* **Breakables.** A target that gives a point when it breaks (a tank, a radar, a jeep) is shot by the launchers of the side that gets the point, from the places that see it (on the way, farther than 1200 units from the target, a launcher goes on past the enemies the way a carrier does; a launcher on the shoulder is lowered before another gun is taken, the server does not put it away); a target blown by a charge is the area of the carrier; a point taken both ways (dod_glider) is taken by hand when there is no launcher. A target named for a charge that no object of the map carries (the tanks of dod_zalec) is a target of the launchers, and the breakables of one target that lie in one place count as one.
* **Stages.** A point or a capture area with a master (`master`) is out of play while the master is off: the tanks and the church of dod_zalec wait for the fountain. The state is read from the wall toggle the map switches with its `env_state`.
* **Gates.** The walls the game takes away later (the rubble of a blown wall, a door opened by a capture) are known: the graph runs through them, and the bots do not plan a way through them while they stand.

### The roles and the tactics
* The defence is the one of Sturmbot: a bot at a flag of its side goes to a guard spot of the annotation within 1024 units of it unless its aggression sends it on, and with nothing to take the bots hold the guard spots in front of the foremost point (one bot to a spot) and meet the enemy on his way, not on the flags; one rifleman or assault bot holds the area of that point itself. A rifleman or assault bot within 2000 units of a point of its side an enemy stands in the area of runs into the area (as many bots as there are enemies inside, and two more). No other bot is bound to a point. A hurt bot falls back to a guard spot the enemy does not see when one is in reach, and holds it under fire.
* A machine gunner takes a place of the annotation only near a fight and within a short run, covers the points the side can take, and after a quiet spot goes with the team for a minute.
* An enemy is noticed by a meter that fills faster for a near, moving or shooting one and slower for a crouched or prone one, one behind cover or in the shade; the reaction time of the difficulty is cut to 0.15 s then, the meter has taken the time to make the enemy out.
* Snipers, machine gunners and launchers hold the places of the annotation of the map (`conf/ann/<map>.ann`, made from the facts in the waypoints of Sturmbot) and learn which of them are worth holding (the kills and the deaths at the spot).
* The nests of the enemy machine guns are remembered by the whole side; the bots near a new nest look for a way round it.
* The bots from the spawn spread over up to four ways to the point: the shortest one and up to three ways round it, each another corridor than the ways before it (one way round at most before, and the team went by one or two corridors); a bot takes the way the fewest teammates going to the point are on. Only the bot with the errand of a point with a breakable or an object (the launcher, the fetcher, the carrier) goes straight; before, the whole team of such a point did. Every bot has its own taste for the ways of the map too (`yb_dod_route_spread`). The report counts the decisions (`Ways round:`). A bot is "from the spawn" within 600 units of any spawn point of its side (the spawns of dod_zalec move forward, the middle of them all was far from every one and nobody went round there).
* The launchers have a cover: on a point only a rocket takes, up to half the team (two at least) of the ordinary classes goes with the launchers of the side to the place they shoot from while a launcher of the side lives, and does not shoot the breakable itself; before, the other classes had nothing to take there, held the front, and one or two launchers attacked alone (both teams of dod_vicenza stood at their own points). The cover goes only to a point a launcher of the side is on its way to shoot at (on dod_zalec five covers went to the tanks nobody shot at). The report shows these bots with the goal `cover`.
* The attack goes in a wave: a bot on its way to a point of the enemy stops once in a life 800 to 1500 units from it and waits up to 12 seconds for two teammates going to the same point to come within 500 units (the allies of dod_zalec came to the fountain from a far spawn one by one and died one by one); a fight, an errand at the point or a carried object cancels the wait. The report counts the waits (`Waves:`).
* The last resort: a bot that has meant to walk for 45 seconds and moved no farther than 48 units is wedged in the map and gives up its life, as a player would (the foot of the rubble of the allies and the truck of the axis on dod_vicenza held bots for up to three minutes); a carrier does not. The report lists these places (`Last resort:`), the graphs are mended by hand there.
* The voice commands of the players are orders for the bots (follow, hold, backup, fall back), and the bots call out what they see.

### The difficulty
The difficulty (`yb_difficulty`, `0` noob .. `4` expert) sets the aim as in the original (the reaction time, the share of the head shots, the pause for the recoil, the lag of the aim behind a fast target) and also the tactics of the game:

| | noob (0) | expert (4) |
|---|---|---|
| a grenade at a machine gunner on the bipod | 55% of the chances | 87% |
| a grenade at another enemy | 15% | 39% |
| the miss of a grenade | up to 120 units | at the feet |
| a grenade at the own feet is noticed | up to 1.6 s late | at once |
| the shortest way from the spawn keeps one more bot | yes | no |
| a way round a new nest | 40% of the bots | all |
| the pause between the rockets | up to 0.8 s longer | none added |
| the choice of a spot of a role | often a worse one | the best one |

The levels between go evenly. The objectives (the capture, the charges, the documents, the launchers at the targets) do not depend on the difficulty, so the bots of every level play the mode.

### The clan match
* After `mp_clan_readyrestart` the bots of a team with no human in it say the ready signal of the server (`mp_clan_ready_signal`), one bot a team; a team with a human is left to him.
* A server with no human that goes to the warmup of the clan match (`mp_clan_match 1`, at the start of the server too) asks for the ready signal itself after 10 seconds, so the match of the bots starts on its own.

### The graph
* The file format is the one of YaPB. The graphs are made by the analysis of the map: `yb graph analyze` for the current map, `yb graph batch all [force]` (or a list of maps) for many maps in a row.
* The analysis seeds its nodes from the annotation of the map, checks every link with the movement of a standing player (a link that is neither walked nor jumped is taken out, a link that is jumped and not walked takes the mark of a jump, a link walked crouching marks its nodes to duck; the foot and the top of a ladder are checked like the floor in front of the ladder, and a link from a ladder to a node behind the wall it hangs on is taken out for good; a ladder node never takes the mark to duck, and the foot and the top of a ladder get nodes of their own unless a ladder node is already there: a plain node by the top of the short ladder out of the well of dod_forest took its place, the ladder had no way up and its foot was erased as a pit), puts back only the links that are the only way between parts of the graph and replaces them with walkable links where it finds them, repairs the pieces the bots could not get into or out of, and erases the small pits the bots get into and have no way out of. It marks no camp nodes (the step `camps` of `yb_graph_analyze_on_finish` is gone): the places to hold come from the annotation.
* A bot hanging at the top of a ladder in a shaft (the ladder ends below the lip, the node of the exit is over it) ducks in the air: its feet come up 18 units and it goes over the lip.
* The download and the upload urls of the graph database of the original project are empty by default: that database holds the graphs of Counter-Strike maps.
* The graphs (`data/graph/<map>.graph`) and the annotations of the official maps (`conf/ann/<map>.ann`) are not kept in this repository: they will come with the extras pack of [dod13-client](https://github.com/whamemer/dod13-client). Without them the bots make the graph of a map by the analysis when the map starts.

## Cvars and commands
* **New cvars:** `yb_dod_route_spread` (the taste of the bots for the ways of the map), `yb_dod_report_interval` (the report of the map every so many seconds, for the test matches), `yb_graph_analyze_flood` (`0` makes the graph of the places of the annotation only), `yb_voice_commands` (the voice of the game).
* **Removed cvars**, the rules of Counter-Strike rounds: `yb_autokill_delay`, `yb_first_human_restart`, `yb_random_knife_attacks`, with the command `yb vote`; `yb_fun_mode` with the command `yb fun` (the fun modes of PODBot); `yb_user_follow_percent` (a bot follows a player only on his voice order, the leaders of the teams are gone with it). `yb_tkpunish` does not vote (the game has no vote of a player by his number), `yb_tkpunish 2` still slays the team killer.
* **Changed:** `yb_walking_allowed` keeps the walk under 81 units a second, the speed from which the steps of the game are heard; `yb_object_pickup_radius` is the radius of the buttons, the only objects the bots pick up.
* **Debug commands:** `yb dodreport` (the state of the map and of the bots, the stands and the turns on the way), `yb dodbot [name]` (one bot), `yb dodspots` (the spots of the annotation), `yb dodpoints` (the points with their owners and nodes).

## Layout
* `src/` and `inc/`: the bot. The files `dod*.cpp` are the code of the game (the points and the objects, the class choice, the spots of the annotation, the voice orders and the callouts, the nests of the machine guns, the values of the spots).
* `cfg/addons/yapb/conf/`: the config files (`yapb.cfg` cvars, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg` sound templates and sentences, `lang/` translations and the chat file `en_chat_dod.cfg`).
* `tests/`: the test host that boots as Day of Defeat with a fake engine and a fake server library, see [tests/README.md](tests/README.md).

---

<a id="russian"></a>
[English](#english) | **Русский**

# YaPB для Day of Defeat

Ветка `dod` этого репозитория — форк [YaPB](https://github.com/yapb/yapb), который используется в **Day of Defeat 1.3** вместо Counter-Strike. Он сделан для восстановленной серверной библиотеки игры ([ReGameDLL_DOD](https://github.com/whamemer/ReGameDLL_DOD)) на [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) и загружается также на сервере goldsrc с оригинальной библиотекой. Здесь описано, чем форк отличается от оригинала; [readme](README.md) оригинального проекта оставлен как есть, и то, что там сказано про Counter-Strike, сайт документации и базу графов, относится к оригиналу.

> **Состояние.** Боты играют на всех официальных картах игры. Графы карт и выполнение целей обеими сторонами ещё отлаживаются по картам: на некоторых (dod_charlie, dod_jagd, dod_vicenza, dod_zalec) одна из сторон пока выполняет свои цели ненадёжно.

## Установка
Бот оборачивает серверную библиотеку игры, Metamod не нужен:
1. Положите `yapb.dll` (или `yapb.so`) в `dod/addons/yapb/bin/`.
2. Положите папку `cfg/addons/yapb/conf` из репозитория в `dod/addons/yapb/`.
3. В `dod/liblist.gam` укажите в `gamedll` (`gamedll_linux`) путь `addons/yapb/bin/yapb.dll` (`yapb.so`). Серверная библиотека игры остаётся в `dod/dlls/`.
4. Запустите сервер и добавьте ботов: `yb_quota 16`, или `yb add_all` / `yb add_axi` для одной стороны.

## Отличия
### Игра
* Единственная игра форка — Day of Defeat. Код Counter-Strike вырезан: экономика и меню покупки, бомба, заложники, vip, радио и chatter, игровые режимы (csdm, zombie и прочие), таблица оружия, сетевые сообщения, скины, стены режимов и двойной прыжок.
* Команды — союзники (американцы или британцы) и ось, с номерами, как в командах игры (`1` союзники, `2` ось).
* Класс выбирается по роли, которой не хватает команде (стрелки, штурмовики, пулемётчики, снайперы, гранатомётчики), в пределах лимитов сервера, и меняется после нескольких смертей подряд. Команда, которой нужно разрушить цель, берёт гранатомётчиками четверть игроков, но не меньше двух, и пока их меньше, бот берёт гранатомёт наверняка.
* Начало и конец раунда берутся из сообщений игры (`RoundState`, `TimerStatus`); возрождение идёт волнами, как в игре. Кваров времени раунда нет.

### Оружие и движение
* Оружие игры с её правилами: сошки пулемётов (на земле и на мешках), прицел снайперских винтовок, гранатомёты, стреляющие только с плеча и не в воде выше пояса (там бот берёт другое оружие), ручные гранаты и колотушки, брошенные по дуге сервера, нож, лопата и штык, перезарядка пулемётов только на сошках.
* Выносливость сервера (спринт её тратит, отдых возвращает) и спринт на длинных путях, когда рядом никого нет, который не обрывается на короткой заминке у предмета, ступеньки или поворота; положение лёжа, ограничения прыжка игры. Клавиши, которые клиент игры не передаёт (выстрел в прыжке или в спринте, прыжок с оружием на мешках), боты тоже не посылают.
* Тихий шаг (медленнее 81 юнита в секунду, с которых слышны шаги) только у бота, не занятого целями карты, когда он слышит врага рядом, и решается раз в несколько секунд; шаг Counter-Strike на местах, где команда получала урон, убран: фронт карты шумит всё время.
* Пулемётчик ставит пулемёт на мешки с обзором, ограниченным так, как его видит игрок, только когда есть в кого стрелять (враг в обзоре мешков, недавний выстрел или бой команды рядом), и не разворачивается у своего респауна, когда боя нет.
* На лестнице бот встаёт к ней лицом, смотрит круто вверх или вниз по ходу пути (игра поднимает по клавишам и взгляду, пологий взгляд вниз держит игрока на месте) и держится её середины; низ лестницы засчитывается только на самой лестнице, а узел по ту сторону лестницы (за стеной, на которой она висит) бот обходит мимо её края. Внутри лестницы, толщины которой хватает, чтобы в ней стоять (над крутым скатом на dod_saints), бот идёт так же, как по земле. Бот не лезет на лестницу, пока на ней есть игрок (раньше он ждал только бота на том же узле, следующий забирался под ноги верхнему, и на dod_charlie трое стояли столбиком), не приседает на ней, а когда на пути вверх упирается головой в потолок (лаз над лестницей dod_charlie уже лестницы и сдвинут от её середины), смещается вдоль лестницы к свободной колонне рядом и один раз отталкивается от лестницы прыжком: на лестнице от её грани не отойти, а игрок, схватившийся за неё снова, висит у её края, а не у стены.
* Поворотная дверь, которая открывается на бота, его не сдвигает: бот на полсекунды отходит от петель, дверь открывается, и бот идёт дальше. Бот, зажатый над землёй (между брашами завала), пятится вбок, меняя сторону каждую пробу; на склоне, на котором не устоять, он уходит вниз по склону. Бот под низким потолком, перед которым склон (между ними не пролезть, низкий проход у мешков dod_flash), идёт вдоль подножия склона. Бот, который восемь секунд стоит на пути (его сбило с пути в карман, куда граф не заходит, и он шёл напрямую к узлу за стеной), заново строит путь от ближайшего узла, до которого доходит, и повторяет это каждые шесть секунд.
* В бою с дальним врагом стрелки и штурмовики сближаются с ним от укрытия к укрытию: узел ближе к врагу, которого он не видит, короткая перебежка с оружием на него, несколько секунд там.
* От живой гранаты под ногами бот убегает (фитиль в игре 5 секунд) и предупреждает товарищей рядом голосом игры.
* Плотные клиентские пропы карты (`env_model` без targetname: сервер их удаляет, рисуют только клиенты, трассы сервера проходят сквозь них) прячут игрока от ботов так же, как от игрока: кусты, бочки, ящики, сено, завалы, мешки с песком, мебель, танки и машины. Рамка модели берётся из её файла и поворачивается вместе с моделью; сквозь деревья, проволоку, лампы, траву, ежи, пушки, самолёты и холмы видно. Бот внутри рамки (в кольце мешков) виден. Отчёт их считает (`Props:`).

### Цели карт
* **Контрольные точки и зоны захвата.** Боты заходят в зону (или касаются флага, если у точки нет зоны) в том количестве, какое требует зона, остальных отправляют на другие точки. Владелец точки читается из сообщений сервера (`InitObj`, `SetObj`), поэтому известен и у точек, которые выглядят одинаково для обоих владельцев. Ключи касания читаются так же, как их читает сервер (`point_can_allies_touch 1` запрещает касание).
* **Объекты.** Заряды (тротил, сумки) и документы боты берут, несут в зону своей группы и закладывают; носильщик держится выбранной зоны и не встаёт держать место вне её (бот, идущий к цели карты или несущий объект, не берёт цель бота, в которого упёрся); по пути носильщик идёт мимо врагов и дерётся только с ближними (ближе 320 юнитов, или ближе 900 юнитов с тем, кто его только что ранил); носильщика сопровождают: до двух ботов обычных классов в пределах 1800 юнитов идут с ним, к узлу на секунду пути впереди него, пока он не дойдёт до своей зоны (остальные держат зону); объект, который сейчас не принимает ни одна точка стороны (тротил dod_vicenza, он для стен и дверей), бот бросает (`dropobject`): он подбирал его касанием у респауна и шёл вдвое медленнее, а гранатомётчик с ним не стрелял по разрушаемым целям; упавший объект своей стороны возвращают касанием. За объектом врага идёт один бот, и вместе с ним место объекта штурмуют до трёх четвертей команды (боты обычных классов, которым больше нечего брать), остальные обороняются (документы dod_jagd: посыльный один шёл на базу оси и каждый раз там погибал); кто первым коснётся объекта, тот его и несёт, остальные сопровождают. Если посыльный погиб, объект уже несут или он лежит в другом месте, штурмующие сразу выбирают цель заново, а за объектом врага, за которым никто не идёт, отправляется ближайший бот обычного класса.
* **Разрушаемые цели.** Цель, которая отдаёт точку при разрушении (танк, радар, джип), расстреливают гранатомётчики той стороны, которой достаётся точка, с мест, откуда она видна (по дороге, дальше 1200 юнитов от цели, гранатомётчик идёт мимо врагов, как носильщик; вскинутый гранатомёт бот опускает, прежде чем взять другое оружие, сервер его не убирает); цель под заряд — это зона носильщика; точку, которую можно взять обоими способами (dod_glider), берут руками, когда гранатомётчика нет. Цель под заряд, которого на карте никто не носит (танки dod_zalec), достаётся гранатомётам, а разрушаемые части одной цели, лежащие в одном месте, считаются одной целью.
* **Этапы.** Точка или зона захвата с условием (`master`) не в игре, пока условие выключено: танки и церковь dod_zalec ждут взятия фонтана. Состояние читается со стены-переключателя, которую карта переключает вместе со своим `env_state`.
* **Ворота.** Стены, которые игра убирает позже (завал взорванной стены, дверь, открытая захватом), известны: граф идёт сквозь них, а путь через стоящую стену боты не строят.

### Роли и тактика
* Оборона взята у Sturmbot: бот на флаге своей стороны идёт на место охраны из разметки в пределах 1024 юнитов от него, если его не гонит вперёд агрессия, а когда брать нечего, боты занимают места охраны перед передней точкой (по одному боту на место) и встречают врага на подходе, а не на флагах; один стрелок или штурмовик держит саму зону этой точки. Стрелок или штурмовик в пределах 2000 юнитов от точки своей стороны, в зоне которой стоит враг, бежит в эту зону (столько ботов, сколько врагов внутри, и ещё двое). Других ботов к точке не привязывают. Раненый бот отходит на место охраны, которое не видит враг, если оно рядом, и держит его под огнём.
* Пулемётчик занимает место из разметки только рядом с боем и в короткой пробежке, прикрывает точки, которые сторона может взять, а после тихого места минуту ходит с командой.
* Врага бот замечает по шкале, которая заполняется быстрее для близкого, бегущего или стреляющего и медленнее для пригнувшегося или лежащего, прикрытого или стоящего в тени; время реакции сложности после этого урезано до 0,15 с, на распознавание врага уже ушло время шкалы.
* Снайперы, пулемётчики и гранатомётчики занимают места из разметки карты (`conf/ann/<карта>.ann`, сделанной по данным вейпоинтов Sturmbot) и учатся, какие из них стоит держать (убийства и смерти на месте).
* Гнёзда вражеских пулемётов запоминает вся сторона; боты рядом с новым гнездом ищут обход.
* Боты от респауна расходятся по четырём путям к точке: кратчайшему и до трёх обходов, каждый своим коридором, не тем, что у путей до него (раньше обход был максимум один, и команда шла одним-двумя коридорами); бот берёт путь, на котором меньше товарищей, идущих к той же точке. Прямо идёт только бот с поручением на точке с разрушаемой целью или предметом (гранатомётчик, тот, кто идёт за предметом, и тот, кто несёт); раньше так шла вся команда такой точки. Кроме того, у каждого бота свой вкус к путям карты (`yb_dod_route_spread`). Отчёт считает решения (`Ways round:`). Бот считается вышедшим со спауна в 600 юнитах от любой точки спауна своей стороны (спауны dod_zalec сдвигаются вперёд, середина всех спаунов была далеко от каждого, и там в обход не ходил никто).
* У гранатомётчиков есть прикрытие: на точку, которую берёт только ракета, до половины команды (минимум двое) из обычных классов идёт с гранатомётчиками своей стороны к месту, откуда они стреляют, пока жив хоть один гранатомётчик, и само по цели не стреляет; раньше другим классам там нечего было брать, они держали фронт, и атаковали один-два гранатомётчика (обе команды dod_vicenza стояли у своих точек). Прикрытие идёт только к точке, по которой сейчас идёт стрелять гранатомётчик своей стороны (на dod_zalec пятеро шли к танкам, по которым никто не стрелял). В отчёте у таких ботов цель `cover`.
* Атака идёт волной: бот, идущий на чужую точку, один раз за жизнь останавливается в 800–1500 юнитах от неё и ждёт до 12 секунд, пока в 500 юнитах не окажутся двое товарищей, идущих туда же (союзники dod_zalec шли к фонтану с дальнего спауна по одному и гибли по одному); бой, поручение на точке или несомый предмет ожидание отменяют. Отчёт считает ожидания (`Waves:`).
* Последнее средство: бот, который 45 секунд хочет идти и не сдвинулся дальше 48 юнитов, застрял в карте и погибает сам, как сделал бы игрок (подножие завала союзников и грузовик оси на dod_vicenza: боты стояли там до трёх минут); несущий предмет так не делает. Отчёт перечисляет эти места (`Last resort:`), по ним правят графы вручную.
* Голосовые команды игроков — приказы для ботов (за мной, держать, прикрыть, отступить), боты сами сообщают, что видят.

### Сложность
Сложность (`yb_difficulty`, от `0` noob до `4` expert) задаёт прицел, как в оригинале (время реакции, долю выстрелов в голову, паузу на отдачу, отставание прицела от быстрой цели), и ещё тактику игры:

| | noob (0) | expert (4) |
|---|---|---|
| граната в пулемётчика на сошках | 55% случаев | 87% |
| граната в другого врага | 15% | 39% |
| промах гранаты | до 120 юнитов | под ноги |
| граната под своими ногами замечена | до 1,6 с позже | сразу |
| кратчайший путь от респауна берёт на одного бота больше | да | нет |
| обход нового гнезда | 40% ботов | все |
| пауза между ракетами | до 0,8 с дольше | без добавки |
| выбор места своей роли | часто хуже | лучшее |

Промежуточные уровни идут ровно между ними. Цели карты (захват, заряды, документы, гранатомёты по целям) от сложности не зависят, так что боты любого уровня играют в режим.

### Клан-матч
* После `mp_clan_readyrestart` боты команды без людей говорят сигнал готовности сервера (`mp_clan_ready_signal`), один бот на команду; команду, где есть человек, оставляют ему.
* Сервер без людей, ушедший в разминку клан-матча (`mp_clan_match 1`, в том числе при старте сервера), через 10 секунд сам запрашивает готовность, и матч ботов начинается без админа.

### Граф
* Формат файла — как у YaPB. Графы делает анализ карты: `yb graph analyze` для текущей карты, `yb graph batch all [force]` (или список карт) для многих карт подряд.
* Анализ берёт начальные узлы из разметки карты, проверяет каждую связь движением стоящего игрока (связь, которую нельзя ни пройти, ни перепрыгнуть, убирается; связь, которую нельзя пройти, но можно перепрыгнуть, получает метку прыжка; связь, проходимая только пригнувшись, помечает узлы приседанием; низ и верх лестницы проверяются как пол перед лестницей, а связь с лестницы на узел за стеной, на которой она висит, убирается насовсем; узел лестницы метку приседания не получает, а низ и верх лестницы получают свои узлы, если рядом нет узла лестницы: обычный узел у верха короткой лестницы из колодца dod_forest занимал его место, у лестницы не было пути наверх, и её низ удалялся как яма), возвращает только связи, которые служат единственным путём между частями графа, и заменяет их проходимыми, где находит, куски графа, в которые ботам не войти или из которых не выйти, чинит, а маленькие ямы, куда боты попадают и откуда нет выхода, удаляет. Узлы стоянок (Camp) анализ не ставит (шага `camps` в `yb_graph_analyze_on_finish` больше нет): места, где держаться, берутся из разметки.
* Бот, который повис у верхнего края лестницы в шахте (лестница кончается ниже края, а узел выхода над ним), приседает в воздухе: ноги поднимаются на 18 единиц, и он переваливает через край.
* Адреса скачивания и загрузки базы графов оригинального проекта по умолчанию пусты: в той базе графы карт Counter-Strike.
* Графы (`data/graph/<карта>.graph`) и разметка официальных карт (`conf/ann/<карта>.ann`) в этом репозитории не хранятся: они будут поставляться с extras-паком [dod13-client](https://github.com/whamemer/dod13-client). Без них боты строят граф карты анализом при её запуске.

## Квары и команды
* **Новые квары:** `yb_dod_route_spread` (вкус ботов к путям карты), `yb_dod_report_interval` (отчёт карты каждые столько секунд, для тестовых матчей), `yb_graph_analyze_flood` (`0` строит граф только по местам разметки), `yb_voice_commands` (голос игры).
* **Удалённые квары**, правила раундов Counter-Strike: `yb_autokill_delay`, `yb_first_human_restart`, `yb_random_knife_attacks`, вместе с командой `yb vote`; `yb_fun_mode` с командой `yb fun` (развлекательные режимы PODBot); `yb_user_follow_percent` (бот идёт за игроком только по его голосовому приказу, лидеры команд убраны вместе с ним). `yb_tkpunish` не голосует (в игре нет голосования против игрока по номеру), `yb_tkpunish 2` по-прежнему убивает тимкиллера.
* **Изменённые:** `yb_walking_allowed` держит шаг ниже 81 юнита в секунду, скорости, с которой в игре слышны шаги; `yb_object_pickup_radius` — радиус поиска кнопок, единственного, что боты подбирают.
* **Debug-команды:** `yb dodreport` (состояние карты и ботов, остановки и развороты в пути), `yb dodbot [имя]` (один бот), `yb dodspots` (места разметки), `yb dodpoints` (точки с владельцами и узлами).

## Структура
* `src/` и `inc/`: бот. Файлы `dod*.cpp` — код игры (точки и объекты, выбор класса, места разметки, голосовые приказы и доклады, гнёзда пулемётов, ценность мест).
* `cfg/addons/yapb/conf/`: конфиги (`yapb.cfg` квары, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg` шаблоны звуков и фраз, `lang/` переводы и файл чата `en_chat_dod.cfg`).
* `tests/`: тестовый хост, который загружается как Day of Defeat с поддельными движком и серверной библиотекой, см. [tests/README.md](tests/README.md).
