# 许可、依赖与数据来源 · Third-party notices

[Kindle Desk](https://github.com/ChenChen913/Kindle-Desk) 的原创代码和文档采用 [MIT](LICENSE)。下列依赖、字体、数据和在线服务按原许可或服务条款使用。试用包中的电脑端许可文件请随包保留。商标归相应权利人所有，本项目由个人独立维护。

## 字体和图形

- 原创数字字形见 `assets/Still.ttf`、`assets/dial.json`、`tools/roman_digits.py`。封面 SVG 与审查过的 PNG 在 `assets` 和 `tools/next`。封面文字由构建机的本地字体渲染，系统字体不随包提供。
- `DayLine`、`DeskUI` 使用 [Noto Sans SC](https://github.com/google/fonts/tree/main/ofl/notosanssc)，`DeskText` 是从 [Noto Serif SC](https://github.com/google/fonts/tree/main/ofl/notoserifsc) 生成的灰度字形，`RoundEight` 使用 [Nunito](https://github.com/google/fonts/tree/main/ofl/nunito) 数字。已对子集重新命名。字体部分按 [SIL Open Font License 1.1](assets/OFL.txt) 发行，保留 Google、Adobe 和 Nunito 项目的署名。[OFL 原文](https://openfontlicense.org/open-font-license-official-text/)
- 包内 `licenses/preview2-notices.txt` 含 libxcb 1.17.0、xcb-proto 1.17.0、libXau 1.0.11、xorgproto 2024.1、[PlutoVG 1.3.3](https://github.com/sammycage/plutovg/tree/v1.3.3) 及 [FreeType](https://freetype.org/) 组件的许可。Portions of this software are copyright © The FreeType Project. All rights reserved. [stb 的 MIT 声明](licenses/stb.txt)。

## 静态程序和联网组件

- Zig 0.14.1 的运行时和 musl libc，见 [Zig](licenses/zig.txt) 和 [musl](licenses/musl.txt)。
- [Mbed TLS 3.6.8](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8) 及 p256-m 在本构建中选用 [Apache 2.0](licenses/Apache-2.0.txt)。Project Everest 组件为 Apache 2.0，Copyright 2016–2018 INRIA and Microsoft Corporation。[yyjson 0.13.0](https://github.com/ibireme/yyjson/tree/0.13.0) 使用 MIT。包内 `licenses/weather-notices.txt` 保留上游许可文本和证书来源。
- Mozilla 公共根证书经 [curl CA Extract](https://curl.se/docs/caextract.html) 提供。构建将 [2026-12-03 的 PEM 文件](https://curl.se/ca/cacert-2026-12-03.pem) 转为内嵌 DER 表。原始 PEM 随试用包的 weather-notices.txt 提供。[Mozilla 数据来源](https://github.com/mozilla-firefox/firefox/blob/release/security/nss/lib/ckfw/builtins/certdata.txt) · [MPL 2.0](licenses/MPL-2.0.txt)
- [Nayuki QR Code generator 1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0) 采用 MIT，[zlib 1.3.1](https://zlib.net/) 用于解压。试用包包含 `licenses/qr-license.txt` 和 `licenses/zlib-license.txt`。
- 仓库构建脚本固定下载地址和 SHA-256。涉及的源包列于 `tools/build_static.py`、`tools/weather_build.py`、`tools/next/share_build.py` 和 `tools/next/news_build.py`。Python 依赖和 [Epub3-Kindle 0.5.5](https://github.com/cbz-tools/Epub3-Kindle/releases/tag/v0.5.5) 仅在开发者电脑上使用。编译器、模拟器、浏览器、转换器、系统和启动器均需另备或由构建步骤获取。

## 数据和外部内容

- 613 座城市的离线表基于 [Natural Earth Populated Places](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-populated-places/) 的公有领域数据及项目通用预设，包含位置、中文名称和搜索索引。时区采用 [IANA 2026f](https://www.iana.org/time-zones)，经 [tzdata](licenses/tzdata.txt) 生成。拼音索引及候选表使用 [pypinyin](licenses/pypinyin.txt)、[pinyin-data](licenses/pinyin-data.txt)、[phrase-pinyin-data](licenses/phrase-pinyin-data.txt)。
- 2023–2051 年历表中的农历与节气数据来源及逐日核对依据为[香港天文台公历与农历对照表](https://www.hko.gov.hk/tc/gts/time/conversion1_text.htm)。感谢香港天文台。项目做了简体转换、月表压缩和本地节日标注。[数据集](https://data.gov.hk/en-data/dataset/hk-hko-rss-gregorian-lunar-calendar-conversion-table) · [使用条款](https://data.gov.hk/en/terms-and-conditions)。日出日落由程序估算。
- 天气和在线地名来自 [Open-Meteo](https://open-meteo.com/en/licence) 与 [GeoNames](https://www.geonames.org/)，数据采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。程序转换天气码、截取地名并对数值取整，详细署名随 weather-notices.txt 提供。IP 位置估算由 [ipwho.is](https://ipwho.is/) 提供。选择相应联网功能后才会向服务端发送请求。
- [AIHOT](https://aihot.news/terms) 与原文网站保留各自内容权利。按服务规则个人使用，在线内容未打包供再分发。示例新闻、待办及旧阅读测试均为合成数据。机主的书籍、照片、配置和使用记录不属于构建输入。

## English summary

The MIT license covers original project work. Third-party code, font subsets, data and services retain their respective terms. The trial ZIP includes these notices and the upstream license files. See the linked sources above for upstream versions, data licenses and public CA certificates. Preserve attribution on redistribution. Live articles, personal libraries, device backups and system software are excluded.
