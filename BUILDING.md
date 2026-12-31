# Building

The build runs in **Git Bash on Windows**, the tests in **WSL** and on Windows.

## 1. What you need

- **Git for Windows** and **Python 3** with Pillow
- **QNX SDP 6.5** for Windows in `C:\QNX650` (another place: set `QNX650`), under your own licence. Its ARM compiler and headers are
  enough; the ARM target libraries are not needed
- WSL with `g++`, for the tests
- **Libraries from your own head unit**, see 2

## 2. Libraries from your head unit

They belong to BMW, QNX and others, so they are not in this repository. Do not publish them or add them to a commit. Copy these files into the folder `unit-libs` (Git ignores it):
`libc.so.3`, `libsocket.so.3`, `libstdc++.so.6`, `libm.so.2`, `libscreen.so.1`, and from `/opt/hmi/ID4/lib` `libAppFramework.A.so` and `libCoreFramework.A.so`.

## 3. Build

From the folder of this file:

```sh
export CARLIBS="$(cygpath -m "$PWD/unit-libs")"
sh app/car-info/build.sh app/car-info/out
sh app/car-control/build.sh app/car-control/out
sh app/snow-rain/build.sh app/snow-rain/out
python app/package/make_zip.py                          # app/package/out/myEVO4Apps-0.2.1-beta-test.zip
```

`out` is ignored by Git.

## 4. Tests

They need no car:

```sh
sh app/car-info/tests/run.sh app/car-info/out           # app against a stand-in for iDrive, pages as pictures in out/preview
sh app/car-control/tests/run.sh app/car-control/out     # logic on pretend cars, app, program, pages; about a minute
sh app/snow-rain/tests/run.sh app/snow-rain/out         # drawing, rules, app, and the real program on a pretend screen and car
bash app/package/tests/run.sh                           # car-apps.sh on a pretend head unit
```

## 5. The Windows installer

After the builds ([more](installer/README.md)):

```sh
pip install -r installer/requirements.txt
python installer/make_package.py
bash installer/tests/run.sh                             # on a pretend head unit; opens its window for a moment
powershell -ExecutionPolicy Bypass -File installer/build.ps1
```

The programs are covered by the licences in [NOTICE.md](NOTICE.md). What is in which folder: [the source](app/README.md).
