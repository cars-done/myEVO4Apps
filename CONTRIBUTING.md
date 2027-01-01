# Contributing

Thank you for wanting to help. Nobody has reported from a car yet, so every car, engine and pair of hands makes this better. Please write in English.

## Report how it works in your car

No programming needed, and "it works" is as useful as "it does not". Go through [TESTING.md](TESTING.md) and open a [**Car report**](../../discussions/new?category=show-and-tell) in Discussions:

- the car, its engine, the tune if there is one, and the head unit software (for example `NBTevo_D15252I`)
- the result of the connection test, best with a photo
- what worked, and for what did not: the step, and what happened instead
- the logs, saved **before** the head unit was restarted ([how](INSTALL.md#save-the-logs))

**Take private things out of logs and photos first:** names, addresses, the VIN and the number plate.

If something is broken, use the form [**Bug report**](../../issues/new?template=bug-report.yml). Questions and ideas go to [Discussions](../../discussions).

## Where help is needed

| What | Why |
|---|---|
| The connection test | It passes with `NBTevo_E16382A` and `NBTevo_E16202A`. Nobody knows yet about other software. A photo of the result answers it, also if it fails |
| Vacuum flaps: N54, N55, N20, N63, S63, N74 | "Open" and "Close" may be the wrong way round |
| MHD, BM3, MGFlasher | Not tried from a head unit. MGFlasher is the least certain |
| Petrol engines: B38, B48, B58, N13, N20, N55, S55, later N63 and S63 | Whether the values of Turbo, Injection and Battery are right, and which show a dash |
| Diesels: N47, N57, B37, B47, B57 | Whether the values of the apps that only read are right, which show a dash, and whether they follow the car quickly |
| Diesels: the button for a burn-off | Not tried in a car yet: whether the engine takes it, and when it starts |
| Car Info | Which values arrive, how quickly, and whether the pictures are in their places |

[How it works](app/docs/how-it-works.md) marks everything that is still **(open)**.

## Send a change

1. For anything bigger than a small fix, open an issue first, so that two people do not do the same work.
2. Fork the repository and make a branch.
3. Make the change. One topic for each pull request.
4. Run the tests ([BUILDING.md](BUILDING.md), part 4). Add one if you can: all parts have tests that need no car.
5. Open the pull request. Say what you changed, why, and **how it was tested**. "Built and tested on a PC, not in a car" is fine, as long as it says so.

**Style**

- Write like the code around it. The compiler is old: C++ is `gnu++0x`.
- Shell scripts and commands for the car are plain `sh` with LF line ends. Many usual commands are missing there.
- Comments and texts in plain English. Say why, not only what.

## Rules for work on a car

These keep other people's cars safe. A change that breaks one of them will not be taken.

- Parked, gear in P, with a battery charger. Never test while driving; on a drive the passenger does it.
- **Whatever is sent to the car stands in one list**, `mayAsk` in `app/car-control/src/units.hpp`. A new message needs an issue first that says what it does, for which control units, and how it is known.
- Nothing is changed in the car before the connection test has passed, and nothing without a press.
- No coding, no flashing, no deleting of faults, no VIN.
- Do not change files of BMW's or the firewall.
- Never use `/sbin/shutdown` on the head unit.

## Never commit

- Libraries, programs or other files from a head unit, or from the QNX development kit
- Passwords, SSH keys, recordings of network traffic
- Logs or pictures that show a VIN, names, numbers or places

`unit-libs/` and `out/` are ignored by Git, for exactly these files.

## Licence of your contribution

Your change to a file is under that file's licence ([NOTICE.md](NOTICE.md) says which):

- **The installer:** GPL-3.0-only
- **Everything else:** PolyForm Noncommercial License 1.0.0

New files begin with an `SPDX-License-Identifier` line. By sending a change you confirm that you wrote it, or may pass it on under that licence. If you
took code from another project, say which one and name its licence.
