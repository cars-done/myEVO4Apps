# What to try in a car

**No step has a report from a car yet.** Everything was built and tested on a PC. Reports are welcome, good and bad.

Outdoors, standing, gear in P, parking brake on, for everything that does not need a drive. On a drive the passenger does the testing, never the driver. Go from top to bottom and **stop at the
first step that goes wrong**: save the logs ([how](INSTALL.md#save-the-logs)) and send them. You can stop after any step; that helps too.

**A. Car Info. It only reads**

| | Do this | Should happen |
|---|---|---|
| A1 | After the restart: open Vehicle information | It has the entry Car Info. Android Auto and Apple CarPlay still work, if you have them |
| A2 | Engine running, Performance. Take a photo of the whole screen | It looks like [this picture](app/package/pictures/car-info-dials.png). Nothing is cut off or in the wrong place |
| A3 | Press the throttle lightly | Every value shows a number and follows quickly, nothing flickers. Tell us which ones show a dash |
| A4 | Press the controller, then switch iDrive's split screen on and off | [Bars](app/package/pictures/car-info-bars.png) instead of dials, and in both layouts nothing is cut off |
| A5 | Leave the page open for 10 minutes, then select reverse gear | iDrive is as quick as before, and the camera comes |

**B. Connection test. It only reads**

| | Do this | Should happen |
|---|---|---|
| B1 | Engine running, open Car Control and wait 10 seconds | The first line says that the car is connected, and the engine is the right one |
| B2 | Open each page and take a photo | The picture on the right is in its place and covers no text |
| B3 | Connection test > Start. Take a photo of the result | "Result: passed" after about 10 seconds. The last three lines only matter for xDrive |
| B4 | Save the logs before the next restart | The zip has `nbt-car-control.log` |

**If the result is not "passed", stop here** and send photo and logs. That answers our biggest question. Also if it has passed, best send this first and wait for an answer before the next tables.

**C. Diesel particulate filter. It only reads**

| | Do this | Should happen |
|---|---|---|
| C1 | A diesel, engine running, open the page | Soot, exhaust temperature, pressure and distances make sense. Compare with another app if you have one |
| C2 | Look at it again while the car burns off soot (the passenger, on a drive) | "Soot is being burned off now", and the filter glows |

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

Only if the last three lines of the connection test say OK. **Rear-wheel drive means less grip, and stability control may do less.**

| | Do this | Should happen |
|---|---|---|
| E1 | In P, engine running: Rear-wheel drive, twice | "Now: rear-wheel drive", "Last action: Done". No warning |
| E2 | All-wheel drive | "Now: all-wheel drive". If not: press it once more. Still not: engine off, lock the car, wait 10 minutes and look again. Until then drive only on dry roads and with great care, and tell us |
| E3 | Rear-wheel drive again, engine off, lock, wait 10 minutes, start | Nobody knows yet: what does the page say now? Then go back to all-wheel drive |

**Always go back to all-wheel drive before you drive on public roads.**

**F. Tuned engine. It changes something in the car**

Only with that tune in the car.

| | Do this | Should happen |
|---|---|---|
| F1 | Choose your tune and press nothing else | BM3: "Map" shows the right number |
| F2 | Standing: Map 1, then another one | The tuner's own app shows the same map. Then go back to your usual one |
| F3 | MHD, MGFlasher: Max. cooling on and off | You hear the fan |

**G. The installer**

| | Do this | Should happen |
|---|---|---|
| G1 | Start it, plug in the ENET cable, ignition on | It finds the head unit's IP address by itself |
| G2 | Switch one app off, Install / Update, restart | That app is gone, the others stay |
| G3 | Remove all, restart | Both entries are gone, and iDrive is as before |

Afterwards read the car's fault memory. In a report, name:

- the car, its engine, the tune, and its software (for example `NBTevo_D15252I`)
- the number of the step and what happened instead
- new entries in the fault memory

**Take private things out of logs and photos first:** names, addresses, the VIN and the number plate. Then open a [Car report](../../issues/new?template=car-report.yml).
