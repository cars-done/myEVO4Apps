<div align="center">

<h1><img src="docs/images/banner.jpg" width="100%" alt="myEVO4Apps: apps for BMW with NBT Evo and iDrive 4"></h1>

[![Newest version](https://img.shields.io/github/v/release/cars-done/myEVO4Apps?include_prereleases&label=newest&color=0a84ff)](../../releases)
[![Downloads](https://img.shields.io/github/downloads/cars-done/myEVO4Apps/total?label=downloads&color=2ea44f)](../../releases)
[![Head unit](https://img.shields.io/badge/head%20unit-NBT%20Evo%20(iDrive%204)-8e5cf7)](#is-it-for-my-car)
[![Licence](https://img.shields.io/badge/licence-PolyForm%20NC%20%7C%20GPL--3.0-5b7083)](#licence)

[![Is it for my car?](https://img.shields.io/badge/Is%20it%20for%20my%20car%3F-0a84ff?style=for-the-badge)](#is-it-for-my-car)
[![Install](https://img.shields.io/badge/Install-2ea44f?style=for-the-badge)](#install)
[![Safety](https://img.shields.io/badge/Safety-0b7f96?style=for-the-badge)](#safety)
[![Troubleshooting](https://img.shields.io/badge/Troubleshooting-d07f00?style=for-the-badge)](#troubleshooting)
[![Report how it works](https://img.shields.io/badge/Report%20how%20it%20works-cf222e?style=for-the-badge)](#report)
[![Android Auto and CarPlay](https://img.shields.io/badge/Android%20Auto%20and%20CarPlay-8e5cf7?style=for-the-badge)](#nbt-evo-id4)

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-0070ba?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/carsdone)

**New apps in the car's own menu, under *Vehicle information*, worked with the iDrive controller.**<br>
The installer lets you choose which ones go into your car, and takes them out again.

</div>

> [!IMPORTANT]
> This adds files to your head unit, and four of the apps can change something in the car. Something may stop working, and nobody here can repair it for you.
> You install it **[at your own risk](#risk)**.

> [!WARNING]
> **This is a beta.** It is car tested in part up to 0.5.4 beta ([reports from owners](#reports)). The button for a burn-off, new in [0.5.2](CHANGELOG.md#052-beta), was not tried in a car yet, and with petrol engines some values of the newer pages can stay blank. There are no reports for every app, engine, tune and software. Please read [what is not known yet](#not-known) before you try it. Testers are very welcome.

<a name="features"></a>
## <img src="docs/images/icons/cluster.svg" width="28" align="top" alt=""> What you get

<table>
<tr>
<td width="50%" valign="top"><img src="docs/images/icons/cluster.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Car Info</b><br>Engine speed, speed, torque, coolant and oil temperature, as dials or bars, and the average fuel consumption. For petrol and diesel.<br><sub>Only reads</sub></td>
<td width="50%" valign="top"><img src="docs/images/icons/flap.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Exhaust flap</b><br>Open, closed or automatic, as the car decides.<br><sub>Can change something in the car</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/drive.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>xDrive</b><br>All-wheel or rear-wheel drive. Only in P, with the car standing.<br><sub>Can change something in the car. Rear-wheel drive means less grip</sub></td>
<td valign="top"><img src="docs/images/icons/tune.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Engine tuning</b><br>Changes the map of an MHD, BM3 or MGFlasher tune that is already in the car.<br><sub>Can change something in the car. It brings no tune of its own</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/filter.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Diesel particulate filter</b><br>Soot, exhaust temperature, pressure, distance since the last burn-off, and whether soot is being burned off right now. It can ask the car for a burn-off.<br><sub>The button for a burn-off changes something in the car</sub></td>
<td valign="top"><img src="docs/images/icons/test.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Connection test</b><br>Shows which of the car's control units answer. Nothing can be changed before it has passed in your car.<br><sub>In each app that talks with the car: all but Car Info and Snow and rain. Passed once, it counts for all of them. The last test counts: if a later one fails, it has to pass again</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/turbo.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Turbo</b><br>Boost and its target, air mass, and the air before the turbo and after the intercooler. Diesels: turbo speed. Petrol: the boost valve.<br><sub>Only reads. For diesels and most petrol engines</sub></td>
<td valign="top"><img src="docs/images/icons/injection.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Injection</b><br>Rail pressure and its target, injected quantity, fuel temperature. Diesels: the correction for each cylinder. Petrol: lambda and the mixture correction.<br><sub>Only reads. For diesels and most petrol engines</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/battery.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Battery</b><br>Voltage, current and temperature of the battery, outside temperature, current and load of the alternator.<br><sub>Only reads. For diesels and most petrol engines</sub></td>
<td valign="top"><img src="docs/images/icons/gearbox.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Gearbox oil</b><br>Temperature of the gearbox oil, and whether the converter clutch is open, slipping or locked, if the car tells it.<br><sub>Only reads. For automatic gearboxes</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/snow.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Snow and rain</b><br>Snow or rain falls over iDrive's pages, with an on/off switch. Three strengths, or automatic by the wipers and the outside temperature.<br><sub>Only for the eyes. Off until you switch it on. Hidden in reverse gear, with the parking view and cameras, and while driving</sub></td>
<td valign="top"></td>
</tr>
</table>

**In the menu:** every app has its own entry under **Vehicle information**, and only the ones you choose are there.

![Car Info with dials](app/package/pictures/car-info-dials.png)

![Car Info with the average fuel consumption](app/package/pictures/car-info-use.png)

![Exhaust flap, connection test, xDrive, engine tuning, diesel particulate filter, turbo, injection of a diesel and of a petrol engine, battery and gearbox oil](app/package/pictures/car-control.png)

![Snow and rain: its page with snow, and with rain](app/package/pictures/snow-and-rain.png)

*Drawn on a PC from the apps' own files, with example values. Not photos from a car.*

**Not in it:**

- Fuel consumption at this moment. iDrive has a number for it, but it is not known what it counts. The app writes it into its log, so the logs of a drive can tell
- Fault codes and engine load. The apps would have to send more kinds of questions to the car than they may now
- Tyre pressures, and a full-screen view of the pages

<a name="is-it-for-my-car"></a>
## <img src="docs/images/icons/check.svg" width="28" align="top" alt=""> Is it for my car?

| Head unit | Works? | |
|---|:---:|---|
| **NBT Evo with iDrive 4** | ![works](https://img.shields.io/badge/works-2ea44f?style=flat-square) | Software `NBTevo_E16382A` and `NBTevo_E16202A`, in all [four cars with a report](#reports) |
| NBT Evo with iDrive 4, other software | ![no report yet](https://img.shields.io/badge/no%20report%20yet-6e7781?style=flat-square) | It is made for it too. Your report would be the first for your software |
| NBT Evo with iDrive 5 or 6 | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | The installer stops there and changes nothing |
| Original NBT, EntryNav2, CIC | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | |

| App | For | Not for |
|---|---|---|
| **Car Info** | every NBT Evo with iDrive 4 | |
| **Exhaust flap** | B38, B48, B58, N20, N54, N55, S55, N63, S63, N74 | diesels, N13, N52 |
| **xDrive** | engine lengthwise and automatic gearbox | X1, 2 Series Active Tourer, MINI, manual gearboxes |
| **Engine tuning** | an MHD, BM3 or MGFlasher tune that is already in the car. BM3 only B38, B48, B58 | diesels, engines with two control units |
| **Turbo**, **Injection**, **Battery** | N47, N57, B37, B47, B57, B38, B48, B58, N13, N20, N55, S55, later N63 and S63 | N52, N54, N74, the first N63 |
| **Diesel particulate filter** | N47, N57, B37, B47, B57 | petrol engines |
| **Gearbox oil** | automatic gearboxes, with every engine in this table | manual gearboxes |
| **Snow and rain** | every NBT Evo with iDrive 4 | |

**You also need SSH access to the head unit as root.** This project does not open it for you. Some programs open it only until the head unit restarts. Then open it again each time you need the installer, also for **Save logs**.

<a name="reports"></a>
### Reports from owners

| Car | Software | Cluster | What was tried |
|---|---|---|---|
| BMW 420d F33, 2015, B47 | `NBTevo_E16382A` | 6WA | With 0.3: Car Info, Turbo, Injection, Battery and Gearbox oil work and show their values, and the connection test passes. Not right in 0.3: small text, lower lines of the connection test out of reach, last lines of Injection missing, wrong sign for the current of the battery. Corrected in 0.3.1, not confirmed in this car yet. The correction for each cylinder stayed at 0.00, cause not known yet. After a drive of 1.5 hours, version not said: all five apps look good, but the load of the alternator stays at 0 ([report](../../discussions/6)) |
| BMW 420d F33, B47 | `NBTevo_E16382A` | not said | With 0.5.4: the installer says "No xDrive found", which is right. With 0.5.1 it showed xDrive. With 0.4: the average fuel consumption is the same as in the instrument cluster. Turbo speed in thousands of rpm, outside temperature and fuel temperature are shown, and so are the load of the alternator and the correction for each cylinder. Nothing was said about Gearbox oil in 0.4. With 0.3.2: Car Info and the five apps for diesels are all in the menu and work. With 0.3 the five were missing there, because together they were too large for iDrive ([report](../../discussions/7)) |
| BMW 320d xDrive F31 LCI, 2016, B47D20A | `NBTevo_E16382A` | not said | Car Info, Diesel particulate filter, Turbo, Injection, Battery and Gearbox oil work, and the connection test passes. The report says 0.3.3, which does not exist, so probably 0.3.2 ([report](../../discussions/5)) |
| BMW 4 Series F36, 2016, petrol, engine not said | `NBTevo_E16202A` | not said | With 0.4: the connection test passes. The exhaust flap works, and the sound changes. Car Info works, its dials a bit slow. After reverse gear iDrive went to its main menu instead of back to the dials, cause not known yet ([report](../../discussions/9)) |
| BMW F31, 2016, B47 | `NBTevo_E16382A` | not said | With 0.5.4: the installer connects, and the connection test passes. Car Info, Turbo, Injection, Battery, Gearbox oil and Snow and rain work, also the weather by the wipers. The photos show the correction for each cylinder, the load of the alternator, and the converter clutch as open while standing, and as slipping and locked on a drive. After reverse gear Snow and rain stayed hidden: 0.5.5 is made to correct that, not confirmed in this car yet. With 0.5 the installer did not connect, most likely because it waited for its search for the address ([report](../../discussions/12), [issue 11](../../issues/11)) |
| BMW 340xi F30, 2016, B58 | not said | not said | With 0.5.4, the first petrol car on the newer pages: Turbo, Gearbox oil and Car Info work. On Injection the rail pressure and its target are missing, on Battery the current of the alternator, and Battery stayed blank twice. 0.5.5 is made to correct that, not confirmed in this car yet ([report](../../discussions/2)) |

[![Add your car](https://img.shields.io/badge/Add%20your%20car-2ea44f?style=for-the-badge)](../../discussions/new?category=show-and-tell)

<a name="install"></a>
## <img src="docs/images/icons/install.svg" width="28" align="top" alt=""> Install

**You need** a Windows PC, an ENET cable, the root password of the head unit, and SSH open on it.

<div align="center"><img src="docs/images/installer.png" width="640" alt="The installer: a switch for each app, and what is installed"></div>

1. Download `myEVO4Apps-Installer` from the [Releases](../../releases) page and start it. It is not signed, so Windows warns: *More info*, then *Run anyway*.
2. Park the car, gear in P, ignition on, with a battery charger if you have one. Connect the ENET cable.
3. Type the root password and press Enter or **Connect**, at any time. The installer finds the head unit's IP address on the cable by itself and connects as soon as it is there. With the ignition on it also shows the engine and the gearbox, and marks apps that do not fit your car.
4. **Switch on the apps you want** and press **Install / Update**. It says what will be new, updated or removed, and asks before it changes anything.
5. Say yes to the restart when the car is parked. The screen goes dark for about a minute.
6. Open **Vehicle information** and choose an app. In all but Car Info and Snow and rain, start with the **connection test**.

**To update,** start the new installer and do the same. Your choices stay. After an update the connection test has to pass again.

To change your choice, switch apps on or off and press **Install / Update** again. **Remove all** takes everything out: first set the flap to automatic and the drive to all-wheel.

[![What to try, step by step](https://img.shields.io/badge/What%20to%20try%2C%20step%20by%20step-2ea44f?style=for-the-badge)](TESTING.md)
[![Install by hand](https://img.shields.io/badge/Install%20by%20hand-5b7083?style=for-the-badge)](INSTALL.md#b-by-hand)

> [!CAUTION]
> Never run `/sbin/shutdown` on a head unit. It can lock it until the car's battery is disconnected.

<a name="usage"></a>
## <img src="docs/images/icons/controller.svg" width="28" align="top" alt=""> Usage

| I want to ... | Where |
|---|---|
| see dials or bars | **Car Info** > **Performance**. Press the controller there to change between the two |
| see the average fuel consumption | **Car Info** > **Fuel consumption**. Both averages are those of the car's on-board computer |
| have the scale of a diesel, or more torque | **Car Info** > **Engine**, **Torque scale** |
| know whether the car answers | The first line of **Exhaust flap**, **xDrive** or **Engine tuning**, or the button at the side of the others. Then **Start**. About 10 seconds, only reads |
| hear more or less of the exhaust | **Exhaust flap** > **Open** or **Close**, with the engine running |
| give the flap back to the car | **Exhaust flap** > **Automatic**. It also happens when the engine is off for 5 seconds, also by automatic start-stop. Then press **Open** or **Close** again |
| change between all-wheel and rear-wheel drive | **xDrive**, in P, standing, with the engine running. Rear-wheel drive needs two presses |
| change the map | **Engine tuning**: first choose your tune, then the map |
| see how full the diesel filter is | **Diesel particulate filter** |
| ask for a burn-off of the diesel filter | **Diesel particulate filter**, the flame at the side, standing, two presses. The connection test has to have passed. The car starts it itself on the next drive: 30 minutes, steadily, above 60 km/h. With a warning light on, go to a workshop instead |
| see boost, or the air after the intercooler | **Turbo**. Boost is shown above the air pressure outside, turbo speed of a diesel in thousands of rpm |
| see rail pressure, or whether one cylinder needs more fuel than the others | **Injection**, engine warm and idling. Cylinders are in firing order, so 2 is the second one that fires |
| see the mixture of a petrol engine | **Injection**. Lambda 1.00 is the exact mixture, less is rich. A correction above 0 means that more fuel is added |
| see whether the converter clutch is locked | **Gearbox oil**, with an automatic gearbox |
| know whether battery and alternator are fine | **Battery**. A minus means that the battery is being discharged |
| have snow or rain on the screen | **Snow and rain**: the switch at the top. It stays on until you switch it off, also after a restart |
| choose what falls | **Snow and rain** > **Weather**: snow, rain or automatic. **Strength** and **Over the menu text** are below it |
| see it while driving too | **Snow and rain** > **While driving**: shown. For the passenger. It is hidden from 5 km/h if you change nothing |

**Do not use the flap, xDrive or engine tuning pages while you drive yourself.** Go back to all-wheel drive before you drive on public roads.

<a name="safety"></a>
## <img src="docs/images/icons/safe.svg" width="28" align="top" alt=""> How it is kept safe

- **First the test.** The apps only read until the connection test has passed in that car
- **Nothing without a press.** Each press is carried out once, within 3 seconds, or not at all. Only an exhaust flap that you opened or closed is asked for again every 12 seconds, until you choose Automatic
- **The flap goes back to the car** when the engine stops, the program ends or the connection breaks. "Close" is also let go above 4000 rpm
- **With an MHD tune** the flap command probably does not end by itself. If the connection breaks or the program is stopped by force, the flap stays as it is until the car can be reached again: open one of the apps that talk with the car, and it is given back
- **Rear-wheel drive** only in P, standing, with the engine running, and with two presses. It means less grip, and stability control may do less
- **A burn-off** is only asked for: standing, with two presses, and not if the car has locked it. The engine unit starts it itself, with its own checks. It makes the exhaust very hot, so do not stop over dry grass or in a garage. It cannot be taken back here
- **One list** in the source holds everything that can be sent: [what is sent to the car](app/docs/what-is-sent.md)
- Nothing is coded or flashed, no fault is deleted, and no VIN is asked for
- An app that takes iDrive down at its start switches itself off. All but Car Info and Snow and rain are one file for iDrive, so they go off together
- **Snow and rain is gone at once** in reverse gear, with the parking view, the side cameras or night vision, and it never lies over Android Auto or CarPlay. If the head unit goes down three times in a row within its first minute, it switches itself off
- **Nothing of BMW's is changed on the head unit.** There are three new folders in iDrive's data, and the installer takes them out again

It can still go wrong. Do not use the apps that change something if you cannot do without the car, or if you cannot read and clear its fault memory.

<a name="not-known"></a>
### What is not known yet

For these points we have no report yet, or only [from a few cars](#reports), and yours may differ:

1. **Whether the car's control units can be reached with every software.** If not, only Car Info and Snow and rain work there. The most useful thing you can send is a photo of the connection test, also if it fails
2. Whether the entries appear under Vehicle information with every software
3. Which values arrive in Car Info with other software. With `NBTevo_E16382A` and `NBTevo_E16202A` all of them do. The average fuel consumption was seen in two cars, in l/100 km
4. Whether "Open" and "Close" are the right way round on engines with a vacuum flap (N54, N55, N20, N63, S63, N74)
5. Whether MHD, BM3 and MGFlasher answer to it. MGFlasher is the least certain
6. Whether the values of the apps for diesels are right with every engine. In four cars with a B47 they work, see [the reports](#reports), with two open points in one of them: the correction for each cylinder stayed at 0.00, and the load of the alternator at 0. In two others both show values. There is no report from an N47, N57, B37 or B57. The values are asked for one after the other, so up to 0.4 beta the numbers change about once a second. 0.5 is made to be faster, which no car has shown yet
7. Which values of Turbo, Injection and Battery arrive with petrol engines. In the first car, with a B58, most of them do. Rail pressure, its target and the current of the alternator are missing there up to 0.5.4, and 0.5.5 asks for them in another way
8. How smooth Snow and rain is over iDrive's own pages, and whether the reversing camera stays free of it in every car. **Try reverse gear first.** Automatic, by the wipers, works in one car
9. Why iDrive went to its main menu in one car after reverse gear, instead of back to the page that was open
10. Whether a diesel takes the wish for a burn-off, and how soon it then starts. No car has tried it yet

<a name="troubleshooting"></a>
## <img src="docs/images/icons/help.svg" width="28" align="top" alt=""> Troubleshooting

| What happens | What to try |
|---|---|
| **The installer finds no head unit** | Cable, ignition. Is SSH open? The full search takes about a minute. If you know the IP address, type it and press **Connect**: that address is tried straight away. In 0.2.1 to 0.5.3 beta press **Connect** twice |
| **No menu entry after the restart** | **Save logs**, then **Connect**: the installer says if an app has switched itself off. **Install / Update** gives it a new try |
| **Only some of the apps are in the menu** | With 0.3 and 0.3.1 beta, many apps together were too large for iDrive. Use 0.3.2 beta or newer |
| **"Save logs" finds nothing** | A restart empties the logs. Each app begins its log when iDrive starts with it, so with no log at all iDrive has not started our apps. Please tell us |
| **A dash instead of a value** | The car did not send it. Please tell us which one, with your engine |
| **No converter clutch in Gearbox oil** | A manual gearbox has none, and not every automatic one is known to the app. Please send the logs and tell us which gearbox you have |
| **Every correction in Injection is 0.00** | On a diesel: let the engine get warm and idle. Still so: please send the logs |
| **A press changes nothing** | Has the connection test passed? After an update it has to pass again |
| **The connection test does not pass** | Stop there, and send us a photo of it and the logs. That helps a lot |
| **The flap does nothing, or the wrong thing** | On later N55, N20, N63TU and S63TU: choose **Automatic**, change **Flap type** and try again |
| **"Now" does not say all-wheel drive again** | Press it once more. Still not: engine off, lock the car, wait 10 minutes and look again. Until then drive only on dry roads and with great care, and tell us |
| **A warning in the instrument cluster** | Stop, choose Automatic and all-wheel drive, read the fault memory and tell us |
| **Snow or rain is not there** | Its page says why, in the line **Now** |
| **Snow has dark edges, or a veil lies over the screen** | Switch it off, and send us a photo and the logs |
| **The head unit's disk is full** | Mostly the navigation's recorded trips. Please ask before you delete anything |

<a name="report"></a>
## <img src="docs/images/icons/report.svg" width="28" align="top" alt=""> Report how it works

"It works" helps as much as "it does not". What to try is in the [TESTING.md](TESTING.md): first Car Info, then the other apps only looking, and only after that changing something. Snow and rain can be tried at any time. You can stop after any step.

1. Press **Save logs** in the installer **before you restart the head unit**: they are empty after it. SSH has to be open for that.
2. Look through the logs and photos and take private things out. **No VIN and no number plate**, please.
3. Open a car report in Discussions. The form asks for the car, the engine and the software. Issues are only for something that is broken.

[![It works, or not, in my car](https://img.shields.io/badge/It%20works,%20or%20not,%20in%20my%20car-2ea44f?style=for-the-badge)](../../discussions/new?category=show-and-tell)
[![Something is broken](https://img.shields.io/badge/Something%20is%20broken-cf222e?style=for-the-badge)](../../issues/new?template=bug-report.yml)
[![Questions and ideas](https://img.shields.io/badge/Questions%20and%20ideas-0a84ff?style=for-the-badge)](../../discussions)

<a name="nbt-evo-id4"></a>
## <img src="docs/images/icons/phone.svg" width="28" align="top" alt=""> More for iDrive 4: Android Auto and Apple CarPlay

**[NBT Evo ID4](https://github.com/cars-done/NBT-EVO-ID4-AACP)** is our other project for the NBT Evo with iDrive 4: Android Auto and Apple CarPlay on the car's own screen, wireless or by cable. It has an installer of its own, and neither project needs the other.

<a name="documentation"></a>
## <img src="docs/images/icons/docs.svg" width="28" align="top" alt=""> Documentation

| Using it | |
|---|---|
| [INSTALL.md](INSTALL.md) | Installing, updating, uninstalling, logs |
| [TESTING.md](TESTING.md) | What to try in a car |
| [What is sent](app/docs/what-is-sent.md) | Every message that can be sent to the car |
| [CHANGELOG.md](CHANGELOG.md) | What changed in each version |

<details>
<summary><b>For developers</b></summary>
<br>

| | |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | Where help is needed, how to send a change |
| [BUILDING.md](BUILDING.md) | Build the programs and run the tests |
| [How it works](app/docs/how-it-works.md) | How the parts work together, and what is still open |
| [The source](app/README.md) | What is in which folder |
| [The installer](installer/README.md) | How the Windows installer works and is built |

</details>

<a name="thanks"></a>
## <img src="docs/images/icons/thanks.svg" width="28" align="top" alt=""> Thanks

myEVO4Apps was developed for iDrive 4 by Kordoff @ [Cars Done](https://cars-done.com): the apps, their pages and pictures, and the installer. The connection to the car's MOST network and
parts of the build come from [NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto) by nanaisu. Thank you!

Please report problems of this project here, not there.

<a name="licence"></a>
## <img src="docs/images/icons/licence.svg" width="28" align="top" alt=""> Licence

The source is open: read it, change it and share it. Two licences apply:

- **The apps**: [PolyForm Noncommercial License 1.0.0](LICENSE.md). Free for private and other noncommercial use. Selling them, or bundling them with anything sold, is not allowed.
- **The Windows installer**: [GNU GPL version 3](LICENSE-GPL-3.0.txt).

[NOTICE.md](NOTICE.md) says which part has which licence.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

Required Notice: Copyright (c) 2026 CarsDone

<a name="risk"></a>
## <img src="docs/images/icons/report.svg" width="28" align="top" alt=""> Use at your own risk

This changes files on your head unit, and four of the apps can change how the car drives, sounds or burns off its filter. It may stop working, or stop the head unit from working, and nobody here can repair it for
you. Set it up while parked. Open exhaust flaps may not be allowed on the road where you live.

BMW, MINI and iDrive are trademarks of BMW AG. Android Auto is a trademark of Google LLC, Apple CarPlay of Apple Inc. MHD, BM3 (bootmod3) and MGFlasher belong to their owners. This project is not
affiliated with or endorsed by any of them.

---

<div align="center">

Everything here is free. If it helps you and you would like to support the work, you can give what you want:

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-0070ba?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/carsdone)

myEVO4Apps by Kordoff @ [Cars Done](https://cars-done.com)

</div>
