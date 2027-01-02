# Changelog

| Version | State |
|---|---|
| 0.5.5 beta | Car tested in part. In the F31 with a B47 Snow and rain comes back about 5 seconds after reverse gear ([discussion 12](https://github.com/cars-done/myEVO4Apps/discussions/12)). No report yet on the values that were missing with a B58, and on pages that stayed blank |
| 0.5.4 beta | Car tested in part. In an F31 with a B47 the installer connects again ([issue 11](https://github.com/cars-done/myEVO4Apps/issues/11)), and Car Info, Turbo, Injection, Battery, Gearbox oil and Snow and rain work ([discussion 12](https://github.com/cars-done/myEVO4Apps/discussions/12)). After reverse gear Snow and rain stays hidden there, corrected in 0.5.5. In a 340xi with a B58 Turbo, Gearbox oil and Car Info work, but rail pressure and the alternator's current stay blank ([discussion 2](https://github.com/cars-done/myEVO4Apps/discussions/2)) |
| 0.5.3 beta | No report on this version itself. Its fix for the wrong xDrive works in 0.5.4 ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)) |
| 0.5.2 beta | Tested on a PC only. No report from a car yet |
| 0.5.1 beta | One report from a car: the installer reads the car's type numbers there, but shows xDrive for a car without it ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)) |
| 0.5 beta | Tested on a PC only. No report from a car yet |
| 0.4 beta | Car tested in part: fuel consumption, turbo speed, outside and fuel temperature work in one car ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)). In a second car, with petrol engine and other software, the connection test passes and the exhaust flap works ([discussion 9](https://github.com/cars-done/myEVO4Apps/discussions/9)). No report yet on Injection with petrol engines, and on the converter clutch while driving |
| 0.3.2 beta | Car tested: all installed apps are in the menu and work ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)). A second car probably has it too, and all that was tried works there ([discussion 5](https://github.com/cars-done/myEVO4Apps/discussions/5)) |
| 0.3.1 beta | No report on this version itself. With six or more of the eight apps that talk with the car, they may be missing in the menu: 0.3.2 is for that |
| 0.3 beta | Tested in a car, with the faults that 0.3.1 is for ([discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6)). In a second car the five apps for diesels were not in the menu, because together they are too large for iDrive ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)) |
| 0.2.3 beta | No report on this version itself. Its fix for the missing values works in 0.3 ([discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6)) |
| 0.2.2 beta | One report from a car: page width and menu are right, values still missing ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)) |
| 0.2.1 beta | One report from a car, with the faults that 0.2.2 is for ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)) |
| 0.2 beta | Car tested |
| 0.1 beta | Car tested |

## 0.5.5 beta

