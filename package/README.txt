MYEVO4APPS 0.1 BETA: TEST PACKAGE WITH CAR INFO AND CAR CONTROL
For the BMW NBT Evo with iDrive 4. Two new entries in the menu "Vehicle information".

PLEASE READ THIS FIRST
  Nobody has run these programs in a car yet. You are among the first. So far they were only tested on a PC.
  Car Info only reads values. Car Control can change something in the car: exhaust flap, all-wheel drive, engine map.
  Do not test Car Control if you cannot do without the car, or if you cannot read and clear its fault memory.
  You need root access over SSH; this package does not open it. Use it at your own risk.

  Built in for safety:
  - Car Control is hidden until you switch it on.
  - It only reads until its connection test has passed in your car.
  - Each press is carried out once. The flap goes back to the car when the engine stops or the program ends.
  - An entry that takes iDrive down at its start switches itself off.
  - Nothing is coded or flashed, no fault is deleted, no VIN is asked for.

WHICH CARS
  Car Info         every NBT Evo with iDrive 4
  Exhaust flap     B38, B48, B58, N20, N54, N55, S55, N63, S63, N74. Not: diesels, N13, N52
  xDrive           engine lengthwise and automatic gearbox. Not: X1, 2 Series Active Tourer, MINI, manual gearboxes
  Tuned engine     only with a tune of MHD, BM3 or MGFlasher in the car. BM3 only B38, B48, B58. Not: diesels, engines with two control units
  Diesel filter    N47, N57, B37, B47, B57. Only reads

INSTALL BY HAND (Windows: in Git Bash)
  Easier: the Windows installer from the same page. There you choose the apps, and you do not need this package.

  Car parked outdoors, gear in P, ignition on, with a battery charger if you have one.

  1. Log in once and leave this window open. ADDRESS is the head unit's IP address, usually 169.254.199.99:

     ssh -M -N -S /tmp/nbt.sock -o ServerAliveInterval=15 -o HostKeyAlgorithms=+ssh-rsa -m hmac-sha1 root@ADDRESS

  2. In a second window, in this folder. The first line is only needed for another address than the usual one:

     export HOST=root@ADDRESS
     ./car-apps.sh check
     ./car-apps.sh install

     "check" only reads. "install" copies the files, reads each one back and compares it.

  3. Restart the head unit the way you normally do. Never use /sbin/shutdown on it.
     After a restart you have to log in again (step 1).

TEST 1: CAR INFO (only reads)
  Standing, gear in P, engine running.
  1. "Vehicle information" has the entry "Car Info". Android Auto and Apple CarPlay still work, if you have them.
  2. Performance: take a photo of the whole screen. Is anything cut off or in the wrong place? See the folder "pictures".
  3. Which values show a number, which a dash? Press the throttle lightly: do they follow quickly? Does anything flicker?
  4. Switch iDrive's split screen on and off. Press the controller: the second page with bars comes. Photos of both.
  5. Leave the page open for 10 minutes. Is iDrive as quick as before? Does the camera still come in reverse gear?

  If something is wrong here: save the logs and stop.

TEST 2: CAR CONTROL, ONLY LOOKING (nothing is changed)
  1. ./car-apps.sh control-on, then restart the head unit.
  2. "Vehicle information" has "Car Control". Open it, engine running. What does the first line say after 10 seconds? Which engine?
     Take a photo of every page: is a picture on the right in its place, and does it cover any text?
  3. Connection test > Start. Take a photo of the result.
  4. Diesel: open "Diesel particulate filter". Do the values make sense?
  5. Save the logs (see below) before the next restart.

  IF THE RESULT IS NOT "PASSED", STOP HERE and send photo and logs. That helps just as much: whether iDrive 4 reaches the
  control units at all is the biggest open question. Also if it has passed: best send this first and wait for an answer before test 3.

TEST 3: CAR CONTROL, CHANGING SOMETHING
  Only after "passed", and only what your car has. Outdoors, standing, gear in P, parking brake on, engine running.
  After each step: any warning in the instrument cluster? If yes, stop.

  Exhaust flap
  1. Open, wait 30 seconds, Close, wait 30 seconds, Automatic. Does the sound change? Is "Open" really the louder one?
     On engines with a vacuum flap (N54, N55, N20, N63, S63, N74) the two may be the wrong way round.
  2. Later N55, N20, N63TU, S63TU: if nothing happens, switch "Flap type" while on Automatic and repeat.
  3. Close, then engine off and on: the car must have its flap back.

  xDrive (only if lines 5 to 7 of the connection test say OK)
  4. "Rear-wheel drive", twice. What do "Now" and "Last action" say?
  5. "All-wheel drive". What do they say now?
     REAR-WHEEL DRIVE MEANS LESS GRIP, and stability control may do less. Always go back to all-wheel drive before you drive on
     public roads. If "Now" does not say all-wheel drive again: press it once more. Still not: engine off, lock the car, wait
     10 minutes, look again and tell us. Until then drive only on dry roads and with great care.

  Tuned engine (only with that tune in the car)
  6. Choose your tune. BM3: does "Map" show the right number before you press anything?
  7. Map 1, then another one. Does the tuner's own app show the same map? Then go back to your usual map.
  8. Max. cooling on and off: do you hear the fan?

  Never use these pages while you drive yourself. Afterwards read the fault memory.

SAVE THE LOGS (before a restart: they are empty after it)
     ./car-apps.sh logs

WHAT TO SEND (on https://github.com/cars-done/myEVO4Apps)
  - Car model, engine, petrol or diesel, and which tune if there is one
  - The folder with the logs. The programs write no VIN into them; please look through them all the same before you post them
  - The photos, without your number plate or VIN
  - For each step: worked, did not work, not tried. New entries in the fault memory

IF SOMETHING GOES WRONG
  No entry after the restart     ./car-apps.sh logs, then ./car-apps.sh retry and restart. Still none: send the logs
  Switch one entry off           ./car-apps.sh control-off  or  ./car-apps.sh info-off, then restart
  Take everything away           ./car-apps.sh remove, then restart. Before it, set flap, drive and map back to normal in Car Control

SOURCE AND LICENCES
  The source is on https://github.com/cars-done/myEVO4Apps. Free for noncommercial use: see NOTICE.txt and LICENSE.md.

Kordoff @ Cars Done, https://cars-done.com
