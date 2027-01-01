# How it works

For developers: how the parts work together, and what is known about this head unit. It is car tested up to 0.4 beta ([reports from owners](../../README.md#reports)). For points marked **(open)** there is no detailed report yet, and only a car can answer them. If you
can, please [tell us](../../CONTRIBUTING.md).

## The parts

```
iDrive menu: Car Info                           --> reads values that iDrive itself has
iDrive menu: flap, xDrive, tuning, diesel pages --> two small files in RAM --> nbt-car-control --MOST--> gateway --> control units
iDrive menu: Snow and rain                      --> two small files in RAM --> nbt-snow-rain --> a see-through window on top of iDrive
```

| Part | Source | What it does |
|---|---|---|
| `libNbtCarInfo4.so` | `app/car-info` | Menu entry. Shows iDrive's own values as pictures. Sends nothing |
| `libNbtCarControl4.so` | `app/car-control/nbt_car_control_app.cpp` | Eight menu entries. Shows pages, takes presses, starts the program |
| `nbt-car-control` | `app/car-control/src` | Talks with the control units. Ends 10 s after the last page was left, unless it holds the exhaust flap. With `--who` it only tells the installer which engine and gearbox are in the car, and ends (`who.hpp`) |
| `libNbtSnowRain4.so` | `app/snow-rain/nbt_snow_rain_app.cpp` | Menu entry. Switch and choices; hands over gear, parking view, speed, temperature and wipers as iDrive knows them |
| `nbt-snow-rain` | `app/snow-rain/src` | Draws. Runs only while the switch is on, and ends 3 s after the entry falls silent. Only listens to the car |

## The installer asks the car

After Connect the installer copies `nbt-car-control` to the head unit's RAM (`/dev/shmem/nbt-car-who`), runs it once with `--who`, reads its answer and removes it. So it also works before any app is installed.
The program asks for the type numbers of the engine, gearbox, transfer case and brakes (`22 F150`), each at most twice, and says for each app whether it fits. It does not do that while one of our pages is open
or holds the flap. Everything about it is **(open)**: no car has shown yet that the program reaches the gateway when it is started over SSH.

## Menu entries

- iDrive reads `Plugins/<Name>/<Name>.manifest` when it starts. A new or changed entry needs a restart of the head unit.
- A plug-in can have several apps, each a `<pluginApp>` block with its own entry in its page file: BMW's own `SecurityMenu` has nine. The eight that talk with the car are one plug-in, so that
  there is only one that starts the program and hands over presses **(open)**. The installer leaves an app out by taking its whole block away: without only the `<entryButton>` it was still in the menu, with no icon (seen in a car).
- An app can have exactly one top page, and a page belongs to one app. So each of the eight has a connection test page of its own; all show the same. `applicationType` says in which menu: here `VehicleInformation` **(open)**.
- The app framework is the one of 2015. The slots of its virtual table are compared with the framework's own functions at load. On other software there is then no entry, instead of a wrong call
  inside iDrive.
- iDrive refuses a plug-in whose page file has more than 120000 bytes: `onError 7` in the log, nothing in the menu (seen in a car). The eight apps that talk with the car share one file. `fits` in `make_pages.py`
  stops the build at 118000 for all eight together, so every choice of them fits.
- iDrive draws only about 60 parts on a page and leaves out the rest without a word: part 58 was there in a car, part 62 not. So all that never changes on a page is one picture, and
  `make_control_pages.py` stops at more than 58.
- iDrive scrolls only as far as something can be selected, and a `<label>` cannot be. So a line of text below the last button is a `<button>` that does nothing.
- iDrive takes each `focusEvent` about 11 times until its next start, so there are 40 for each page of Car Info, and 10 for each connection test page.
- The pages are pictures and rows of text, made on the PC. The app only says which picture or text belongs in which place, and only for what has changed.
- A place for a changing picture is an `imageIdModel` with an empty picture at first: it takes a picture by its number (`ImageID`). A `raImageModel` takes only a picture's data. iDrive drops a number there, so up to 0.2.2 beta no value was seen.
- Such a place is made visible and enabled before it gets its first picture, as BMW's own plug-in does.
- A page with a button at the side is moved to the right by iDrive. What is seen of it ends at X = 660 (seen in a car), so these pages are 560 wide.

**Guards.** Files in the entry's own folder:

| File | Means |
|---|---|
| `on` | `NbtCarControl4` only: without it none of the eight entries is there. For Car Info and Snow and rain the file `off` takes it away |
| `loading`, `showing` | The entry is being loaded, or shows a page for the first time |
| `crashed` | One of these two was still there at the next start: iDrive went down with it. No entry until the file is deleted. Installing again does that |
| `proven` | iDrive has lived with a page for 5 seconds |
| `falling`, `trying` | `NbtSnowRain4` only: the switch is on; how often in a row the head unit went down in the first minute of snow. At 3 the switch goes off |
| `test.passed` | The connection test has passed, with which engine unit and which way. A new test deletes it first, so the last test counts |
| `flap.back` | `NbtCarControl4` only: MHD's flap command (1 open, 2 closed) was sent and not taken back yet. The program does that as soon as it reaches the car |

## Values in Car Info

They come from iDrive's own data service. **(open)**: whether engine speed and torque arrive at all and how often, and whether the speed is in km/h in every car.

- Fuel consumption: `driving.averageConsumption` has two averages and their unit (1 l/100 km, 2 and 3 mpg, 4 km/l). iDrive sends 4093 and more for "no value". In two cars they arrive in l/100 km, and in one of them they were compared: the same as in the instrument cluster. **(open)**: the other units.
- `engine.consumption` is a whole number without a unit, and inside iDrive it has the name of an injected volume. In one car it only counted up: at idle 330 to 400 each second, which would be 1.2 to 1.4 l/h if 1 is 1 mm³. It is not shown. The app writes the first 60 changes into its log, with engine speed and road speed beside them **(open)**.

## Values of the engine

- Most engine units are asked for one value at a time, always the one that is the most behind its time: boost and rail pressure come most often, a temperature every few seconds.
- The gearbox is asked itself for its oil (`DA12`) and its converter clutch (`DA22`), if it is one of the five in `knownGearbox`. Without an answer it is asked again after 30 s, as it may be a manual one. Then the oil comes from the engine unit (`46F0`, petrol `4650`), except with the engines that `tellsPetrol` leaves out **(open)**.
- Turbo speed is shown in thousands of rpm.
- Petrol engines: `tellsPetrol` in `units.hpp` says which units tell the values of Turbo, Injection and Battery. All have the same numbers and nearly the same scales (`valueTake` and `valueSize` in `control.cpp`).
  On Turbo the boost valve (`4AAB`) takes the place of the turbo speed. None of it was seen in a car yet **(open)**, above all the sign of the battery's current (`5852`), which is turned around as with diesels. Injection: rail pressure `58EF`, target `5837`, quantity `4522` (cylinder 1; not the first N55), fuel temperature `4AD5`,
  lambda `5889`, target `5816`, correction now `5806` and learned `4A85`. With two banks it is the first one. The pages Turbo and Injection are the same ones: all names on them are one picture, and the app puts the one for petrol engines there **(open)**.
- Older diesels refuse the plain question and want a reading list. With a new list for each value that takes three questions of 70 ms (seen in a car). So the list of a page is made once, value by value, and then read with one question (`group` in `control.cpp`).
  It is made again every minute, after an answer of another length, and when the unit was silent. What the unit refuses is tried again every 30 s. If it does not take several values, the page goes on as before, one by one **(open)**: whether the units in cars take it. The log tells.
- Boost is the pressure before the engine minus the air pressure outside. Without one of the two there is a dash.
- The scale of a value can differ from unit to unit (`valueTake` in `control.cpp`): boost on the older DDE 7, quantity and correction on the DDE 8. **(open)**: whether every scale is right in a car.
- One unit is built into engines with four and with six cylinders. Cylinders 5 and 6 are hidden until one of them has a correction.
- In one car every correction was 0. Then the learned ones (`5598` to `559D`) are asked for too, and shown if there are any **(open)**.
- The current of the battery is turned around: the unit counts what flows out as plus (seen in a car).
- The load of the alternator is `5356` where the unit has it, else `425A`. The second one was 0 in a car whose alternator gave current, so a 0 is then a dash.
- A value that the unit refuses is a dash, and is asked for again after 30 s.

## The way to the control units

- The program sends UDS diagnostic requests through the gateway's function block on the MOST network **(open)**. It may send this one message to this one address and nothing else.
- A second way, by Ethernet, is only used if a file `gateway` with the gateway's address is in the entry's folder.
- One question at a time, without threads. The logic (`control.cpp`) has no input or output of its own, so the tests run it on pretend cars.
- `mayAsk` in `units.hpp` is the list of all that can be sent, with the conditions: [what is sent](what-is-sent.md).

**A press** gets a number and a time. The program carries it out once, if it is not older than 3 seconds. While one runs, no other one is taken.

**The exhaust flap** is the only thing that is held. The engine forgets the command after 20 s, so it is repeated every 12 s. If the program ends in any way, the car has its flap back after 20 s at
the latest. MHD's own flap command probably does not lapse **(open)**, so it is sent once, and the program tries to take it back until the car confirms it: every 5 s, for 2 minutes, or longer
while a page is shown, and again when the next page is opened, also after a crash.

## Snow and rain

- iDrive's main menu is a page of its own that a plug-in cannot change. So the program puts a see-through window (1280 x 480, surface 1291) on top of iDrive's (256) in the LayerManager, as the volume
  bar of our Android Auto does. That one was seen in cars, but only together with the phone's picture **(open)**.
- It lies over **all** pages of iDrive: no sign was found that tells an app "the main menu is open".
- `rules.hpp` decides when it may be seen. It goes at once and comes back late, and what is not known counts against it. Gear and parking view come two ways, from iDrive and from the MOST network;
  one of them is enough to hide it. Hidden means that there is no window at all, so the reversing camera has the whole screen **(open)**.
- If anything but iDrive lies in the layer, such as Android Auto, it leaves the order alone and goes.
- Only tiles that have changed are copied. It takes at most a quarter of one processor core, with less priority than iDrive.
- Whether iDrive 4 takes colours multiplied by their alpha or not is not known **(open)**. An empty file `alpha.plain` in the entry's folder is the other way. A file `frames` with a number from 5 to 30 sets the
  pictures per second.
- Automatic: `controls.windshieldWiper` and `sensors.temperatureExterior` are names in iDrive's data service **(open)**.

## The head unit

- SSH ends on the processor `hu-jacinto`. iDrive and these programs are on `hu-omap`: its files are under `/net/hu-omap`, and `on -f /net/hu-omap CMD` runs a command there.
- Missing: `date`, `cksum`, `touch`, `head`, `tail`, `wc`, `dirname`. `libstdc++.so.6` is the GNU one.
- A library that iDrive has open cannot be written over ("Resource busy"). Renaming a new file over it works.
- Restart: `OnOffDSICommander ecureset` on `hu-jacinto`, BMW's own planned restart. **Never `/sbin/shutdown`.**

More about this head unit is in our other project: [How it works on iDrive 4](https://github.com/cars-done/NBT-EVO-ID4-AACP/blob/main/app/docs/how-it-works.md).
