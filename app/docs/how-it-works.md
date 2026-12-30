# How it works

For developers: how the parts work together, and what is known about this head unit. **Nothing here has run in a car yet.** Points marked **(open)** are the ones that only a car can answer. If you
can, please [tell us](../../CONTRIBUTING.md).

## The parts

```
iDrive menu: Car Info    --> reads values that iDrive itself has
iDrive menu: Car Control --> two small files in RAM --> nbt-car-control --MOST--> gateway --> control units
```

| Part | Source | What it does |
|---|---|---|
| `libNbtCarInfo4.so` | `app/car-info` | Menu entry. Shows iDrive's own values as pictures. Sends nothing |
| `libNbtCarControl4.so` | `app/car-control/nbt_car_control_app.cpp` | Menu entry. Shows pages, takes presses, starts the program |
| `nbt-car-control` | `app/car-control/src` | Talks with the control units. Ends 10 s after the last page was left, unless it holds the exhaust flap |

## Menu entries

- iDrive reads `Plugins/<Name>/<Name>.manifest` when it starts. A new or changed entry needs a restart of the head unit.
- An app can have exactly one top page. `applicationType` says in which menu: here `VehicleInformation` **(open)**.
- The app framework is the one of 2015. The slots of its virtual table are compared with the framework's own functions at load. On other software there is then no entry, instead of a wrong call
  inside iDrive.
- iDrive takes each `focusEvent` about 11 times until its next start, so there are 40 for each page.
- The pages are pictures and rows of text, made on the PC. The app only says which picture or text belongs in which place, and only for what has changed.

**Guards.** Files in the entry's own folder:

| File | Means |
|---|---|
| `on` | Car Control only: without it there is no entry. For Car Info the file `off` takes it away |
| `loading`, `showing` | The entry is being loaded, or shows a page for the first time |
| `crashed` | One of these two was still there at the next start: iDrive went down with it. No entry until the file is deleted. Installing again does that |
| `proven` | iDrive has lived with a page for 5 seconds |
| `test.passed` | The connection test has passed, with which engine unit and which way |

## Values in Car Info

They come from iDrive's own data service. **(open)**: whether engine speed and torque arrive at all and how often, and whether the speed is in km/h in every car.

## The way to the control units

- The program sends UDS diagnostic requests through the gateway's function block on the MOST network **(open)**. It may send this one message to this one address and nothing else.
- A second way, by Ethernet, is only used if a file `gateway` with the gateway's address is in the entry's folder.
- One question at a time, without threads. The logic (`control.cpp`) has no input or output of its own, so the tests run it on pretend cars.
- `mayAsk` in `units.hpp` is the list of all that can be sent, with the conditions: [what is sent](what-is-sent.md).

**A press** gets a number and a time. The program carries it out once, if it is not older than 3 seconds. While one runs, no other one is taken.

**The exhaust flap** is the only thing that is held. The engine forgets the command after 20 s, so it is repeated every 12 s. If the program ends in any way, the car has its flap back after 20 s at
the latest.

## The head unit

- SSH ends on the processor `hu-jacinto`. iDrive and these programs are on `hu-omap`: its files are under `/net/hu-omap`, and `on -f /net/hu-omap CMD` runs a command there.
- Missing: `date`, `cksum`, `touch`, `head`, `tail`, `wc`, `dirname`. `libstdc++.so.6` is the GNU one.
- A library that iDrive has open cannot be written over ("Resource busy"). Renaming a new file over it works.
- Restart: `OnOffDSICommander ecureset` on `hu-jacinto`, BMW's own planned restart. **Never `/sbin/shutdown`.**

More about this head unit is in our other project: [How it works on iDrive 4](https://github.com/cars-done/NBT-EVO-ID4-AACP/blob/main/app/docs/how-it-works.md).
