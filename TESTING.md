# What to try in a car

**It is car tested in part up to 0.5.5 beta:** [reports from owners](README.md#reports). Turbo, Injection and Battery with petrol engines (C3, C5, C6) were seen in one car, with a B58, where the rail pressure and the current of the alternator stay blank up to 0.5.4 beta. Snow and rain after reverse gear (G3) works in one car, an F31, since 0.5.5 beta. Not seen in a car yet: those values of the B58 with 0.5.5 beta, and the button for a burn-off, new in 0.5.2 beta (I1 to I4). The engine and gearbox in the installer (H1a) were seen in one car. xDrive was wrong there, and is right since 0.5.3 beta. The logs of a drive with the fuel consumption page open (A5) are also still missing. There are no reports for every step, engine and software yet, so yours is welcome, good or bad.

Outdoors, standing, gear in P, parking brake on, for everything that does not need a drive. On a drive the passenger does the testing, never the driver. Go from top to bottom and **stop at the
first step that goes wrong**: save the logs ([how](INSTALL.md#save-the-logs)) and send them. You can stop after any step; that helps too.

**A. Car Info. It only reads**

| | Do this | Should happen |
|---|---|---|
| A1 | After the restart: open Vehicle information | It has an entry for each app that you chose, with its sign. Android Auto and Apple CarPlay still work, if you have them |
| A2 | Engine running, Performance. Take a photo of the whole screen | It looks like [this picture](app/package/pictures/car-info-dials.png). Nothing is cut off or in the wrong place |
| A3 | Press the throttle lightly | Every value shows a number and follows quickly, nothing flickers. Tell us which ones show a dash |
| A4 | Press the controller, then switch iDrive's split screen on and off | [Bars](app/package/pictures/car-info-bars.png) instead of dials, and in both layouts nothing is cut off |
| A5 | BACK, then Fuel consumption, engine running, and drive a little (the passenger looks) | Both averages are the same as in the car's own on-board computer, with the right unit. Then please save the logs: they show what iDrive's number for the consumption at this moment counts |
| A6 | Leave the page open for 10 minutes, then select reverse gear | iDrive is as quick as before, and the camera comes |

**B. Connection test. It only reads**

| | Do this | Should happen |
|---|---|---|
| B1 | Engine running, open Exhaust flap, xDrive or Engine tuning and wait 10 seconds | The first line says that the car is connected |
| B2 | Open each app and take a photo | The picture on the right is in its place and covers no text |
| B3 | Press the first line, in the others the button at the side (the circle with a tick): the connection test. Then Start. Take a photo of the result, then turn the knob to the last line | "Result: passed" after about 10 seconds. Steps 5 to 7 only matter for xDrive. The engine is the right one |
| B4 | Go back and open another of these apps | Its first line says that the test has passed |
| B5 | Save the logs before the next restart | The zip has `nbt-car-control.log` |

**If the result is not "passed", stop here** and send photo and logs. That answers our biggest question. Also if it has passed, best send this first and wait for an answer before the next tables.

**C. Diesel particulate filter, Turbo, Injection, Battery and Gearbox oil, only the values. This only reads**

C1, C2 and C4 are for diesels, C5 is for petrol engines. The others are for both: Turbo and Battery with petrol engines are new in 0.5 beta, and only one car has shown them so far.

| | Do this | Should happen |
|---|---|---|
| C1 | A diesel, engine running, open Diesel particulate filter | Soot, exhaust temperature, pressure and distances make sense. Compare with another app if you have one |
| C2 | Look at it again while the car burns off soot (the passenger, on a drive) | "Soot is being burned off now", and the filter glows |
| C3 | Turbo, engine idling, then the passenger on a drive | Boost is near 0 at idle and close to its target under load. The air temperatures make sense. A diesel shows its speed in thousands of rpm, a petrol engine how far its boost valve is driven. Do the numbers follow at once, or do they lag? |
| C4 | Injection, engine warm and idling | Rail pressure is close to its target, and the fuel temperature makes sense. 5 and 6 are only there with six cylinders. **Is every correction 0.00? Then please send the logs** |
| C5 | Injection with a petrol engine (B38, B48, B58, N13, N20, N55, S55, later N63 and S63), warm and idling, then the passenger on a drive | Rail pressure is close to its target. Lambda is near its target, mostly 1.00. Both corrections are a few percent. Quantity and temperature make sense. Tell us which values show a dash |
| C6 | Battery, engine off, then running | About 12 to 13 V, then about 13 to 15 V. Engine off, the current has a minus: with a petrol engine please tell us whether it does. It changes when you switch on the heated rear window. The outside temperature is about that of the instrument cluster |
| C7 | Gearbox oil, on a drive (the passenger looks) | A sensible temperature, or a dash. The converter clutch is open when the car stands, and locked at a steady speed. Tell us which gearbox you have |

**D. Exhaust flap. It changes something in the car**

After each step: a warning in the instrument cluster? Then stop.

| | Do this | Should happen |
|---|---|---|
| D1 | Engine running: Open, wait 30 seconds, Close, wait 30 seconds, Automatic | The sound changes, and "Open" is the louder one. With a vacuum flap (N54, N55, N20, N63, S63, N74) the two may be the wrong way round |
| D2 | Later N55, N20, N63TU, S63TU, only if D1 did nothing: switch "Flap type" while on Automatic, then D1 again | The sound changes |
| D3 | Close, leave the menu for a minute | Still closed |
| D4 | Close, then engine off and on | The car has its flap back |
| D5 | Close, then somebody else drives, above 4000 rpm and slower again | It opens above 4000 rpm and closes again when slower |

**E. xDrive. It changes something in the car**

Only if steps 5 to 7 of the connection test say OK. **Rear-wheel drive means less grip, and stability control may do less.**

| | Do this | Should happen |
|---|---|---|
| E1 | In P, engine running: Rear-wheel drive, twice | "Now: rear-wheel drive", "Last action: Done". No warning |
| E2 | All-wheel drive | "Now: all-wheel drive". If not: press it once more. Still not: engine off, lock the car, wait 10 minutes and look again. Until then drive only on dry roads and with great care, and tell us |
| E3 | Rear-wheel drive again, engine off, lock, wait 10 minutes, start | Nobody knows yet: what does the page say now? Then go back to all-wheel drive |

**Always go back to all-wheel drive before you drive on public roads.**

**F. Engine tuning. It changes something in the car**

Only with that tune in the car.

| | Do this | Should happen |
|---|---|---|
| F1 | Choose your tune and press nothing else | BM3: "Map" shows the right number |
| F2 | Standing: Map 1, then another one | The tuner's own app shows the same map. Then go back to your usual one |
| F3 | MHD, MGFlasher: Max. cooling on and off | You hear the fan |

**G. Snow and rain. Only for the eyes**

Car standing. If anything looks wrong, switch it off on its page.

| | Do this | Should happen |
|---|---|---|
| G1 | Open Snow and rain | The switch is off, and nothing falls |
| G2 | Switch it on | Snow after 2 to 3 seconds. Tell us the number in "Pictures per second" |
| G3 | **Foot on the brake, reverse gear.** Then back to P | **The camera picture is free of snow at once.** Snow again about 5 seconds after P, also if the car goes on showing its parking sensors. If the camera is disturbed in any way: switch it off and stop |
| G4 | The same with the parking view and, if there, the side cameras | Hidden, and it comes back |
| G5 | MENU, turn and press the knob, open some pages | It goes on, and iDrive is as quick as before |
| G6 | Look closely at the flakes and take a photo | Soft white dots. No dark edges, no grey veil over the screen |
| G7 | Rain, light and heavy, over the menu text: full | It looks like [this picture](app/package/pictures/snow-and-rain.png) |
| G8 | Drive off (the passenger watches), then stand for 5 seconds | Gone from 5 km/h, and back |
| G9 | Open Android Auto or CarPlay, if you have it, then iDrive again | None over the phone's picture. Back on iDrive's pages |
| G10 | A phone call, or a message from the car such as an open door | You can see and use it as usual |
| G11 | Weather: automatic, with and without wipers | Rain, or snow up to 1 °C, and nothing about 3 minutes after the last wipe |
| G12 | Leave it on, let the car go to sleep, start again | It is back after about a minute |
| G13 | Switch it off | Nothing falls, also after the next start |

**H. The installer**

| | Do this | Should happen |
|---|---|---|
| H1 | Start it, plug in the ENET cable, ignition on | It finds the head unit's IP address by itself |
| H1a | Ignition on, press Connect. Take a photo of the window | At the top right: the right engine (or its group), automatic gearbox or not, xDrive or not. Apps that do not fit your car are marked. With the ignition off it says that the car did not answer, and you can install all the same |
| H2 | Start it again without the cable, type the password, press Connect, then plug in the cable | It says that there is no connection, goes on looking, and connects by itself as soon as it has found the head unit |
| H3 | Switch one app off, Install / Update, restart | That app is gone, the others stay |
| H4 | Remove all, restart | All entries are gone, and iDrive is as before |

**I. Diesel: ask for a burn-off. It changes something in the car**

Not tried in a car yet. Only without a warning light, with at least 10 litres of fuel, and with time for a drive of 30 minutes. **The exhaust gets very hot: do not stop over dry grass or leaves, nor in a garage.**

| | Do this | Should happen |
|---|---|---|
| I1 | Standing, engine running, connection test passed: Diesel particulate filter, press the flame at the side once | A text says what it means. Nothing is sent yet. After 30 seconds, or after BACK, it is gone |
| I2 | Press it twice. Take a photo of the line at the top | "Accepted: it starts on the road", then "Burn-off asked for". If it says something else, stop here and send the logs: they show why |
| I3 | Drive 30 minutes, steadily, above 60 km/h (the passenger looks) | After some minutes "Soot is being burned off now", exhaust about 600 °C. Soot goes down, then "Burn-off completed", and the distance starts again from 0 |
| I4 | Save the logs before the next restart, whatever happened | The zip has `nbt-car-control.log` |

Afterwards read the car's fault memory. In a report, name:

- the car, its engine, the tune, and its software (for example `NBTevo_D15252I`)
- the number of the step and what happened instead
- new entries in the fault memory

**Take private things out of logs and photos first:** names, addresses, the VIN and the number plate. Then open a [Car report](../../discussions/new?category=show-and-tell) in Discussions. If something is broken, open an [issue](../../issues/new?template=bug-report.yml) instead.
