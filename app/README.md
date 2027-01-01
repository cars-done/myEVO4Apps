# The source

| Folder | What |
|---|---|
| `car-info` | Car Info: the menu entry, and `make_pages.py` for its pages, texts and pictures |
| `car-control` | Exhaust flap, xDrive, engine tuning, for diesels filter, turbo, injection, battery and gearbox oil, injection for petrol engines too: eight menu entries in one plug-in, `make_control_pages.py` for their pages, the program `nbt-car-control` in `src`, the large pictures in `art` |
| `snow-rain` | Snow and rain: the menu entry, `make_snow_rain_page.py` for its page, and the program `nbt-snow-rain` in `src` that draws |
| `common` | Shared with the Android Auto project: the connection to the MOST network, and helpers of the build |
| `package` | `car-apps.sh` for an installation by hand, its guide, and `make_zip.py` |

Each folder has its tests in `tests`. They run on a PC.

- [How it works](docs/how-it-works.md)
- [What is sent to the car](docs/what-is-sent.md)
- [Building](../BUILDING.md) and [contributing](../CONTRIBUTING.md)

The Windows installer is in [installer](../installer/README.md).
