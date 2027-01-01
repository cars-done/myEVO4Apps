# Installing

There are two ways: **A, the Windows installer**, or **B, by hand**, with the zip from the release. In A you choose the apps; B puts all of them on the head unit.

## Before you start

- **NBT Evo with iDrive 4.** For other head units see the [README](README.md#is-it-for-my-car).
- **Root access over SSH** has to be open on the head unit. This project does not open it for you.
- A laptop and an **ENET cable** (Ethernet to the car's OBD socket).
- Park the car, gear in P, ignition on, with a battery charger if you have one.
- Know who can restore the head unit if something goes wrong. This is a beta. It is car tested, but not with every app, engine and software: [reports from owners](README.md#reports).

Nothing of BMW's is changed. Everything goes into three new folders in iDrive's writable data: `/var/opt/hmi/data/rw/Plugins/NbtCarInfo4`, `.../NbtCarControl4` and `.../NbtSnowRain4`.

**Never run `/sbin/shutdown` on the head unit.** It can lock it until the car battery is disconnected.

## A. With the Windows installer

1. Download the installer from the [Releases](../../releases) page. Compare its SHA-256 with the one on that page:

   ```powershell
   Get-FileHash .\myEVO4Apps-Installer-0.5.1-beta.exe
   ```

2. Start it. It is not signed, so Windows warns you: *More info*, then *Run anyway*.
3. Connect the laptop to the car with the ENET cable.
4. Type the head unit's root password and press Enter or **Connect**. You need not wait: the installer looks for the head unit on the cable, fills in its IP address (`169.254.199.99` is the usual one)
   and connects as soon as it has found it. That only reads. It shows what is installed, which engine and gearbox the car has (ignition on), and which apps do not fit it. The full search takes about a minute. If the head unit does not answer any more, for example because the
   cable is in another car now, it searches again. You can also type the address: then it is not changed any more.
5. **Switch on the apps you want** and press **Install / Update**. It says what will be new, updated or removed, and asks before it changes anything.
6. The installer copies the files next to the old ones, reads every one back, and only then switches over.
7. Say yes to the restart when the car is parked. The screen goes dark for about a minute.

An update works the same way. Your choices in the car are kept; after an update that brings a new program for the car, the connection test has to pass again.

**From 0.1 to 0.2:** the entry Car Control goes away. The apps that you had chosen in it now have an entry each. Snow and rain is new: switch it on in the installer if you want it.

## B. By hand

For people who are at home on a command line. Take `myEVO4Apps-0.5.1-beta-test.zip` from the [Releases](../../releases) page and unpack it, or make it yourself ([BUILDING.md](BUILDING.md)). Everything runs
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

`check` only reads. `install` copies the files, reads each one back and compares it. At first only Car Info and Snow and rain are shown. `./car-apps.sh control-on` shows the other eight apps, always all of them: to choose single ones, use the installer.

**3. Restart** the head unit the way you normally do. iDrive reads new menu entries only when it starts.

`./car-apps.sh` alone lists everything that it can do.

## First use

1. Open **Vehicle information**.
2. **Car Info** shows values at once, with the engine running.
3. **Snow and rain** has a switch at the top of its page. It is off at first. Try reverse gear right after you have switched it on: the camera has to be free of it.
4. In the other apps start with the **connection test**: it is behind the first line, in the apps that only read behind the button at the side. Nothing can be changed in the car before it has passed.
5. Then go through [TESTING.md](TESTING.md), as far as you like. We would love to hear how it went.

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

Each app begins its log when iDrive starts with it. **Look through them before you post them.** How to report: [CONTRIBUTING.md](CONTRIBUTING.md).
