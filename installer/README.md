# The Windows installer

Puts the chosen apps on an NBT Evo with iDrive 4, over the ENET cable, and takes them away again. Version 0.5.2 beta. Used on cars by the owners who report on GitHub, and on a pretend head unit in its tests.

| File | What |
|---|---|
| `app.py` | The window, and the command line |
| `finder.py` | Finds the head unit's IP address on the cable. `app.py` connects as soon as it is found and the password is there |
| `headunit.py` | Everything that happens on the head unit. `APPS` is the list of apps that can be chosen. `detect` asks the car for its engine and gearbox |
| `make_package.py` | Collects the built entries into `out/package` |
| `make_icons.py` | Draws the pictures beside the apps. Only needed after a change |
| `build.ps1` | Makes the exe |
| `tests/run.sh` | All tests, about a minute. The pretend head unit is a real SSH server whose commands run in a folder on your PC |

## Run it from the source

Build the apps first ([BUILDING.md](../BUILDING.md)). Then, in this folder:

```powershell
pip install -r requirements.txt
```
```powershell
python make_package.py
```
```powershell
python app.py
```

Without a window: `python app.py check`, `install --apps info,flap`, `logs`, `restart` or `uninstall`, with `--host` for an address of your own. `check` only reads.

Make the exe, after `make_package.py`:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

## What it does on the head unit

1. It checks that this is an NBT Evo with iDrive 4 and that there is room. If not, it stops and has changed nothing
2. After Connect it asks the car which engine and gearbox it has: our program `nbt-car-control` runs once from the head unit's RAM, only reads, and is removed again. Apps that do not fit are marked, but not locked. Without an answer everything works as usual
3. It says what will be new, updated or removed, and asks. Without a yes nothing is changed
4. Every app has its own entry. Exhaust flap, xDrive, engine tuning and the five apps for diesels are one plug-in: from its page file goes the whole part (`pluginApp`) of each one that was not chosen
5. It copies the new files next to the old ones and reads each one back. Only when all are right it switches over by renaming, `.manifest` last. Then it reads everything once more
6. It removes the folders of which nothing was chosen, and asks before it restarts the head unit with BMW's own `OnOffDSICommander ecureset`

Everything is in the folders `NbtCarInfo4`, `NbtCarControl4` and `NbtSnowRain4`. The file `.installed-by-nbt-aad` marks them, and a folder without it is never touched.

## Please keep

- No password in the source, in a log or in a test
- The search in `finder.py` never logs in, and never leaves the car's cable
- Nothing is written before the head unit was checked, and nothing outside the three folders but that one file in RAM. The tests watch this
- Never `/sbin/shutdown`

## Licence

[GPL-3.0-only](../LICENSE-GPL-3.0.txt); the software of others in the exe: [THIRD-PARTY-LICENSES-INSTALLER.txt](../THIRD-PARTY-LICENSES-INSTALLER.txt). The Cars Done name, the logo in `assets` and the
contact buttons (`CONTACT` in `app.py`) are for the original: if you publish your own version, use your own.
