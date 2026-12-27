<h1 align="center">Kindle Desk</h1>

<p align="center">
  <img src="images/readme-v38/badges.svg" alt="v38 trial · PW3 Wi-Fi · MIT for original code">
</p>

<p align="center">After about nine years on the shelf, my Kindle now doubles as a desk clock.</p>

<p align="center">
  <img src="images/readme-v38/morning.svg" alt="Illustration of a white Kindle on a desk at sunrise, with a plant, books and coffee">
</p>

<p align="center">
  <a href="#the-kindle-i-used">Device</a> ·
  <a href="#five-daily-tools">Tools</a> ·
  <a href="#download-and-install">Install</a> ·
  <a href="#development">Code</a> ·
  <a href="README.md">简体中文</a>
</p>

## The Kindle I used

| Item | Reference device |
| :--- | :--- |
| Model | White **Kindle Paperwhite 3 (PW3) Wi-Fi**, 2015 model |
| Generation | Third Paperwhite, seventh Kindle generation |
| Screen | 6-inch E Ink touchscreen, 300 ppi, 16 gray levels and a built-in front light |
| Display | Measured at 1072 × 1448 px in portrait. The app uses a 1448 × 1072 canvas in both landscape orientations. |
| Body | 169 × 117 × 9.1 mm, about 215&nbsp;g |
| Storage | 4 GB nominal. This unit exposes a 3.04 GiB FAT32 volume over USB. |
| I/O | Wi-Fi 802.11 b/g/n and USB 2.0 Micro-B |
| Firmware | **5.16.2.1.1**, build `409747 002` |
| Setup | Registered and jailbroken, with an existing script launcher in the original library |
| App | **daily-v38**. Open 日用工具 (Daily Tools) in the library. Rotate or exit from the top right. The interface is in Chinese. |

**Reading still works.** After installing the tools, I tested importing books and opening them from the original library. The home screen, library and reading interface kept their familiar layout.

