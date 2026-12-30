# myEVO4Apps

New menu entries for the **BMW NBT Evo with iDrive 4**, under **Vehicle information**. By Kordoff @ [Cars Done](https://cars-done.com).

> **0.1 beta. Nobody has run this in a car yet.** It is built and tested on a PC only. Testers are welcome, please read [What is not known yet](#what-is-not-known-yet) first.

| Entry | What it does |
|---|---|
| **Car Info** | Only reads: engine speed, speed, torque, coolant and oil temperature, as dials or bars |
| **Car Control** | Exhaust flap, xDrive, map of a tuned engine, diesel particulate filter, connection test. **It can change something in the car** |

This is a project of its own. It is not part of [Android Auto and Apple CarPlay for the NBT Evo](https://github.com/cars-done/NBT-EVO-ID4-AACP), and neither needs the other.

![Car Info with dials](package/pictures/car-info-dials.png)

![The pages of Car Control](package/pictures/car-control.png)

*Drawn on a PC from the entries' own files, with example values. Not photos from a car.*

## Which cars

- **For:** NBT Evo with iDrive 4. **Not for:** iDrive 5 or 6, original NBT, EntryNav2, CIC
- **You need root access over SSH.** This project does not open it for you

| Page of Car Control | For | Not for |
|---|---|---|
| Connection test | all | |
| Exhaust flap | B38, B48, B58, N20, N54, N55, S55, N63, S63, N74 | diesels, N13, N52 |
| xDrive | engine lengthwise and automatic gearbox | X1, 2 Series Active Tourer, MINI, manual gearboxes |
| Tuned engine | an MHD, BM3 or MGFlasher tune that is already in the car. BM3 only B38, B48, B58 | diesels, engines with two control units |
| Diesel particulate filter | N47, N57, B37, B47, B57. Only reads | |

## How it is kept safe

- Car Control is hidden until you switch it on, and it only reads until its connection test has passed in that car
- Nothing is changed without a press. Each press is carried out once, within 3 seconds, or not at all. Only an exhaust flap that you opened or closed is asked for again every 12 seconds, until you choose Automatic
- Rear-wheel drive only in P, standing, with the engine running, and with two presses. **It means less grip, and stability control may do less**
- The car gets its exhaust flap back when the engine stops, the program ends or the connection breaks. "Close" is also let go above 4000 rpm
- One list in the source holds everything that can be sent: [what is sent](docs/what-is-sent.md)
- Nothing is coded or flashed, no fault is deleted, no VIN is asked for
- An entry that takes iDrive down at its start switches itself off
- Nothing of BMW's is changed on the head unit: there are two new folders in iDrive's own data, and the installer removes them

It can still go wrong. Do not test Car Control if you cannot do without the car, or if you cannot read and clear its fault memory.

## Install

![The installer](docs/installer.png)

1. Take `myEVO4Apps-Installer-0.1-beta.exe` from the [Releases page](../../releases) (Windows 10 or 11). Windows may warn, because the program is not signed
2. Park the car, gear in P, ignition on, and connect the laptop with an ENET cable
3. Start the installer. It finds the head unit; type its root password and press **Connect**
4. **Switch on the apps you want** and press **Install / Update**. It says what will change and asks before it does anything
5. Say yes to the restart when the car is parked. Then open **Vehicle information**, and in Car Control start with the connection test

To change your choice, switch apps on or off and press Install / Update again. **Remove all** takes everything away. **Save logs** before a restart: they are empty after it.

What to try, step by step: [the test guide](package/README.txt). It also has the way without the installer, by command line.

## What is not known yet

1. Whether iDrive 4 lets a program reach the car's control units at all. If not, Car Control does not work. **The most useful thing you can send is a photo of the connection test, also if it fails**
2. Whether the entries really appear under Vehicle information
3. Which values arrive on the pages of Car Info, and how quickly
4. Whether "Open" and "Close" are the right way round on engines with a vacuum flap (N54, N55, N20, N63, S63, N74)
5. Whether MHD, BM3 and MGFlasher answer to it. MGFlasher is the least certain
6. Whether the diesel filter's values and scales are right

## Next version

Every app gets an entry of its own in the menu. In 0.1 four of them are rows of Car Control.

## Tell us

Open an [issue](../../issues/new) with car, engine, software (`NBTevo_...`), what worked, the photos and the logs. **No VIN and no number plate**, also not in photos, and please look through the logs before you post them.

## Source and licence

How to build it: [BUILDING.md](BUILDING.md). Free for **noncommercial use only**, under the [PolyForm Noncommercial License 1.0.0](LICENSE.md); the work of others in it: [NOTICE.md](NOTICE.md). No warranty: use it at your own risk.

BMW, MINI, MHD, BM3 (bootmod3) and MGFlasher are names of their owners. This project has nothing to do with them.