Seen in a car since: Snow and rain comes back about 5 seconds after reverse gear, in the F31 that reported it ([discussion 12](https://github.com/cars-done/myEVO4Apps/discussions/12)). The other two points were tested on a PC only so far. Both reports came with logs, which show the causes.

- **Snow and rain comes back after reverse gear** ([discussion 12](https://github.com/cars-done/myEVO4Apps/discussions/12)). That car goes on reporting its parking sensors for a while when the gear is in P again, and the app took it for the parking view. In P this no longer counts after 3 seconds. Reverse gear and the cameras hide it at once as before, and so does a parking view that is opened in P
- **Injection and Battery with the newer petrol engine units:** the unit of a 340xi with a B58 refuses the numbers for rail pressure, its target and the alternator's current ([discussion 2](https://github.com/cars-done/myEVO4Apps/discussions/2)). BMW's description has the same values under other numbers, and these are now asked for if the first ones are refused. Whether the car answers to them is not known yet
- **A page no longer stays blank for half a minute** if the car says "not now" just when it is opened. The values are asked for again after a second. This was seen on Battery in the same car, and can happen on Turbo, Injection, Battery and Gearbox oil

## 0.5.4 beta

Seen in cars since: the installer connects again ([issue 11](https://github.com/cars-done/myEVO4Apps/issues/11)), and the apps that were tried work in an F31 with a B47 ([discussion 12](https://github.com/cars-done/myEVO4Apps/discussions/12)). Known, and corrected in 0.5.5 beta: with a B58 rail pressure and the alternator's current stay blank ([discussion 2](https://github.com/cars-done/myEVO4Apps/discussions/2)), and Snow and rain can stay hidden after reverse gear. The apps themselves are the same as in 0.5.3 beta.

- **Connect tries the address in the window straight away**, as in 0.2 beta. Since 0.2.1 it first waited until the search had found the head unit. If the search found nothing, it looked as if the installer did not connect, although the head unit could be reached. That was reported in [issue 11](https://github.com/cars-done/myEVO4Apps/issues/11), and 0.5.4 works there
- If nobody answers at that address, the installer says so, goes on looking, and connects by itself as soon as it has found the head unit. Why the search finds nothing in some cars is not known yet

## 0.5.3 beta

Seen in a car since, with 0.5.4: the installer now says "No xDrive found" in the car without it ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)). The apps themselves are the same as in 0.5.2 beta.

- **The installer showed xDrive for a car without it** ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)). Most likely the car answers "refused" for a part that it does not have, and the installer took that for an answer of the part. Now only a part that tells its type number counts. The same for the gearbox
- If a part refuses in another way, the installer says "Not known" instead of guessing
- **Save logs** also shows such a refusal, so a log can tell if this was the cause

## 0.5.2 beta

Tested on a PC only so far, not in a car.

- **Diesel particulate filter can ask the car for a burn-off**, with the flame at the side of its page, for N47, N57, B37, B47 and B57. The first press says what it means, the second one asks the engine unit, in the same way as BMW's own workshop function. The unit then starts it itself on the next drive, when it is warm enough: 30 minutes, steadily, above 60 km/h. Only standing, only after the connection test has passed, and not if the car has locked it. The page shows whether the car has accepted it, and then whether it burns and is completed. It cannot be taken back here ([discussion 10](https://github.com/cars-done/myEVO4Apps/discussions/10))
- **The page also says when the car itself has asked for a burn-off** and waits for the right moment
- **Known, not corrected yet:** the installer can show xDrive for a car without it. Do not install the xDrive app in such a car

## 0.5.1 beta

Tested on a PC only so far, not in a car. The apps themselves are the same as in 0.5 beta.

- **The installer shows which car it is connected to:** the head unit's software, the engine, the gearbox, and whether it has xDrive. Apps that do not fit are marked, such as Diesel particulate filter in a petrol car. You can still choose them, in case the installer is wrong. It only reads the type numbers of four control units, no VIN, and needs the ignition on. Some engines share a control unit, so it can only tell the group, such as B38, B48 or B58
- **Save logs** adds these type numbers to the zip

## 0.5 beta

Tested on a PC only so far, not in a car.

- **Turbo** and **Battery** now also work with petrol engines: B38, B48, B58, N13, N20, N55, S55, later N63 and S63. With petrol, Turbo shows how far the boost valve is driven instead of the turbo speed, which these engines do not tell. Some values are missing on some of them, such as the air after the intercooler on the first N55, N13, S55, N63 and S63
- **Gearbox oil** now works with every engine that the app knows, if the car has an automatic gearbox that it knows. The gearbox tells its temperature and its converter clutch itself
- **The numbers follow the car faster.** Older diesels such as the N47, N57 and B47 in the F-series were asked three questions for each value, and only about three values arrived in a second. Now all values of a page go into one list in the engine unit, and one question reads them all: up to about ten times a second. A unit that does not take such a list is asked as before. With all other engines the pause between two questions is shorter. The pages, Car Info too, are drawn ten times a second instead of five

## 0.4 beta

Mostly wishes of the owners in [discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6). Seen in a car since ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)): the average fuel consumption, which is the same as in the instrument cluster, the new turbo speed, and the outside and fuel temperature. Not seen in a car yet: Injection with petrol engines, and the oil and the converter clutch from the gearbox itself.

- **Car Info** has a third page, **Fuel consumption**: the two averages of the car's on-board computer, in the unit that the car is set to, for petrol and diesel. What the car uses at this moment is not shown: iDrive has a number for it, but it is not known what it counts. It is written into the log, so a log from a car can tell
- **Turbo**: the speed is in thousands of rpm, such as 152.6. That is easier to read
- **Injection** now also works with petrol engines: B38, B48, B58, N13, N20, N55, S55, later N63 and S63. It shows rail pressure and its target, injected quantity, fuel temperature, lambda and its target, and the mixture correction, now and learned. The first N55 has no quantity
- **Injection** of diesels: fuel temperature
- **Battery**: outside temperature
- **Gearbox oil**: the temperature comes from the gearbox itself, if it is one that the app knows, else from the engine unit as before. New is the converter clutch: open, slipping or locked
- The connection test also reads these two values of the gearbox, for the log. It has to pass again after the update

## 0.3.2 beta

- **Apps that were installed, but not in the menu** ([discussion 7](https://github.com/cars-done/myEVO4Apps/discussions/7)). iDrive refuses a plug-in whose page file has more than 120000 bytes, and does not say so. The eight apps that talk with the car share one: with 0.3 five apps for diesels together were too many, with 0.3.1 some choices of six or more. Now all eight fit, and the build stops if they do not. Seen in a car: they are in the menu

## 0.3.1 beta

Corrects what the first car with 0.3 showed ([discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6)). All of it is in 0.3.2 too. That car has not confirmed the corrections yet.

- **Every line of the connection test can be reached.** iDrive scrolls only as far as something can be selected, and below **Start** nothing could. The same for the last lines of Car Info and Snow and rain
- **Injection is shown completely.** The page had more parts than iDrive draws, so it left out the last ones. Now each page has fewer, and the build stops if one has too many
- **Cylinders 5 and 6 are only there with six cylinders**, instead of a point without a number
- **Battery: a minus now means that the battery is being discharged.** It was the other way round
- **Correction for each cylinder**: if the engine unit keeps all of them at 0, the app now also asks for the values that the engine has learned. Only a car can show whether they are the right ones
- **Load of the alternator**: a better value where the engine unit has it. A 0 while the alternator gives current is shown as a dash
- **Larger text and numbers** on Turbo, Injection, Battery, Gearbox oil and Diesel particulate filter

## 0.3 beta

Tested in a car: the four new apps and Car Info show their values there ([discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6)).

- **Four new apps for diesels** (N47, N57, B37, B47, B57), asked for in [discussion 2](https://github.com/cars-done/myEVO4Apps/discussions/2). They only read, and each has its own entry:
  - **Turbo**: boost and its target, turbo speed, air mass, intake air, air after the intercooler
  - **Injection**: rail pressure and its target, quantity, correction for each cylinder
  - **Battery**: voltage, current, temperature, alternator
  - **Gearbox oil**: its temperature, if the gearbox tells it to the engine unit
- The installer shows the apps in two columns
- A page for diesels no longer fills the log within minutes, so that what comes later is in it too

## 0.2.3 beta

Its fix works in a car, seen with 0.3 ([discussion 6](https://github.com/cars-done/myEVO4Apps/discussions/6)).

- **Car Info and Diesel particulate filter showed no values, not even dashes, also with 0.2.2.** Found with the logs of discussion 7: the app sent its pictures, but to a kind of place in which iDrive drops them. Now it is the kind that BMW's own menus use
- The same for the pictures that show the state in Exhaust flap and Engine tuning, and for the map number

## 0.2.2 beta

From the first report of a car owner (discussion 7):

- **Car Info and Diesel particulate filter showed no values, not even dashes.** Every place is now made visible before it gets its picture. This was not the cause: see 0.2.3
- **The same pages were shifted to the right and cut off.** They are drawn anew and fit beside the button at the side
- **Apps that were not chosen were still in the menu, without an icon.** Now the installer leaves them out completely. To clean up, run the installer once more with your choice
- Tuned engine is now called **Engine tuning**
- "Save logs" also tells when a page was closed and how many pictures it was sent

## 0.2.1 beta

**New: the installer connects by itself.** Type the password and press Connect at any time: it finds the head unit's IP address on the cable and connects as soon as it is there. If the head unit does not
answer any more, for example with the cable in another car, it searches again. An address that you typed is never changed, and a wrong password is never tried twice by itself.

Faults found by reading the whole source again:

- **Exhaust flap with an MHD tune:** if the engine said "not now", the command was sent again several times a second. Now every 5 seconds, as with the others
- **Exhaust flap with an MHD tune:** if the connection broke or the program crashed, the flap could stay as it was, although the page said that the car decides. Now it is given back as soon as the car can be reached, and until then the page shows how it is held
- **"Close" is let go above 4000 rpm in every case**, also if a control unit has just said "not now"
- **Connection test:** if it failed after it had passed before, the old result could come back. Now the last test counts
- Car Info: a steady value could turn into a dash
- Installation by hand: a folder of the same name that is not from this project is left alone
- The installer: after Snow and rain alone it no longer speaks of the connection test, and it shows beside an app that it has switched itself off
- The two programs leave nothing behind in the head unit's list of processes when they end

## 0.2 beta

- **Every app has its own entry** under Vehicle information: Car Info, Exhaust flap, xDrive, Tuned engine and Diesel particulate filter. The entry Car Control is gone
- **The connection test is in each of the four apps that talk with the car**: the first line of the page, or the button at the side of the filter page. Passed in one, it counts for all
- The first line of a page says whether the car is connected and whether the test has passed. The filter page says so when there is no connection
- **New: Snow and rain**, an entry with an on/off switch. Snow or rain falls over iDrive's pages until it is switched off. Snow, rain or automatic, three strengths. Hidden in reverse gear, with the
  parking view and cameras, over Android Auto and CarPlay, and while driving unless you choose otherwise. It sends nothing to the car
- The installer: each app is switched on and off by itself. An update from 0.1 keeps the apps you had chosen, the kind of flap and the tune
- What is sent to the car is the same as in 0.1

## 0.1 beta

The first version.

- **Car Info**, an entry under Vehicle information: engine speed, speed, torque, coolant and oil temperature, as dials or bars, for petrol and diesel. It only reads
- **Car Control**, a second entry, with exhaust flap, xDrive, tuned engine (MHD, BM3, MGFlasher), diesel particulate filter and a connection test. It only reads until the connection test has
  passed in that car
- **The Windows installer**: choose the apps, install, update, remove, save the logs
- A zip for an installation by hand
