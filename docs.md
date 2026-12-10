<a id="english"></a>
**English** | [Русский](#russian)

# YaPB for Day of Defeat

The branch `dod` of this repository is a fork of [YaPB](https://github.com/yapb/yapb) for **Day of Defeat 1.3** instead of Counter-Strike. It is made for the restored server library of the game ([ReGameDLL_DOD](https://github.com/whamemer/ReGameDLL_DOD)) on [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) and also loads on the goldsrc server with the original library. This page describes the mechanics of the fork; the [readme](README.md) of the original stays as it is and belongs to the original project.

> **Status.** The bots play every official map of the game. The graphs and the objectives are still being tuned map by map.

## Install
The bot wraps the server library of the game, Metamod is not needed:
1. Put `yapb.dll` (or `yapb.so`) into `dod/addons/yapb/bin/`.
2. Put the folder `cfg/addons/yapb/conf` of this repository into `dod/addons/yapb/`.
3. Set `gamedll` (`gamedll_linux`) of `dod/liblist.gam` to `addons/yapb/bin/yapb.dll` (`yapb.so`). The server library of the game stays in `dod/dlls/`.
4. Start the server: the bots come in by themselves (`yb_quota 14` by default, seven a side), or are added with `yb add_all` / `yb add_axi` for one side.

## The game
* Day of Defeat is the only game of the fork; the code of Counter-Strike (the economy, the bomb, the hostages, the vip, the radio, the game modes and so on) is cut out.
* The teams are the allies and the axis, numbered as in the game (`1` allies, `2` axis).
* **Classes.** A bot takes the role its team lacks (rifle, assault, machine gun, sniper, launcher) within the limits of the server and changes it after several deaths in a row. A team with a target to break keeps a quarter of its players (two at least) as launchers.
* **Rounds.** The start and the end of a round and the respawn waves come from the messages of the game (`RoundState`, `TimerStatus`).

## The weapons and the movement
* **Weapons.** The bipod of the machine guns (on the ground and on the sandbags, the reload on the bipod only), the scope of the sniper rifles, the launchers fired from the shoulder only and not in deep water, the grenades thrown by the arc of the server, the melee weapons. A key the client of the game does not pass (a shot in a jump or a sprint) is not sent by the bots either.
* **Machine gunner.** Sets the gun on the sandbags with the view a player has there, only when there is somebody to shoot at, and not near the own spawn without a fight.
* **Stamina.** The sprint spends the stamina of the server, the rest gives it back; the bots sprint on the long ways when nobody is around.
* **Quiet walk.** Under 81 units a second (the steps are heard from that speed), only for a bot with no task on the map that hears an enemy close.
* **Ladders.** The bot faces the ladder, looks steeply along its way (the game climbs by the keys and the view) and keeps to its middle. It does not get on a ladder somebody is on. A player on the ladder in its way who does not go its way (or one at the foot under the bot coming down) is passed at the side of the ladder, when there is room for it. With its head against a ceiling it moves to a free column of the ladder and pushes off once. Hanging below the lip at the top of a shaft it ducks in the air (the feet come up 18 units) and goes over. Still on the ladder by the node it goes to (within 20 units), it has reached it. The foot of a ladder the way ends at is reached on the floor by it, up to 24 units off (the node is in the plane of the ladder by the wall, the body of the bot is 16 units off the wall). A node aside and up to 72 units lower is walked to off the ladder when the step has a floor under it; over a shaft the bot climbs down first. A node aside and up to 16 units higher is climbed to its height first, the walk off below it runs into the lip of the hole. A ladder over a block with a sloped top (a ramp too steep to walk) has the slope for its face: the bot faces its high end.
* **Getting unstuck.** A turning door that swings into the bot: the bot steps away from the hinge. Held off the ground: it backs off sideways. On a face too steep to stand: it goes down the face. Under a low ceiling with a slope ahead: it goes along the foot of the slope. Standing on its way for 8 seconds: it plans the way again from the nearest node it walks to.
* **Out of the solid.** A bot that has meant to walk and stood still for 3 seconds is moved out of a place the game holds it in: with the body in the solid (a brush model whose clip hull of a crouching player is solid where the one of a standing player is free, rubble that comes on the players) to the nearest free place, a ducked one stood up 18 units higher first, then up to 64 units up and 32 aside; ducked off the ground in a crevice where it cannot stand up, it is stood up 18 units higher; standing off the ground with no speed on faces too steep to stand on, it is moved toward its way within 32 units aside and 18 up. The report counts these (`Out of the solid:`).
* **Last resort.** A bot that has meant to walk for 45 seconds and moved less than 48 units is wedged in the map and gives up its life, as a player would (a carrier does not). The report lists these places (`Last resort:`), the graph is mended there by hand.
* **Fights.** Riflemen and assault close in on a far enemy from cover to cover. A live grenade at the feet is run away from and the friends near are warned.
* **Props.** The dense client props of the map (`env_model` without a targetname, drawn only by the clients) hide a player from the bots: the box of the model comes from its file. Thin props (trees, wires, grass) are seen through. The report counts them (`Props:`).

## The objectives
* **Points.** The bots go into the capture area (or touch the flag) with as many players as the area needs and send the rest to other points. The owner of a point comes from the messages of the server (`InitObj`, `SetObj`), so a flag that looks the same for both sides (one model, or a model with no bodies) is known too. The touch keys are read as the server reads them.
* **Stages.** A point or an area with a `master` is out of play while the master is off; the state is read from the wall toggle the map switches with its `env_state`.
* **Gates.** The walls the game removes later (a blown wall, a door opened by a capture) are known: the graph runs through them, the bots plan no way through a wall that stands. A door of one side (the key `TeamDoors` of the map: the game opens it for that team only) is shut for the other side: its bots plan no way through it.
* **Objects.** The charges and the documents are fetched, carried to the area of their group and planted.
  * Two bots fetch for one area; the other bots of the ordinary classes go to that area as the escort. An area that is the side's own by default (where the documents are brought) gets no escort.
  * The carrier keeps to its area, passes the enemies and fights only the near ones. Up to two bots near him go with him, a second ahead.
  * An object of the enemy (the documents) is fetched by one bot, and up to three quarters of the team storm its place with him.
  * An object no point of the side takes now is dropped (`dropobject`); a dropped own object is brought back by the touch.
  * A point taken with an object stops being a goal when it is taken; only an area that is the side's own by default stays a goal while objects are left to bring.
  * The carrier is a guess (the nearest player when the object disappeared): a carrier that stands in its area long after the capture time with no change carries nothing and goes to fetch again.
  * A breakable blown by a carried charge, lying in the area of a point and giving no point itself, is the gate of the area: the carriers go to the nodes by it outside the area and blow it first, then the area is taken. A point taken by standing gets the group of the charge only while its gate stands.
* **Breakables.** A target that gives a point when broken is shot by the launchers of the side that gets the point, from the places that see it; a launcher far from the target passes the enemies like a carrier. A target blown by a charge is the area of the carrier. A target named for a charge no object of the map carries is a target of the launchers. The breakables of one target in one place count as one.

## The roles and the tactics
* **Defence** (from Sturmbot). A bot at a flag of its side holds a guard spot of the annotation within 1024 units; with nothing to take the bots hold the guard spots in front of the foremost point, one bot to a spot, and one bot holds the area itself. Riflemen and assault within 2000 units of an own point an enemy stands in run into its area (as many as the enemies inside, and two more). A hurt bot falls back to a guard spot the enemy does not see.
* **Spots.** Snipers, machine gunners and launchers hold the places of the annotation (`conf/ann/<map>.ann`) and learn which of them are worth holding by the kills and the deaths there. A machine gunner takes a spot only near a fight.
* **Seeing.** An enemy is noticed by a meter that fills faster for a near, moving or shooting one, slower for a crouched, prone, covered or shaded one; after it the reaction time is 0.15 s.
* **Nests.** The enemy machine gun nests are remembered by the side; the bots near a new nest look for a way round.
* **Ways round.** From the spawn the bots spread over up to four ways to the point: the shortest one and up to three ways round it, each through another corridor. A bot takes the way the fewest teammates going to that point are on. Only a bot with an errand at the point (the launcher, the fetcher, the carrier) goes straight. "From the spawn" is within 600 units of a spawn point of the side. Each bot also has its own taste for the ways (`yb_dod_route_spread`). The report counts the decisions (`Ways round:`).
* **Cover.** At a point only a rocket takes, up to half the team of the ordinary classes (two at least) goes with the launchers to the point a launcher of the side is going to shoot at, while a launcher lives. The report shows them with the goal `cover`.
* **Waves.** A bot going to a point of the enemy stops once a life 800 to 1500 units from it and waits up to 12 seconds for two teammates going there to come within 500 units; a fight, an errand or an object cancels the wait. The report counts the waits (`Waves:`).
* **Voice.** The voice commands of the players are orders for the bots (follow, hold, backup, fall back), and the bots call out what they see.

## The difficulty
The difficulty (`yb_difficulty`, `0` noob .. `4` expert, `2` by default) sets the aim as in the original (the reaction time, the head shots, the recoil pause, the lag behind a fast target) and also:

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

The levels between go evenly. The objectives do not depend on the difficulty.

## The clan match
* After `mp_clan_readyrestart` one bot of a team with no human says the ready signal of the server (`mp_clan_ready_signal`).
* A server with no human in the warmup of the clan match (`mp_clan_match 1`) asks for the ready signal itself after 10 seconds.

## The graph
* The file format is the one of YaPB. The graphs are made by the analysis of the map: `yb graph analyze` for the current map, `yb graph batch all [force]` (or a list of maps) for many maps, with `yb_debug` above zero only.
* **The analysis:**
  * seeds the nodes from the annotation of the map;
  * checks every link with the movement of a standing player: a link that is neither walked nor jumped is taken out, a jumped one gets the mark of a jump, one walked crouching marks its nodes to duck (they keep the height of a standing player, and a ducked bot over such a node has reached it);
  * gives the foot and the top of a ladder nodes of their own and takes out a link from a ladder to a node behind its wall;
  * puts back only the links that are the only way between parts of the graph, replacing them with walkable ones where it can;
  * repairs the pieces the bots cannot get into or out of and erases the small pits with no way out;
  * marks no camp nodes, the places to hold come from the annotation.
* The urls of the graph database of the original project are empty by default (that database holds the graphs of Counter-Strike).
* The graphs (`data/graph/<map>.graph`) and the annotations (`conf/ann/<map>.ann`) of the official maps are not kept here: they come with the extras pack of [dod13-client](https://github.com/whamemer/dod13-client). Without them the bots make the graph by the analysis when the map starts.

## Cvars and commands
* **New cvars:** `yb_dod_route_spread` (the taste of the bots for the ways), `yb_dod_report_interval` (the report of the map every so many seconds), `yb_graph_analyze_flood` (`0` makes the graph of the places of the annotation only), `yb_voice_commands` (the voice of the game).
* **Removed cvars:** `yb_autokill_delay`, `yb_first_human_restart`, `yb_random_knife_attacks` (with `yb vote`), `yb_fun_mode` (with `yb fun`), `yb_user_follow_percent` (a bot follows a player only on his voice order). `yb_tkpunish` does not vote, `yb_tkpunish 2` still slays the team killer.
* **Changed:** `yb_walking_allowed` keeps the walk under 81 units a second; `yb_object_pickup_radius` is the radius of the buttons, the only objects the bots pick up.
* **Debug commands** (with `yb_debug` above zero only, else they are unknown and not listed): `yb dodreport` (the state of the map and of the bots), `yb dodbot [name]` (one bot), `yb dodspots` (the spots of the annotation), `yb dodpoints` (the points with their owners and nodes).

## Layout
* `src/` and `inc/`: the bot. The files `dod*.cpp` are the code of the game (the points and the objects, the classes, the spots, the voice, the nests).
* `cfg/addons/yapb/conf/`: the config files (`yapb.cfg`, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg`, `lang/` and the chat file `en_chat_dod.cfg`).
* `tests/`: the test host that boots as Day of Defeat with a fake engine and a fake server library, see [tests/README.md](tests/README.md).

---

<a id="russian"></a>
[English](#english) | **Русский**

# YaPB для Day of Defeat

Ветка `dod` этого репозитория — форк [YaPB](https://github.com/yapb/yapb) для **Day of Defeat 1.3** вместо Counter-Strike. Он сделан для восстановленной серверной библиотеки игры ([ReGameDLL_DOD](https://github.com/whamemer/ReGameDLL_DOD)) на [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) и загружается также на сервере goldsrc с оригинальной библиотекой. Здесь описаны механики форка; [readme](README.md) оригинала оставлен как есть и относится к оригинальному проекту.

> **Состояние.** Боты играют на всех официальных картах игры. Графы и выполнение целей ещё доводятся по картам.

## Установка
Бот оборачивает серверную библиотеку игры, Metamod не нужен:
1. Положите `yapb.dll` (или `yapb.so`) в `dod/addons/yapb/bin/`.
2. Положите папку `cfg/addons/yapb/conf` из репозитория в `dod/addons/yapb/`.
3. В `dod/liblist.gam` укажите в `gamedll` (`gamedll_linux`) путь `addons/yapb/bin/yapb.dll` (`yapb.so`). Серверная библиотека игры остаётся в `dod/dlls/`.
4. Запустите сервер: боты заходят сами (по умолчанию `yb_quota 14`, по семь на сторону) или добавляются `yb add_all` / `yb add_axi` для одной стороны.

## Игра
* Единственная игра форка — Day of Defeat; код Counter-Strike (экономика, бомба, заложники, vip, радио, игровые режимы и прочее) вырезан.
* Команды — союзники и ось, с номерами как в игре (`1` союзники, `2` ось).
* **Классы.** Бот берёт роль, которой не хватает команде (стрелок, штурмовик, пулемётчик, снайпер, гранатомётчик), в пределах лимитов сервера и меняет её после нескольких смертей подряд. Команда, которой нужно разрушить цель, держит гранатомётчиками четверть игроков (минимум двоих).
* **Раунды.** Начало и конец раунда и волны возрождения берутся из сообщений игры (`RoundState`, `TimerStatus`).

## Оружие и движение
* **Оружие.** Сошки пулемётов (на земле и на мешках, перезарядка только на сошках), прицел снайперских винтовок, гранатомёты только с плеча и не в глубокой воде, гранаты по дуге сервера, холодное оружие. Клавиши, которые клиент игры не передаёт (выстрел в прыжке или в спринте), боты тоже не посылают.
* **Пулемётчик.** Ставит пулемёт на мешки с тем обзором, что есть там у игрока, только когда есть в кого стрелять, и не у своего респауна без боя.
* **Выносливость.** Спринт тратит выносливость сервера, отдых её возвращает; боты бегут спринтом на длинных путях, когда рядом никого нет.
* **Тихий шаг.** Медленнее 81 юнита в секунду (с этой скорости слышны шаги), только у бота без задачи на карте, который слышит врага рядом.
* **Лестницы.** Бот встаёт к лестнице лицом, смотрит круто по ходу пути (игра поднимает по клавишам и взгляду) и держится её середины. На занятую лестницу не лезет. Игрока на лестнице на своём пути, который движется не туда же (или стоящего у подножия под спускающимся ботом), обходит сбоку лестницы, если там есть место. Упёршись головой в потолок, смещается к свободной колонне лестницы и один раз отталкивается. Повиснув под краем у верха шахты, приседает в воздухе (ноги поднимаются на 18 юнитов) и переваливает через край. Стоя на лестнице у узла, к которому идёт (ближе 20 юнитов), считает его достигнутым. Подножие лестницы в конце пути достигнуто и с пола рядом, до 24 юнитов (узел стоит в плоскости лестницы у стены, а тело бота в 16 юнитах от стены). К узлу в стороне и не ниже чем на 72 юнита сходит с лестницы, если под шагом есть пол; над шахтой сначала спускается. К узлу в стороне и выше не более чем на 16 юнитов бот сначала поднимается до его высоты: шаг ниже упирается в край проёма. У лестницы поверх блока со скошенным верхом (пандус, слишком крутой для ходьбы) гранью считается склон: бот смотрит на его высокий конец.
* **Выход из застреваний.** Поворотная дверь открывается на бота: бот отходит от петель. Зажат над землёй: пятится вбок. На склоне, где не устоять: уходит вниз по склону. Под низким потолком со склоном впереди: идёт вдоль подножия склона. Стоит на пути 8 секунд: строит путь заново от ближайшего узла, до которого доходит.
* **Выход из твёрдого.** Бот, который хочет идти и 3 секунды стоит на месте, выводится из места, где его держит игра. Если тело в твёрдом (оболочка присевшего у браш-модели твёрдая там, где у стоящего свободна; обломки, упавшие на игроков), он ставится в ближайшее свободное место: присевший сначала встаёт на 18 юнитов выше, затем поиск идёт до 64 юнитов вверх и 32 в стороны. Присевший в воздухе в щели, где нельзя встать, встаёт на 18 юнитов выше. Стоящий в воздухе без скорости на слишком крутых гранях сдвигается в сторону своего пути, до 32 юнитов вбок и 18 вверх. Отчёт считает такие случаи (`Out of the solid:`).
* **Последнее средство.** Бот, который 45 секунд хочет идти и сдвинулся меньше чем на 48 юнитов, застрял в карте и погибает сам, как сделал бы игрок (носитель так не делает). Отчёт перечисляет эти места (`Last resort:`), там граф правят вручную.
* **Бой.** Стрелки и штурмовики сближаются с дальним врагом от укрытия к укрытию. От живой гранаты под ногами бот убегает и предупреждает товарищей рядом.
* **Пропы.** Плотные клиентские пропы карты (`env_model` без targetname, их рисуют только клиенты) прячут игрока от ботов: рамка модели берётся из её файла. Сквозь тонкие (деревья, проволока, трава) видно. Отчёт их считает (`Props:`).

## Цели карт
* **Точки.** Боты заходят в зону захвата (или касаются флага) в том количестве, какое нужно зоне, остальных отправляют на другие точки. Владелец точки берётся из сообщений сервера (`InitObj`, `SetObj`), поэтому известен и у флага, который выглядит одинаково для обеих сторон (одна модель или модель без вариантов окраски). Ключи касания читаются так же, как их читает сервер.
* **Этапы.** Точка или зона с `master` не в игре, пока условие выключено; состояние читается со стены-переключателя, которую карта переключает вместе со своим `env_state`.
* **Ворота.** Стены, которые игра убирает позже (взорванная стена, дверь, открытая захватом), известны: граф идёт сквозь них, а путь через стоящую стену боты не строят. Дверь одной стороны (ключ карты `TeamDoors`: игра открывает её только этой команде) закрыта для другой стороны: её боты путь через неё не строят.
* **Объекты.** Заряды и документы боты берут, несут в зону своей группы и закладывают.
  * За объектами для одной зоны идут двое; остальные боты обычных классов идут в эту зону сопровождением. К зоне, которая изначально принадлежит стороне (куда сдают документы), сопровождение не идёт.
  * Носитель держится своей зоны, проходит мимо врагов и дерётся только с ближними. До двух ботов рядом идут с ним, на секунду пути впереди.
  * За объектом врага (документами) идёт один бот, и до трёх четвертей команды штурмуют вместе с ним место объекта.
  * Объект, который сейчас не принимает ни одна точка стороны, бот бросает (`dropobject`); упавший свой объект возвращают касанием.
  * Точка, которую берут с объектом, после взятия перестаёт быть целью; целью остаётся, пока есть что сдавать, только зона, изначально принадлежащая стороне.
  * Носитель определяется догадкой (ближайший игрок в момент, когда объект пропал): носитель, который стоит в своей зоне намного дольше времени захвата, а ничего не меняется, ничего не несёт и снова идёт за объектом.
  * Разрушаемая зарядом цель в зоне точки, которая сама точку не даёт, — ворота зоны: носители идут к узлам у неё вне зоны и сначала взрывают её, затем зону берут. Точка, которую берут стоянием, получает группу заряда, только пока ворота стоят.
* **Разрушаемые цели.** Цель, которая при разрушении отдаёт точку, расстреливают гранатомётчики стороны, которой достаётся точка, с мест, откуда она видна; гранатомётчик далеко от цели идёт мимо врагов, как носитель. Цель под заряд — это зона носителя. Цель под заряд, которого на карте никто не носит, достаётся гранатомётам. Разрушаемые части одной цели в одном месте считаются одной целью.

## Роли и тактика
* **Оборона** (из Sturmbot). Бот на флаге своей стороны держит место охраны из разметки в пределах 1024 юнитов; когда брать нечего, боты держат места охраны перед передней точкой, по одному на место, и один бот держит саму зону. Стрелки и штурмовики в пределах 2000 юнитов от своей точки, в зоне которой враг, бегут в зону (столько, сколько врагов внутри, и ещё двое). Раненый бот отходит на место охраны, которое не видит враг.
* **Места.** Снайперы, пулемётчики и гранатомётчики держат места разметки (`conf/ann/<карта>.ann`) и учатся по убийствам и смертям там, какие стоит держать. Пулемётчик занимает место только рядом с боем.
* **Обнаружение.** Врага бот замечает по шкале, которая заполняется быстрее для близкого, бегущего или стреляющего и медленнее для пригнувшегося, лежащего, прикрытого или стоящего в тени; после неё время реакции 0,15 с.
* **Гнёзда.** Гнёзда вражеских пулемётов запоминает вся сторона; боты рядом с новым гнездом ищут обход.
* **Обходы.** От респауна боты расходятся по четырём путям к точке: кратчайшему и до трёх обходов, каждый своим коридором. Бот берёт путь, на котором меньше товарищей, идущих к той же точке. Прямо идёт только бот с поручением на точке (гранатомётчик, тот, кто идёт за объектом, носитель). «От респауна» — в 600 юнитах от точки возрождения своей стороны. Кроме того, у каждого бота свой вкус к путям (`yb_dod_route_spread`). Отчёт считает решения (`Ways round:`).
* **Прикрытие.** На точке, которую берёт только ракета, до половины команды из обычных классов (минимум двое) идёт с гранатомётчиками к точке, по которой идёт стрелять гранатомётчик своей стороны, пока он жив. В отчёте у них цель `cover`.
* **Волны.** Бот, идущий на точку врага, раз за жизнь останавливается в 800–1500 юнитах от неё и ждёт до 12 секунд, пока в 500 юнитах не окажутся двое товарищей, идущих туда же; бой, поручение или объект ожидание отменяют. Отчёт считает ожидания (`Waves:`).
* **Голос.** Голосовые команды игроков — приказы для ботов (за мной, держать, прикрыть, отступить), боты сами сообщают, что видят.

## Сложность
Сложность (`yb_difficulty`, от `0` noob до `4` expert, по умолчанию `2`) задаёт прицел, как в оригинале (время реакции, выстрелы в голову, пауза на отдачу, отставание от быстрой цели), и ещё:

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

Промежуточные уровни идут ровно. Цели карты от сложности не зависят.

## Клан-матч
* После `mp_clan_readyrestart` один бот команды без людей говорит сигнал готовности сервера (`mp_clan_ready_signal`).
* Сервер без людей в разминке клан-матча (`mp_clan_match 1`) через 10 секунд сам запрашивает готовность.

## Граф
* Формат файла — как у YaPB. Графы делает анализ карты: `yb graph analyze` для текущей карты, `yb graph batch all [force]` (или список карт) для многих карт, только при `yb_debug` больше нуля.
* **Анализ:**
  * берёт начальные узлы из разметки карты;
  * проверяет каждую связь движением стоящего игрока: связь, которую нельзя ни пройти, ни перепрыгнуть, убирается, перепрыгиваемая получает метку прыжка, проходимая пригнувшись помечает узлы приседанием (они остаются на высоте стоящего игрока, и присевший бот над таким узлом считается дошедшим);
  * ставит низу и верху лестницы свои узлы и убирает связь с лестницы на узел за её стеной;
  * возвращает только связи, которые служат единственным путём между частями графа, заменяя их проходимыми, где может;
  * чинит куски, в которые ботам не войти или из которых не выйти, и удаляет маленькие ямы без выхода;
  * узлы стоянок не ставит, места, где держаться, берутся из разметки.
* Адреса базы графов оригинального проекта по умолчанию пусты (в той базе графы Counter-Strike).
* Графы (`data/graph/<карта>.graph`) и разметка (`conf/ann/<карта>.ann`) официальных карт здесь не хранятся: они поставляются с extras-паком [dod13-client](https://github.com/whamemer/dod13-client). Без них боты строят граф анализом при запуске карты.

## Квары и команды
* **Новые квары:** `yb_dod_route_spread` (вкус ботов к путям), `yb_dod_report_interval` (отчёт карты каждые столько секунд), `yb_graph_analyze_flood` (`0` строит граф только по местам разметки), `yb_voice_commands` (голос игры).
* **Удалённые квары:** `yb_autokill_delay`, `yb_first_human_restart`, `yb_random_knife_attacks` (с `yb vote`), `yb_fun_mode` (с `yb fun`), `yb_user_follow_percent` (бот идёт за игроком только по его голосовому приказу). `yb_tkpunish` не голосует, `yb_tkpunish 2` по-прежнему убивает тимкиллера.
* **Изменённые:** `yb_walking_allowed` держит шаг ниже 81 юнита в секунду; `yb_object_pickup_radius` — радиус кнопок, единственного, что боты подбирают.
* **Debug-команды** (только при `yb_debug` больше нуля, иначе они неизвестны и не показываются в списке): `yb dodreport` (состояние карты и ботов), `yb dodbot [имя]` (один бот), `yb dodspots` (места разметки), `yb dodpoints` (точки с владельцами и узлами).

## Структура
* `src/` и `inc/`: бот. Файлы `dod*.cpp` — код игры (точки и объекты, классы, места, голос, гнёзда).
* `cfg/addons/yapb/conf/`: конфиги (`yapb.cfg`, `difficulty.cfg`, `names.cfg`, `avatars.cfg`, `custom.cfg`, `gamedef.cfg`, `lang/` и файл чата `en_chat_dod.cfg`).
* `tests/`: тестовый хост, который загружается как Day of Defeat с поддельными движком и серверной библиотекой, см. [tests/README.md](tests/README.md).
