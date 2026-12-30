# Installing

There are two ways: **A, the Windows installer**, or **B, by hand**, with the zip from the release. In A you choose the apps; B puts all of them on the head unit.

## Before you start

- **NBT Evo with iDrive 4.** For other head units see the [README](README.md#is-it-for-my-car).
- **Root access over SSH** has to be open on the head unit. This project does not open it for you.
- A laptop and an **ENET cable** (Ethernet to the car's OBD socket).
- Park the car, gear in P, ignition on, with a battery charger if you have one.
- Know who can restore the head unit if something goes wrong. This is a beta, and nobody has run it in a car yet.

Nothing of BMW's is changed. Everything goes into two new folders in iDrive's writable data: `/var/opt/hmi/data/rw/Plugins/NbtCarInfo4` and `.../NbtCarControl4`.

**Never run `/sbin/shutdown` on the head unit.** It can lock it until the car battery is disconnected.

## A. With the Windows installer

1. Download the installer from the [Releases](../../releases) page. Compare its SHA-256 with the one on that page:

   ```powershell
   Get-FileHash .\myEVO4Apps-Installer-0.1-beta.exe
   ```

2. Start it. It is not signed, so Windows warns you: *More info*, then *Run anyway*.
3. Connect the laptop to the car with the ENET cable.
4. The installer looks for the head unit on the cable and fills in its IP address; `169.254.199.99` is the usual one. You can also type the address: then it is not changed any more. Type the
   head unit's root password and press **Connect**. That only reads, and shows what is installed.
5. **Switch on the apps you want** and press **Install / Update**. It says what will be new, updated or removed, and asks before it changes anything.
6. The installer copies the files next to the old ones, reads every one back, and only then switches over.
7. Say yes to the restart when the car is parked. The screen goes dark for about a minute.

An update works the same way. Your choices in the car are kept; the connection test has to pass again after an update of Car Control.

## B. By hand

For people who are at home on a command line. Take `myEVO4Apps-0.1-beta-test.zip` from the [Releases](../../releases) page and unpack it, or make it yourself ([BUILDING.md](BUILDING.md)). Everything runs
in **Git Bash**.

**1. Connect.** Log in once and leave this window open. `ADDRESS` is the head unit's IP address:

```sh
ssh -M -N -S /tmp/nbt.sock -o ServerAliveInterval=15 -o HostKeyAlgorithms=+ssh-rsa -m hmac-sha1 root@ADDRESS
```

**2. Copy.** In a second Git Bash window, in the unpacked folder. The first line is only needed for another address than the usual one:

```sh
export HOST=root@ADDRESS
./car-apps.sh check
./car-apps.sh install
```

`check` only reads. `install` copies the files, reads each one back and compares it. Car Control stays hidden until `./car-apps.sh control-on`.

**3. Restart** the head unit the way you normally do. iDrive reads new menu entries only when it starts.

`./car-apps.sh` alone lists everything that it can do.

## First use

1. Open **Vehicle information**.
2. **Car Info** shows values at once, with the engine running.
3. In **Car Control** start with the **Connection test**. Nothing can be changed in the car before it has passed.
4. Then go through [TESTING.md](TESTING.md), as far as you like. We would love to hear how it went.

What every page does: [README](README.md#usage).

## Uninstall

First set the exhaust flap to **Automatic** and xDrive to **All-wheel drive**.

**With the installer:** press **Remove all**. To take away single apps, switch them off and press **Install / Update**.

**By hand:** `./car-apps.sh remove`

The entries are gone after the next restart of the head unit.

## If something does not work

The table is in the [README](README.md#troubleshooting).

### Save the logs

**Before you restart the head unit:** the logs are in its memory and empty after a restart. SSH has to be open. If yours closes with every restart, open it again without another restart.

**With the installer:** press **Save logs**. It takes out passwords, addresses and the VIN as far as it knows them.

**By hand:** `./car-apps.sh logs`

There are no logs until one of the pages was opened. **Look through them before you post them.** How to report: [CONTRIBUTING.md](CONTRIBUTING.md).
