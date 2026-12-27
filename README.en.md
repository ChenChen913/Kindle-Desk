# Kindle Desk

[简体中文](README.md) · **English**　｜　[Usage](docs/usage.md) · [News and costs](docs/ai-news.md) · [Design](docs/design.md) · [Verification](docs/verification.md) (Chinese)

I gave my white Kindle Paperwhite 3 five new tools, including a desk clock, a focus timer and a daily planner.

**Import and read books as usual.** After jailbreaking this PW3 and installing Kindle Desk, I tested importing books and opening them from the original library. The home screen, library and reading interface still look and work the way they did before.

[**Download PW3 trial**](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) · [Install and recover](docs/install.md#english) · [Build the source](docs/build.md#english) · [Contribute a port](CONTRIBUTING.md#english)

**All five v38 tools are open source.** The repository includes the native application, launch scripts, build and test tools, offline data, font subsets and illustrated guide source. Original code is under the [MIT License](LICENSE).

> The trial requires a **PW3 Wi-Fi running 5.16.2.1.1 (409747 002)** with a working native script launcher. Back up first. Evidence comes from one device. Other models and firmware versions are untested. The package contains no system firmware, jailbreak or launcher.

**daily-v38** · Kindle Paperwhite 3 (7th generation) · Firmware 5.16.2.1.1 · 1072 × 1448 E Ink display

| Daily Tools · five entries | Clock, weather and daylight |
|:---:|:---:|
| ![Landscape tool screen](images/daily-v38/study.png) | ![Clear skies on the calendar clock, with temperature, sunrise and sunset](images/daily-v38/weather-clock.png) |

## The test device at a glance

| Item | Observed or reported |
|---|---|
| Model | 2015 Kindle Paperwhite 3, Wi-Fi variant, seventh Kindle generation |
| Time in storage | About nine years, according to the owner |
| Account | The owner had an Amazon account and the device was registered at the time of modification. No identifying details are published. |
| Setup | Existing jailbreak via WinterBreak2, with a working library script launcher. The original system, home screen and library remain available. |
| Five additions | Desk clock with weather, focus timer, daily notes with target dates, illustrated guide and AI news |

## Developer reference

Start with [native code](native), [launchers](device), [tests](tests) and [build scripts](tools). The trial includes an illustrated Chinese guide at `PC/guide.html` that you can read offline on a computer. The notes below document one device, include standalone examples and explain the design and troubleshooting decisions.

| Goal | Start here |
|---|---|
| Check compatibility | [Device profile](docs/device.md) · [JSON](docs/device.json) |
| No account, another firmware or a non-Kindle e-reader | [Platform choices](docs/compatibility.md) |
| Follow the project from prototype to daily use | [Ten field lessons and a reusable test report](docs/field-notes.md) |
| Check storage use or release status | [Read-only script](tools/storage_report.py) · [Storage estimates](docs/storage.md) · [Release criteria](docs/release.md) |
| Build a first test program | [Minimal ARM probe, compiler command, touch transforms and release checklist](docs/development.md) |
| Investigate an apparent crash or a stalled connection | [Symptoms, log fields and repeatable checks](docs/troubleshooting.md) |
| Work with an AI assistant | [Portable context and task template](AI_CONTEXT.md). Include your own device model, complete firmware and redacted observations. |

The reference device is a 2015 Paperwhite 3, firmware 5.16.2.1.1, build 409747 002. The [product specifications](https://d1ergij2b6wmg5.cloudfront.net/EC/Kindle_User_Guide_EN-US.pdf#page=47) list a 6-inch 300 ppi display with 16 gray levels. The actual X11 application sees 1072 × 1448 pixels, 8-bit StaticGray. Landscape uses a 1448 × 1072 logical canvas with inverse touch mapping. The FAT32 USB volume on this unit is approximately 3.04 GiB.

The project uses Zig 0.14.1 to build a static ARM EABI5 soft-float executable. The emulator CPU setting does not establish the hardware CPU model. Other devices and firmware versions need a fresh check.

**Lessons learned.** A launcher can exit cleanly before a book opens. Check the foreground transition separately. Test rotation by transforming each corner forward and back. Distinguish outgoing weather requests, incoming phone transfers and QR links opened directly on the phone.

| Clock faces | Focus timer | Calendar |
|:---:|:---:|:---:|
| ![Clock faces](images/daily-v38/gallery.png) | ![Focus timer](images/daily-v38/focus-running.png) | ![Calendar](images/daily-v38/notes-month.png) |

## Getting started

Open **日用工具** (Daily Tools) in the Kindle library. Use the upper-right controls to rotate the display or exit. The interface is in Chinese.

| Entry | How to use it |
|---|---|
| 桌面时钟 · Clock | Tap the face to choose from nine designs, four numeral styles, 12/24-hour time, front light, night mode and orientation. Calendar views include lunar dates and solar terms. |
| 专注计时 · Focus | Count up, count down or run a Pomodoro session. Set work time and short and long breaks independently. |
| 每日手记 · Notes | Choose a date and write tasks with offline Pinyin, import a USB list or receive a list from a phone. Review duplicates before saving. Carry unfinished items into the next day. |
| 图文指南 · Guide | Open 使用指南 in the native reader. The illustrated book has eight chapters and 47 topics. It also opens directly from the library. |
| 每日 AI 资讯 · AI news | Read the top five trending stories, browse the daily edition and scan a QR code for a source article. |

**Travel.** The offline catalogue covers 613 cities in 72 countries and regions. Search by Pinyin, initials or English. For another location, enter coordinates and choose a city in the same time zone. Review the local time, daylight estimate and target date before switching. Optional IP-based location is off by default and may reflect your network exit point.

**Target dates.** A birthday keeps its calendar date. An event at a specific instant keeps its countdown while the displayed local time changes. The system clock stays unchanged.

## Weather on the clock

**A single six-armed snowflake appears beside the temperature when it snows.** The icon and the landscape have separate switches under Weather & Cities. New installations enable rain and snow scenes by default. Upgrades respect saved preferences. Online weather remains opt-in.

Select the full calendar or analog view. A sailboat appears during a thunderstorm and a cabin sits among pines in the snow. The clock makes space above the weather row, especially in portrait. Clear skies, cached readings or switching off the scenes restore the original layout. The other seven faces stay unchanged.

| Thunderstorm · landscape | Snow · portrait |
|:---:|:---:|
| ![Sailboat under lightning](images/daily-v38/weather-storm.png) | ![A six-armed snowflake beside the temperature, with pines and a cabin above](images/daily-v38/weather-snow-portrait.png) |

Try the offline preview and tap the same condition again to vary the scene. Previewing leaves live readings alone. On the clock, the scene changes with fresh observations without continuous animation.

## AI news

| Daily Tools · portrait | Trending now | Story detail |
|:---:|:---:|:---:|
| ![Icon and title only](images/daily-v38/study-portrait.png) | ![Five sample headlines](images/daily-v38/news-list.png) | ![Sample summary](images/daily-v38/news-detail.png) |

1. Connect to Wi-Fi and choose **每日 AI 资讯**. The reader takes ranks 1–5 from [AIHOT](https://aihot.news/hot) in source order. Incomplete rankings produce a retry message.
2. Tap a headline to fetch its summary. Page through long text or move between stories. The QR code is generated locally. Your phone connects directly to the linked website without opening a port on the Kindle.
3. Tap **列表** to return. **AI 日报** opens a separate edition published at 08:00 Beijing time. The reader shows its actual issue date. Tap **工具** to go back.

**Live news requires internet access. Personal, noncommercial use of the public API is free. No API key, GitHub account or personal LLM tokens are required.** The reader displays existing material without sending it to a language model. Data and battery use still apply. External publishers may require a subscription. See [API access](https://aihot.news/agent?tab=api), [terms](https://aihot.news/terms) and [privacy](https://aihot.news/privacy).

## Offline use and privacy

Clocks, calendar tables, location presets, daylight estimates, target dates, timers, notes and the guide work offline. USB import needs only a cable. Phone transfer requires a trusted local network and uses plain HTTP. Avoid sensitive text. Temporary inbound access is opt-in for that session. Weather updates, online city search, IP location and fresh news need internet access. The application never changes airplane mode.

## What transfers to another device?

Check the exact model, firmware and launcher before choosing a development path. Registration requirements vary by setup. On an unregistered device, start with supported document features or use the desktop examples. On a small or entry-level screen, prioritize text and pagination. On a large or high-end model, recheck the drawing area, input, sleep and refresh behavior. Android e-readers need a platform-specific client. A closed platform may only support a static document.

Static pages are easy to read in daylight and inexpensive to maintain on [E Ink](https://www.eink.com/tech/detail/Benefits). Front lighting, networking and redrawing still use power. This PW3 has a grayscale panel with refresh lag and ghosting. Keep long text entry on a phone or PC. Use a separate alarm for critical reminders and back up notes.

## Compatibility and maintenance

A static ARM application uses C99, XCB and PlutoVG. The Kindle can operate independently of a PC. Before an upgrade, back up the current application files, library entries, books and reading records. Merge only the intended files, preserve all `.sdr` folders and verify the written files before disconnecting. Other models and firmware versions are unverified.

Device logs from v35 confirmed five trending items, four highlights in one daily edition and two successful detail requests. In v36 the four upper tool cards keep only an icon and title. The guide illustrations have been updated. Both files were installed and checked by USB readback. Device logs for v36 confirm startup, five headlines, four daily highlights, handoff to the clock and normal exit. A hands-on visual review of v36 is pending.

All ten README images and two additional news illustrations were rendered again with fixed sample data in v38. The desktop and emulated ARM builds produced identical files across 356 PNG pairs. Each build rendered 53 screen groups in all three orientations. The [image manifest](images/daily-v38/manifest.json) records dimensions and SHA-256 hashes. All images are simulated application output.

The public source built twice in separate working directories with matching trial ZIP hashes. All eleven payload files matched the project’s full v38 build. The v38 program, text help and illustrated guide were installed on one PW3 and read back over USB. Nine files matched the full trial. Startup and the physical display still need review. The clock and timer library covers on that device were older. Recovery was exercised in temporary directories. A second PW3 clean install and independent verification on another computer remain open. Other models are welcome through [community ports](CONTRIBUTING.md#english).

## License

The original material in this repository is available under the [MIT License](LICENSE). AIHOT content, third-party articles, typefaces, trademarks and datasets remain subject to their own terms. See [third-party notices](THIRD_PARTY.md). The repository excludes live news feeds, personal library contents, private notes and device logs.
