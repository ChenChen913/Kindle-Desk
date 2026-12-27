# 从公开源码构建 daily-v38

[首页](../README.md) · [试用与恢复](install.md) · [测试记录](verification.md) · [贡献](../CONTRIBUTING.md) · [English](#english)

在电脑完成构建和模拟，无需 Kindle、账号、私人备份、设备配置、原书或新闻数据。构建脚本不会写入阅读器。若只想试用，请先核对[设备限制](install.md)。

## 源码地图

| 目录或文件 | 从这里看 |
|---|---|
| [native](../native) | C99 原生程序。`static_window.c` 汇合 XCB、触摸、前光、退出及各模块。`clock.c` 负责公用逻辑，`weather.c` 含联网支持 |
| [device](../device) | 四份图书馆入口和两个诊断脚本。试用包只分发四个日用入口 |
| [assets](../assets) | 数字轮廓、中文字体子集、字形灰度格、历表、封面。见[授权清单](../THIRD_PARTY.md) |
| [tools](../tools) | 编译、时区和城市表、绘制对照、试用包校验及只读统计 |
| [tools/next](../tools/next) | 指南、文字速查、清单编辑器、传送页面和资讯预览 |
| [tests](../tests) | C 测试、离屏绘图、伪设备与 Python 回归。旧版分页用合成小样 |
| [images/daily-v38](../images/daily-v38) | 公开插图和哈希清单。其余回归图由程序本地生成 |

## 复现环境

参考平台为 Windows x64、CPython 3.13、Git for Windows、[Zig 0.14.1](https://ziglang.org/download/#release-0.14.1)、桌面 Microsoft Edge，WSL 的发行版名为 `Ubuntu`。Ubuntu 中准备 `sh`、`python3`、`openssl` 和 `qemu-arm`（qemu-user），确保能从 Windows 目录执行生成的 Linux 程序。也可把兼容的 Linux qemu-arm 放在 `.deps/arm-test/qemu-arm`。Windows 上的脚本测试需要 Git 附带的 sh。预留几 GiB 空间供工具链、编译缓存和渲染使用。只测 Windows 参考组合，其他系统欢迎提交记录。

在可写的短路径下打开 PowerShell。先将 Zig 0.14.1 加入 PATH，或将 `ZIG` 环境变量设为它的完整可执行文件路径。Git 安装在自选目录时将 `CLOCK_CHECK_SH` 改为对应路径。命令不依赖虚拟环境激活策略。

```powershell
git clone --branch daily-v38-pw3.1 --depth 1 https://github.com/ChenChen913/Kindle-Desk.git
Set-Location -LiteralPath '.\Kindle-Desk'
$env:CLOCK_CHECK_SH = Join-Path (Split-Path (Split-Path (Get-Command git.exe).Source)) 'bin\sh.exe'
$env:PYTHONUTF8 = '1'
zig version
wsl.exe -d Ubuntu --exec sh -c 'command -v python3 && command -v openssl && command -v qemu-arm'
py -3.13 -m venv .venv
$py = '.\.venv\Scripts\python.exe'
& $py -m pip install -r requirements.txt
& $py -B tools/full.py
```

`tools/full.py` 顺序执行三套编译、模拟、图文指南、传输和联网模块的离线测试、制包与恢复演练。不要使用 Python 的 `-O`。任何步骤失败时先查第一条报错。首次安装依赖与下载上游源包需要联网。构建脚本核对固定摘要，后续可复用先前成功的本地 `.deps`。请只使用自己生成的缓存。自备转换器可指定 `EPUB3_KINDLE`，此时由你核验其来源与版本。

成功后检查 `dist/Kindle-Desk-daily-v38-pw3.1.zip` 与 `.zip.sha256`。本版锁定 [11 项待复制内容](../tools/preflight.py)。程序的参考 SHA-256 为 `888dde2d811caee4c9e46401224039f4227143014cef9d64083c754b8f7cb15d`。外层 ZIP 的压缩实现、电脑端文档与换行可能随环境而变。以发布页摘要核对下载文件，独立构建时逐个核对待复制内容。

## 按需分步复测

沿用上文的 `$py`。仅要编译应用可执行第一行，输出为 `build/kindle/clock-daily`，目标 `arm-linux-musleabi`。正式程序没有测试入口。以下是调试单步，完整顺序以 [full.py](../tools/full.py) 为准。

```powershell
& $py -B tools/build_static.py
& $py -B tools/build_static.py --host
& $py -B tools/build_static.py --test-arm
& $py -B tools/next/study_data.py --legacy
& $py -B tools/check_core.py
& $py -B tools/simulate.py
& $py -B tools/covers.py
& $py -B tools/next/guide.py
& $py -B tools/next/check_book.py
& $py -B tools/next/usb_notes.py --check
& $py -B tools/package_pw3.py
& $py -B tools/check_trial.py
```

- `simulate.py` 为 x86_64 Linux 与 ARM/QEMU 分配两个独立临时目录，比较 53 类界面三个方向的绘制记录、356 对 PNG、历表和十二张公开图。留存 `build/daily-*.png` 与 `build/calendar.tsv`。如需两套原图，在运行前设 `$env:CLOCK_KEEP_PROOFS="1"`，完成后分别检查 `build/proof-host/` 和 `build/proof-arm/`。如要独立复核，准备香港天文台逐年对照表 `T2023c.txt` 到 `T2051c.txt` 的 UTF-8 版本，执行 `python tests/audit_calendar.py build/calendar.tsv 表格目录`。
- `tools/covers.py` 默认使用已经复核的 PNG。`--redraw` 从 SVG 重画，字体和浏览器版本会影响边缘灰度。`tools/next/guide.py` 生成 HTML、EPUB 和 MOBI。`check_book.py` 解包本项目生成的无加密指南，检查目录、图像、文字、缩略图、横竖排版和链接。
- `tools/next/study_data.py --legacy` 另生成 102 节重复合成测试文字，供历史分页和书签回归使用。旧界面保留《西游记》的示例名称，版本来源为 [Project Gutenberg 第 23962 号](https://www.gutenberg.org/ebooks/23962)。构建无需下载原书或导入阅读进度。试用包只包含 47 节文字速查和原创《使用指南》。
- 修改字体时可用 `python tools/fonts.py NotoSansSC-VF.ttf NotoSerifSC-VF.ttf` 在开发副本重新生成 DeskUI 和 DeskText。参考版本为 2.04 和 2.02，字重分别为 475 和 500。正常构建直接使用随附子集。新增文字需一并复核字形覆盖与指南，禁止用私人书库做语料。
- 可选的电脑手记中转测试需要 `pip install -r requirements-extra.txt`，再运行 `python tools/next/check_phone_notes.py`。只使用合成数据和回环地址。`tools/next/news_reader.py` 配合构建出的 `build/next/ai-news.html` 供电脑预览，启动后选择联网会访问外部服务。
- `check_weather.py` 与 `check_news.py` 默认用离线模式。天气测试在 `build` 下临时生成测试证书和密钥。勿发布 `build`、`.deps`、运行日志、原始响应、旧配置或未审查的目录。提交只包含审查后的源码和需要的素材。

## 修改程序时

制包器只接受本版审核过的字节。修改实现后，先单独运行编译与相关测试。预期画面有变化时，同步审查指南、图像、清单及断言，保留独立基线。为新版本另定标签和摘要，切勿把修改版伪装成原版试用包。需要测试其他机型时先阅读[适配清单](../CONTRIBUTING.md)。

## English

The complete v38 application builds without device files. Use Windows x64, Python 3.13, Git for Windows with sh, Zig 0.14.1, Microsoft Edge and a WSL distribution named Ubuntu with Python 3, OpenSSL and qemu-arm. Run the first PowerShell block above. Set `ZIG` or `CLOCK_CHECK_SH` explicitly if the tools are installed elsewhere. The first run fetches versioned dependencies and verifies the hashes of the native sources and pinned converter.

For the application alone run `python -B tools/build_static.py`. The output is `build/kindle/clock-daily`. The full pipeline builds the two simulations, checks orientation, the calendar, connectivity fixtures, the illustrated guide, and a temporary mock install and recovery. It writes the ZIP and SHA-256 to `dist/`. No device is accessed. Build changes independently before updating any locked release hashes. The pre-release supports only the [listed PW3 configuration](install.md#english).