See [page 47 of the product guide](https://d1ergij2b6wmg5.cloudfront.net/EC/Kindle_User_Guide_EN-US.pdf#page=47) for the published physical, display, storage and connectivity specifications. [Device measurements](docs/device.md) · [Registration and other models](docs/compatibility.md)

## Five daily tools

![Calendar clock in clear weather and all five shortcuts](images/readme-v38/overview.webp)

- **Desk clock** · Pick one of nine faces, four numeral styles and a 12- or 24-hour clock. Check the date, weather, daylight or time abroad.
- **Focus timer** · Count up, set a countdown or start a Pomodoro with adjustable breaks.
- **Daily notes** · Write tasks with offline Pinyin, import them via USB or send them from a phone. Move unfinished items and track target dates.
- **Illustrated guide** · Read eight chapters with 47 topics in the original Kindle reader.
- **AI news** · Read five trending AIHOT stories, a daily edition and summaries. Scan to open sources.

![Clock faces, Pomodoro timer and notes calendar](images/readme-v38/tools.webp)

[Usage in Chinese](docs/usage.md) · [Full-size screenshots](images/daily-v38) · [Image sources](docs/verification.md#核对-v38-readme-图片)

## Download and install

Just looking around? Extract the trial on a computer and open `PC/guide.html`. No Kindle connection is needed.

> **PW3 Wi-Fi trial only**
>
> Only one Paperwhite 3 upgrade has been observed. Back up books, progress and settings first. Check for **5.16.2.1.1 (409747 002)** and a working native script launcher. Do not install on other devices or firmware.

[Installation and recovery](docs/install.md#english) · [v38 trial and checksums](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) · [Known limits](docs/release.md)

The manual trial is intended for a first installation. It includes no firmware, jailbreak or launcher. Read the recovery notes before touching an existing installation.

## Everyday use

**Desk clock** · Rain and snow appear on the full calendar and analog faces. Clear weather, cached readings or switching off scenes restore the regular layout.

![Thunderstorm in landscape and snow in portrait](images/readme-v38/weather.webp)

<details>
<summary>How do weather previews, travel and target dates work?</summary>

Tap the same condition twice in offline preview to change the scene. Previews leave real readings intact. Fresh installations enable scenes by default. Upgrades keep preferences. Icons have a separate switch. Online weather remains opt-in.

Look up 613 cities across 72 countries and regions offline. IP location is off by default. Birthdays can keep a calendar date. Flights can keep an exact instant across time zones. The app leaves the system clock unchanged.

</details>

**AI news** · Connect to Wi-Fi for [AIHOT trends](https://aihot.news/hot) and daily editions. Tap a title to read the summary or scan the QR code on a phone.

![Portrait shortcuts, five sample stories and a summary](images/readme-v38/news.webp)

<details>
<summary>How often does news update? Do I need my own model key?</summary>

The reader shows the top five in source order. Retry if an item is missing. The daily edition is published at 08:00 Beijing time. QR codes are created locally and open on the phone. No inbound access to the reader is required.

No personal model key is needed. Network and battery use still apply. Publishers may require a subscription. [News and caching](docs/ai-news.md) · [API access](https://aihot.news/agent?tab=api) · [Terms](https://aihot.news/terms) · [Privacy](https://aihot.news/privacy)

</details>

**Offline use and privacy** · The clock, timer, notes and guide work offline. Weather updates, online city search and fresh news need internet access. Phone transfers use plain HTTP. Allow temporary access only on a trusted network and avoid sensitive data. USB import is also available.

## Development

All five v38 tools are open source. Start with the [native application](native), [launch scripts](device), [build tools](tools) and [tests](tests). The repository includes offline data, font subsets and guide sources.

| Goal | Documentation |
|---|---|
| Build and test | [Build instructions](docs/build.md#english) · [Verification](docs/verification.md) · [Design](docs/design.md) |
| Port to another device | [Device profile](docs/device.md) · [JSON](docs/device.json) · [Compatibility](docs/compatibility.md) · [Contributing](CONTRIBUTING.md#english) |
| Explore the implementation | [ARM probe and touch tests](docs/development.md) · [Field notes](docs/field-notes.md) · [AI context](AI_CONTEXT.md) |
| Maintain an installation | [Troubleshooting](docs/troubleshooting.md) · [Storage and archived builds](docs/storage.md#english) · [Read-only report](tools/storage_report.py) |

<details>
<summary>Development environment and porting notes</summary>

The owner had installed WinterBreak2 on this unit. The native X11 application sees an 8-bit StaticGray window. The app transforms drawing and touch coordinates together when rotating, leaving the system reader orientation unchanged.

The project uses Zig 0.14.1 to build a static ARM EABI5 soft-float executable. The emulator CPU setting does not establish the hardware CPU model. Other devices and firmware versions need a fresh check.

Check the exact model, firmware and launcher before choosing a development path. Registration requirements vary by setup. On an unregistered device, start with supported document features or use the desktop examples. On a small or entry-level screen, prioritize text and pagination. On a large or high-end model, recheck the drawing area, input, sleep and refresh behavior. Android e-readers need a platform-specific client. A closed platform may only support a static document.

Static pages are easy to read in daylight and inexpensive to maintain on [E Ink](https://www.eink.com/tech/detail/Benefits). Front lighting, networking and redrawing still use power. This PW3 has a grayscale panel with refresh lag and ghosting. Keep long text entry on a phone or PC. Use a separate alarm for critical reminders and back up notes.

</details>

<details>
<summary>Lessons from development and upgrades</summary>

A launcher can exit cleanly before a book opens. Check the foreground transition separately. Test rotation by transforming each corner forward and back. Distinguish outgoing weather requests, incoming phone transfers and QR links opened directly on the phone.

A static ARM application uses C99, XCB and PlutoVG. The Kindle can operate independently of a PC. Before an upgrade, back up the current application files, library entries, books and reading records. Merge only the intended files, preserve all `.sdr` folders and verify the written files before disconnecting. Other models and firmware versions are unverified.

</details>

<details>
<summary>Image sources and verification</summary>

The desk illustration and status badges are original SVG artwork. The [four previews](images/readme-v38/manifest.json) show ten screens. The news guide uses two more. All [twelve originals](images/daily-v38/manifest.json) use fixed sample data from daily-v38. Desktop and emulated ARM runs produced identical files across 356 PNG pairs, covering 53 screen groups in all three orientations.

Device logs from v35 confirmed five trending items, four highlights in one daily edition and two successful detail requests. In v36 the four upper tool cards keep only an icon and title. The guide illustrations have been updated. Both files were installed and checked by USB readback. Device logs for v36 confirm startup, five headlines, four daily highlights, handoff to the clock and normal exit.

The public source built twice in separate working directories with matching trial ZIP hashes. All eleven payload files matched the project’s full v38 build. The v38 program, text help and illustrated guide were installed on one PW3 and read back over USB. Nine files matched the full trial. The owner opened the tools and was happy with the display. Long-term ghosting has yet to be evaluated. The clock and timer library covers on that device were older. Recovery was exercised in temporary directories. A second PW3 clean install and independent verification on another computer remain open. Other models are welcome through [community ports](CONTRIBUTING.md#english).

</details>

## License

The original material in this repository is available under the [MIT License](LICENSE). AIHOT content, third-party articles, typefaces, trademarks and datasets remain subject to their own terms. See [third-party notices](THIRD_PARTY.md). The repository excludes live news feeds, personal library contents, private notes and device logs.
