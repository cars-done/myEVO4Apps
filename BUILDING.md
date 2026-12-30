# Building

The build runs in **Git Bash on Windows**, the tests in **WSL** and on Windows.

You need:

- **Git for Windows** and **Python 3** with Pillow
- **QNX SDP 6.5** for Windows in `C:\QNX650` (another place: set `QNX650`), under your own licence. Its ARM compiler and headers are enough
- WSL with `g++`, for the tests
- **Libraries from your own head unit** in one folder: `libc.so.3`, `libsocket.so.3`, `libstdc++.so.6`, `libm.so.2`, and from `/opt/hmi/ID4/lib` `libAppFramework.A.so` and
  `libCoreFramework.A.so`. They belong to BMW, QNX and others, so they are not in this repository. Do not publish them (Git ignores the folder `unit-libs`)

From the folder of this file:

```sh
export CARLIBS="$(cygpath -m "$PWD/unit-libs")"
sh car-info/build.sh car-info/out
sh car-control/build.sh car-control/out
sh car-info/tests/run.sh car-info/out           # entry against a stand-in for iDrive, pages as pictures in out/preview
sh car-control/tests/run.sh car-control/out     # logic on pretend cars, entry, program, pages; about a minute
python package/make_zip.py                      # package/out/myEVO4Apps-0.1-beta-test.zip
bash package/tests/run.sh                       # car-apps.sh on a pretend head unit
```

The Windows installer, after the two builds ([more](installer/README.md)):

```sh
pip install -r installer/requirements.txt
python installer/make_package.py
bash installer/tests/run.sh                     # on a pretend head unit; opens its window for a moment
powershell -ExecutionPolicy Bypass -File installer/build.ps1
```

| Folder | What |
|---|---|
| `car-info` | Car Info: the entry, and `make_pages.py` for its pages, texts and pictures |
| `car-control` | Car Control: the entry, its pages, and the program `nbt-car-control` in `src` |
| `common` | Shared with the Android Auto project: the connection to the MOST network, and helpers of the build |
| `installer` | The Windows installer, where the apps are chosen |
| `package` | The script for an installation by hand, the test guide, and what makes the zip |
