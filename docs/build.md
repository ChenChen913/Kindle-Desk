# 从零重建 Kindle Desk 与二次开发指南 · daily-v38

[首页](../README.md) · [试用与恢复](install.md) · [测试记录](verification.md) · [贡献](../CONTRIBUTING.md) · [English](#english)

在电脑完成构建和模拟，无需 Kindle、账号、私人备份、设备配置、原书或新闻数据。构建脚本不会写入阅读器。若只想试用，请先核对[设备限制](install.md)。

## 先选一条路径

| 目的 | 从哪里开始 | 能得到什么 |
|---|---|---|
| 只想使用 | [核对机型、试用与恢复](install.md) | 从发布页取得 PW3 试用包，免编译 |
| 确认开发环境 | [准备环境](#复现环境)，先做快速检查 | 在电脑运行测试，确认 shell、Python 和编译器路径 |
| 复现 v38 | 取固定标签，运行 `tools/full.py` | ARM 程序、两套模拟、图文指南、试用 ZIP 和校验文件 |
| 继续开发 | 先跑通原版，再[新建开发分支](#修改程序时) | 在原版基线上比较变化，保留可回退的版本 |

[发布标签 daily-v38-pw3.1](https://github.com/ChenChen913/Kindle-Desk/tree/daily-v38-pw3.1) 对应提交 `b3320c8017215e312fe4234aad8135d45f0f05a5`。复刻原版时固定这个提交。`main` 上的文档、配图或后续代码可能已经不同。全程无需接入阅读器。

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

### 在新电脑上准备工具

| 位置 | 需要的工具 | 说明 |
|---|---|---|
| Windows x64 | Git for Windows、带 `py` 的 Python 3.13、Zig 0.14.1、Edge | 解压 Zig 后保留它的 `lib` 目录。Playwright 使用已安装的 Edge |
| Ubuntu / WSL | `sh`、`python3`、`openssl`、`qemu-arm` | Linux 模拟程序从 Windows 工作目录启动。ARM 测试使用 Cortex-A9 模式 |
| 独立 Python 环境 | [requirements.txt](../requirements.txt) | 锁定 fonttools、Pillow、pypinyin、tzdata、playwright、mobi。可选的手机手记测试见 [requirements-extra.txt](../requirements-extra.txt) |
| 构建脚本管理 | XCB、PlutoVG、Mbed TLS、yyjson、QR Code generator、zlib、epub3-kindle | 版本、下载位置和摘要随源码保存。授权见[第三方清单](../THIRD_PARTY.md) |

可先用 `wsl.exe --list --verbose` 确认发行版名称。若已有名为 `Ubuntu` 的环境，仅需补齐缺少的命令。例如在 Ubuntu 终端中执行以下命令。安装包需要网络和相应系统权限。

```sh
sudo apt-get update
sudo apt-get install python3 openssl qemu-user
qemu-arm --version
```

若系统不提供 `qemu-arm`，可在克隆后将可信且可执行的 Linux x86_64 版放到 `.deps/arm-test/qemu-arm`，并在该工作目录下用 `wsl.exe -d Ubuntu --exec .deps/arm-test/qemu-arm --version` 检查。这里运行的是 ARM 用户态模拟器，无需虚拟整台 Kindle。

### 取回源码并快速检查

在可写的短路径下打开 PowerShell。先将 Zig 0.14.1 加入 PATH，或将 `ZIG` 环境变量设为它的完整可执行文件路径。Git 安装在自选目录时将 `CLOCK_CHECK_SH` 改为对应路径。命令不依赖虚拟环境激活策略。

```powershell
git clone --branch daily-v38-pw3.1 --depth 1 https://github.com/ChenChen913/Kindle-Desk.git
Set-Location -LiteralPath '.\Kindle-Desk'
if (-not $env:CLOCK_CHECK_SH) {
    $env:CLOCK_CHECK_SH = Join-Path (Split-Path (Split-Path (Get-Command git.exe).Source)) 'bin\sh.exe'
}
$env:PYTHONUTF8 = '1'
if ((git rev-parse HEAD) -ne 'b3320c8017215e312fe4234aad8135d45f0f05a5') { throw 'Check tag' }
if (-not $env:ZIG) { $env:ZIG = (Get-Command zig.exe -ErrorAction Stop).Source }
if ((& $env:ZIG version) -ne '0.14.1') { throw 'Use Zig 0.14.1' }
& $env:CLOCK_CHECK_SH -c 'echo sh-ok'
if ($LASTEXITCODE) { throw 'Check Git sh' }
wsl.exe -d Ubuntu --exec sh -c 'command -v python3 && command -v openssl && (command -v qemu-arm || test -x .deps/arm-test/qemu-arm)'
if ($LASTEXITCODE) { throw 'Check WSL and qemu-arm' }
py -3.13 -m venv .venv
if ($LASTEXITCODE) { throw 'Check Python 3.13' }
$py = '.\.venv\Scripts\python.exe'
& $py -m pip install -r requirements.txt
if ($LASTEXITCODE) { throw 'Check Python dependencies' }
& $py -B -m unittest discover -s tests -p 'test_*.py'
if ($LASTEXITCODE) { throw 'Check test output' }
& $py -B tools/test_storage_report.py
```

### 生成完整试用包

保留当前 PowerShell 会话。若只想生成 ARM 程序，跳到[分步复测](#按需分步复测)。如果需要完整的发布物，继续运行以下命令。

```powershell
& $py -B tools/full.py
if ($LASTEXITCODE) { throw 'Check the first failed step above' }
$zip = '.\dist\Kindle-Desk-daily-v38-pw3.1.zip'
Get-FileHash -Algorithm SHA256 -LiteralPath $zip
Get-Content -LiteralPath "$zip.sha256"
& $py -m zipfile -t $zip
```

`tools/full.py` 顺序执行三套编译、模拟、图文指南、传输和联网模块的离线测试、制包与恢复演练。不要使用 Python 的 `-O`。任何步骤失败时先查第一条报错。首次安装依赖与下载上游源包需要联网。构建脚本核对固定摘要，后续可复用先前成功的本地 `.deps`。请只使用自己生成的缓存。自备转换器可指定 `EPUB3_KINDLE`，此时由你核验其来源与版本。

成功后检查 `dist/Kindle-Desk-daily-v38-pw3.1.zip` 与 `.zip.sha256`。本版锁定 [11 项待复制内容](../tools/preflight.py)。程序的参考 SHA-256 为 `888dde2d811caee4c9e46401224039f4227143014cef9d64083c754b8f7cb15d`。外层 ZIP 的压缩实现、电脑端文档与换行可能随环境而变。以发布页摘要核对下载文件，独立构建时逐个核对待复制内容。

## 重建后怎么验收

| 检查点 | v38 参考结果 |
|---|---|
| 构建目标 | `build/kindle/clock-daily` 为 ARM EABI5 静态程序。`test_daily` 和 `test_daily_arm` 只供模拟 |
| 两端绘图 | 53 类界面，竖屏、90° 与 270° 横屏，356 对 PNG 一致，历表 10,592 行 |
| 速查与书籍 | 8 章 47 节，检查目录、字形、图文、缩略图以及横竖屏三档字号 |
| 分发清单 | ZIP 内共 32 个文件，`Kindle/` 下 11 项。解压后在解压根目录执行 `py -3.13 -B preflight.py` 做本地核对 |
| 真实设备 | 模拟和临时目录演练无法验证触摸、残影、功耗及原生图书馆。安装前另读[已知限制](release.md) |

未修改的 [v38 试用包](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) SHA-256 为 `716bf931a157d152530b002729a1991c94346e6d842a25dfb4376e59a5e1eb4c`。自己刚生成的同名校验文件只能说明本地文件是否完整。复现时还要比对发布基准。

**一次完整重建的记录**　从标签取回 223 个文件，在新目录运行 `tools/full.py`。预先放入经过核对的上游源文件、证书包、QEMU 和转换器，复用已安装的 Python 依赖，未导入旧目标文件、编译缓存或设备快照。重新生成的 356 张图与原版逐一相同，ZIP 共 13,993,430 字节，摘要与发布附件一致。这个结果验证了从源码到试用包的流程。全部依赖从网络重新下载、另一台真机首次安装仍须分别验证。

### 没有旧目录时如何找回依赖

- [图形编译脚本](../tools/build_static.py)列出 libxcb 1.17.0、xcb-proto 1.17.0、libXau 1.0.11、xorgproto 2024.1 和 PlutoVG 1.3.3。[天气脚本](../tools/weather_build.py)列出 Mbed TLS 3.6.8、yyjson 0.13.0 和固定的证书包。
- [二维码](../tools/next/share_build.py)、[资讯解压](../tools/next/news_build.py)和[书籍转换器](../tools/covers.py)各有独立的来源与校验。首次构建会准备这些文件。恢复离线构建时可按对应脚本的相对路径预置同版本源包，例如在 `.deps/preview2/` 放入五份图形库源包。避免把旧目标文件或其他版本的编译缓存混入新目录。
- 如果只有阅读器和发布 ZIP，可按标签另取源码。试用包本身不包含编译器、开发环境、越狱工具或原机上的私人资料。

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

标签克隆后通常位于分离的 HEAD。以 v38 为起点，可执行 `git switch -c feature/my-change`。准备向上游贡献时，从最新 `main` 另建开发分支，按[贡献流程](../CONTRIBUTING.md)核对差异。

1. 先记录原版的提交号、工具版本、程序与 ZIP 摘要。把基准报告保存在工作树以外，避免下一次构建覆盖。
2. 每次聚焦一项改动。时钟和天气要同时检查三种方向下的晴天、雨雪、缓存与关闭点缀排版。手记和网络功能用合成数据，复核离线、取消、失败及退出后的状态。
3. 更新图文指南、文字速查、图标和示意图。用 `git status --short`、`git diff --check` 和 `git diff --cached` 审核将要公开的内容。界面变化时先核对预期差异，再维护测试基准。
4. 先完成电脑与 ARM 模拟，随后在匹配设备上单独验证。记录版本与回退办法，保留最新用户数据。手工安装说明针对限定机型首次试用，已有安装请参照[升级边界](install.md)。不向其他机型直接复制。

制包器只接受本版审核过的字节。修改实现后，先单独运行编译与相关测试。预期画面有变化时，同步审查指南、图像、清单及断言，保留独立基线。为新版本另定标签和摘要，切勿把修改版伪装成原版试用包。需要测试其他机型时先阅读[适配清单](../CONTRIBUTING.md)。

## 维护与排错

查找历史版本及核验下载件时，参阅[电脑端归档与版本找回](storage.md#电脑端归档与版本找回)。

| 现象 | 优先检查 |
|---|---|
| 找不到 Zig、sh 或模拟器 | 在同一 PowerShell 中检查 `$env:ZIG` 和 `$env:CLOCK_CHECK_SH`。WSL 使用 Linux 版本的 QEMU。核对发行版名、工作目录挂载和执行权限 |
| 下载中断或上游文件变更 | 按第一条报错找到对应脚本，核对来源和摘要。只替换损坏的单个下载文件，保留哈希验证。无法联网时复用自己曾验证过的同版本依赖 |
| 指南或浏览器测试失败 | 核对 Edge、虚拟环境中的 Playwright、字体子集和 epub3-kindle 0.5.5。只做 ARM 构建不会产生完整指南 |
| 已改源码，打包器仍拒绝 | 查看 [11 件清单](../tools/preflight.py)和[打包脚本](../tools/package_pw3.py)。先解释每项差异，再为新版本单独审核，避免覆盖已发布基线 |

长期维护时保留受版本控制的源码、许可证、发布包及摘要、必要的测试记录。Git 无法恢复未提交的改动、私人资料或用户数据。备份这些资料后再清理电脑。

- `build/` 是本机中间产物、程序与截图。独立保存需要的对照图后可重建。`dist/` 内可能有尚未发布的文件，先保留要交付的成品。
- `.deps/zig-cache` 和 `.deps/zig-local` 可再生成。整个 `.deps/` 还可能含自备 QEMU、转换器和源包，删除后需补齐，首次重建也可能需要联网。
- `.venv/` 可按依赖文件重建。推荐每个版本只保留一份经过验证的源码基线和发布结果，按需创建临时工作目录。不要在 Kindle 用户区执行构建或清理。
- 如需长期离线复现，另存对应平台的 Zig、Python 安装介质和依赖包、Linux 模拟器、经验证的上游源包与转换器。记录来源和摘要，重新分发前核对授权。单靠文字说明不能保证上游文件永久可下载。

## English

The complete v38 application builds without device files. Use Windows x64, Python 3.13, Git for Windows with sh, Zig 0.14.1, Microsoft Edge and a WSL distribution named Ubuntu with Python 3, OpenSSL and qemu-arm. Set `ZIG` or `CLOCK_CHECK_SH` explicitly if the tools are installed elsewhere. The first run fetches versioned dependencies and verifies the hashes of the native sources and pinned converter.

For the application alone run `python -B tools/build_static.py`. The output is `build/kindle/clock-daily`. The full pipeline builds the two simulations, checks orientation, the calendar, connectivity fixtures, the illustrated guide, and a temporary mock install and recovery. It writes the ZIP and SHA-256 to `dist/`. No device is accessed. Build changes independently before updating any locked release hashes. The pre-release supports only the [listed PW3 configuration](install.md#english).

For a repeatable baseline, check out `daily-v38-pw3.1` at `b3320c8` and use the first two PowerShell blocks above in the same session. The first checks the tools and runs tests, the second builds and validates the package. If QEMU is outside the Ubuntu PATH, provide a Linux executable at `.deps/arm-test/qemu-arm`. Compare the published archive digest and the 11 device files before changing code. Start a branch for changes. Preserve unpublished artifacts, test evidence and any manually installed dependencies before removing disposable build directories. A rebuild may need network access.
