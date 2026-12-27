# Kindle Desk

I turned a Kindle that sat unused for about nine years into an E Ink desk clock. I can still exit to the original library and read a book.

[Download and install](#download-and-install) · [Usage](docs/usage.md) · [Development](#development) · [简体中文](README.md)

![Calendar clock in clear weather and the five Daily Tools shortcuts](images/readme-v38/overview.webp)

## Download and install

The v38 trial is for **Paperwhite 3 Wi-Fi** running firmware 5.16.2.1.1 (409747 002) with a working native script launcher. Back up first. Do not install this build on other models or firmware versions.

[Installation and recovery](docs/install.md#english) · [Trial ZIP and checksums](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) · [Known limits](docs/release.md)

To preview the interface on a computer, open `PC/guide.html` in the extracted package. The trial contains no firmware, jailbreak or launcher.

## Five daily tools

Open **日用工具** (Daily Tools) in the Kindle library. Use the upper-right controls to rotate the display or exit. The interface is in Chinese.

After jailbreaking this PW3 and installing Kindle Desk, I tested importing books and opening them from the original library. The home screen, library and reading interface still look and work the way they did before.

| Entry | How to use it |
|---|---|
| 桌面时钟 · Clock | Tap the face to choose from nine designs, four numeral styles, 12/24-hour time, front light, night mode and orientation. Calendar views include lunar dates and solar terms. |
| 专注计时 · Focus | Count up, count down or run a Pomodoro session. Set work time and short and long breaks independently. |
| 每日手记 · Notes | Choose a date and write tasks with offline Pinyin, import a USB list or receive a list from a phone. Review duplicates before saving. Carry unfinished items into the next day. |
| 图文指南 · Guide | Open 使用指南 in the native reader. The illustrated book has eight chapters and 47 topics. It also opens directly from the library. |
| 每日 AI 资讯 · AI news | Read the top five trending stories, browse the daily edition and scan a QR code for a source article. |

![Nine clock faces, a Pomodoro session and the notes calendar](images/readme-v38/tools.webp)

[Full-size screens](images/daily-v38) · [Image verification](docs/verification.md#核对-v38-readme-图片)

## Clock, weather and travel

Select the full calendar or analog view. A sailboat appears during a thunderstorm and a cabin sits among pines in the snow. The clock makes space above the weather row, especially in portrait. Clear skies, cached readings or switching off the scenes restore the original layout. The other seven faces stay unchanged.

![Sailboat under lightning in landscape and a snowy forest with a snowflake icon in portrait](images/readme-v38/weather.webp)

A single six-armed snowflake appears beside the temperature when it snows. The icon and the landscape have separate switches under Weather & Cities. New installations enable rain and snow scenes by default. Upgrades respect saved preferences. Online weather remains opt-in.

Try the offline preview and tap the same condition again to vary the scene. Previewing leaves live readings alone. On the clock, the scene changes with fresh observations without continuous animation.

**Travel.** The offline catalogue covers 613 cities in 72 countries and regions. Search by Pinyin, initials or English. For another location, enter coordinates and choose a city in the same time zone. Review the local time, daylight estimate and target date before switching. Optional IP-based location is off by default and may reflect your network exit point.

**Target dates.** A birthday keeps its calendar date. An event at a specific instant keeps its countdown while the displayed local time changes. The system clock stays unchanged.

## AI news

1. Connect to Wi-Fi and choose **每日 AI 资讯**. The reader takes ranks 1–5 from [AIHOT](https://aihot.news/hot) in source order. Incomplete rankings produce a retry message.
2. Tap a headline to fetch its summary. Page through long text or move between stories. The QR code is generated locally. Your phone connects directly to the linked website without opening a port on the Kindle.
3. Tap **列表** to return. **AI 日报** opens a separate edition published at 08:00 Beijing time. The reader shows its actual issue date. Tap **工具** to go back.

![Portrait menu, five sample headlines and the summary of a story](images/readme-v38/news.webp)

Live news requires internet access. Personal, noncommercial use of the public API is free. No API key, GitHub account or personal LLM tokens are required. The reader displays existing material without sending it to a language model. Data and battery use still apply. External publishers may require a subscription. See [API access](https://aihot.news/agent?tab=api), [terms](https://aihot.news/terms) and [privacy](https://aihot.news/privacy). [News and caching](docs/ai-news.md)

## Offline use and privacy

Clocks, calendar tables, location presets, daylight estimates, target dates, timers, notes and the guide work offline. USB import needs only a cable. Phone transfer requires a trusted local network and uses plain HTTP. Avoid sensitive text. Temporary inbound access is opt-in for that session. Weather updates, online city search, IP location and fresh news need internet access. The application never changes airplane mode.

## Development

All five v38 tools are open source. Start with the [native application](native), [launch scripts](device), [build tools](tools) and [tests](tests). The repository includes offline data, font subsets and guide sources.

| Goal | Documentation |
|---|---|
| Build and test | [Build instructions](docs/build.md#english) · [Verification](docs/verification.md) · [Design](docs/design.md) |
| Port to another device | [Device profile](docs/device.md) · [JSON](docs/device.json) · [Compatibility](docs/compatibility.md) · [Contributing](CONTRIBUTING.md#english) |
| Explore the implementation | [ARM probe and touch tests](docs/development.md) · [Field notes](docs/field-notes.md) · [AI context](AI_CONTEXT.md) |
| Maintain an installation | [Troubleshooting](docs/troubleshooting.md) · [Storage](docs/storage.md) · [Read-only report](tools/storage_report.py) |

<details>
<summary>Reference device and porting considerations</summary>

| Item | Observed or reported |
|---|---|
| Model | 2015 Kindle Paperwhite 3, Wi-Fi variant, seventh Kindle generation |
| Time in storage | About nine years, according to the owner |
| Account | The owner had an Amazon account and the device was registered at the time of modification. No identifying details are published. |
| Setup | Existing jailbreak via WinterBreak2, with a working library script launcher. The original system, home screen and library remain available. |
| Five additions | Desk clock with weather, focus timer, daily notes with target dates, illustrated guide and AI news |

The reference device is a 2015 Paperwhite 3, firmware 5.16.2.1.1, build 409747 002. The [product specifications](https://d1ergij2b6wmg5.cloudfront.net/EC/Kindle_User_Guide_EN-US.pdf#page=47) list a 6-inch 300 ppi display with 16 gray levels. The actual X11 application sees 1072 × 1448 pixels, 8-bit StaticGray. Landscape uses a 1448 × 1072 logical canvas with inverse touch mapping. The FAT32 USB volume on this unit is approximately 3.04 GiB.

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

The [four previews](images/readme-v38/manifest.json) show ten screens. The news guide uses two more. All [twelve originals](images/daily-v38/manifest.json) use fixed sample data from daily-v38. Desktop and emulated ARM runs produced identical files across 356 PNG pairs, covering 53 screen groups in all three orientations.

Device logs from v35 confirmed five trending items, four highlights in one daily edition and two successful detail requests. In v36 the four upper tool cards keep only an icon and title. The guide illustrations have been updated. Both files were installed and checked by USB readback. Device logs for v36 confirm startup, five headlines, four daily highlights, handoff to the clock and normal exit.

The public source built twice in separate working directories with matching trial ZIP hashes. All eleven payload files matched the project’s full v38 build. The v38 program, text help and illustrated guide were installed on one PW3 and read back over USB. Nine files matched the full trial. The owner opened the tools and was happy with the display. Long-term ghosting has yet to be evaluated. The clock and timer library covers on that device were older. Recovery was exercised in temporary directories. A second PW3 clean install and independent verification on another computer remain open. Other models are welcome through [community ports](CONTRIBUTING.md#english).

</details>

## License

The original material in this repository is available under the [MIT License](LICENSE). AIHOT content, third-party articles, typefaces, trademarks and datasets remain subject to their own terms. See [third-party notices](THIRD_PARTY.md). The repository excludes live news feeds, personal library contents, private notes and device logs.
