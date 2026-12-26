# Kindle Desk

[简体中文](README.md) · **English**　｜　[Usage](docs/usage.md) · [News and costs](docs/ai-news.md) · [Design](docs/design.md) · [Verification](docs/verification.md) (Chinese)

Use a Kindle as a desk clock, focus timer, calendar and news reader. Books still open in the native Kindle reader. Exit the tools to return to the original library. The system home screen stays intact.

**daily-v35** · Kindle Paperwhite 3 (7th generation) · Firmware 5.16.2.1.1 · 1072 × 1448 E Ink display

| Daily Tools | Clock faces |
|:---:|:---:|
| ![Five tools with AI news on the bottom row](images/study.png) | ![Nine clock faces](images/gallery.png) |
| **Focus timer** | **Calendar and tasks** |
| ![A Pomodoro session](images/focus-running.png) | ![Monthly view](images/notes-month.png) |

This repository documents a personal device project. It contains guides, simulated screenshots and verification notes. The steps below assume a device with the required native runtime and the application already installed. The firmware, source tree, installation bundles and device backups are kept separately.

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

## AI news

| Trending now | Story detail |
|:---:|:---:|
| ![Five fictional headlines](images/news-list.png) | ![Example summary and source action](images/news-detail.png) |

1. Connect to Wi-Fi and choose **每日 AI 资讯**. The reader takes ranks 1–5 from [AIHOT](https://aihot.news/hot) in source order. Incomplete rankings produce a retry message.
2. Tap a headline to fetch its summary. Page through long text or move between stories. The QR code is generated locally. Your phone connects directly to the linked website without opening a port on the Kindle.
3. Tap **列表** to return. **AI 日报** opens a separate edition published at 08:00 Beijing time. The reader shows its actual issue date. Tap **工具** to go back.

**Live news requires internet access. Personal, noncommercial use of the public API is free. No API key, GitHub account or personal LLM tokens are required.** The reader displays existing material without sending it to a language model. Data and battery use still apply. External publishers may require a subscription. See [API access](https://aihot.news/agent?tab=api), [terms](https://aihot.news/terms) and [privacy](https://aihot.news/privacy).

## Offline use and privacy

Clocks, calendar tables, location presets, daylight estimates, target dates, timers, notes and the guide work offline. USB import needs only a cable. Phone transfer requires a trusted local network and uses plain HTTP. Avoid sensitive text. Temporary inbound access is opt-in for that session. Weather updates, online city search, IP location and fresh news need internet access. The application never changes airplane mode.

## Compatibility and maintenance

A static ARM application uses C99, XCB and PlutoVG. The Kindle can operate independently of a PC. Before an upgrade, back up the current application files, library entries, books and reading records. Merge only the intended files, preserve all `.sdr` folders and verify the written files before disconnecting. Other models and firmware versions are unverified.

The v35 checks include live HTTPS in ARM emulation, rendering in both orientations and a readback of the installed files. On-device Wi-Fi and touch interactions for news still need a hands-on check.

## License

The original material in this repository is available under the [MIT License](LICENSE). AIHOT content, third-party articles, typefaces, trademarks and datasets remain subject to their own terms. The repository excludes live news feeds, personal library contents, private notes and device logs.
