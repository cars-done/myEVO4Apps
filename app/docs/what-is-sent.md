# What the apps send to the car

Car Info and Snow and rain send nothing. This is about Exhaust flap, xDrive, Engine tuning, Diesel particulate filter, Turbo, Injection, Battery and Gearbox oil.

`mayAsk` in [units.hpp](../car-control/src/units.hpp) is the list of all that can be sent. Everything else is stopped there. Before the connection test has passed, only reading requests get through.

Unit 12 is the engine, 29 the brakes (DSC), 19 the transfer case, 18 the gearbox (hexadecimal). The messages are UDS diagnostic requests.

| Function | Message | Conditions |
|---|---|---|
| Flap, B38 / B48 / B58 | `2F 60FD 03 03E8` open (10 %), `2328` closed (90 %), `2F 60FD 00` back | engine running |
| Flap, electric: S55, N55 (later), N20, N63TU, S63TU | `2F 60FD 03 199A 0A FF` open, `E666` closed: the same 10 and 90 %, other scale | as above |
| Flap, vacuum: N55, N20, N54, N63, S63, N74 | `2F 60C1 03 FF 00/01 0A` (`FF` more on the later units), `2F 60C1 00` back | as above |
| Active sound (B38 / B48 / B58) | `2E 5FFD 00/01`, read back | |
| xDrive | `2E DBE1 00/01` to the brake unit, then read back there and in the transfer case | P, 0 km/h, 400 to 2000 rpm, known units, no protection active; "off" needs two presses |
| MHD | `2F 01 map`, `2F 02 flap`, `2F 03 cooling` | map: standing |
| MGFlasher | `2E 6945 / 6946 / 6947` with a check sum: map, burbles, cooling | map, burbles: standing |
| BM3 | `3E 14 address 02 map 01`, read back | B38, B48 and B58 only, standing, ROM in the list, the present map is a sensible value |
| Diesel filter, Turbo, Injection, Battery, Gearbox oil | only `22`, or on older diesels a reading list (`2C`, `22 F303`) with the values of the page that is open. Gearbox oil also asks the gearbox: `22 F150`, `22 DA12`, `22 DA22` | |
| The installer, after Connect | `22 F150` to the engine, gearbox, transfer case and brakes: the number of their type. No VIN | each at most twice |

The engine forgets a flap command after 20 s, so it is repeated every 12 s. "Closed" is let go above 4000 rpm and taken again below 3500. Without the engine running, without
answers, or when the program ends or is killed, the car has its flap back. MHD's own flap command probably does not lapse: if it could not be taken back (`2F 02 00`), that is sent again when the car can be
reached, also by the next start of the program. If the engine says "not now", a flap command is asked again every 5 s, for a minute at most.

After switching xDrive the brake unit may store faults (480684, 48097D). What it does after the next start of the car is not known yet: look at the page.

Left out on purpose: BM3 burbles (that would write a table of ignition values into the engine unit), MGFlasher's valet mode (could leave the car limited), starting a filter
burn-off, deleting faults, and the flap of diesels, N13 and N52 (it belongs to the exhaust control).

The way to the units goes through the car's MOST network. A second way, by Ethernet, is only used if a file `gateway` with the gateway's address is in the entry's folder.
