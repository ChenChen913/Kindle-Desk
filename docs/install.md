# Kindle Desk · PW3 限定试用

[下载指定版本](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) · [构建](https://github.com/ChenChen913/Kindle-Desk/blob/daily-v38-pw3.1/docs/build.md) · [反馈](https://github.com/ChenChen913/Kindle-Desk/issues) · [English](#english)

**先核对设备。** 仅面向 Kindle Paperwhite 3 Wi-Fi 版，固件 **5.16.2.1.1**，构建 **409747 002**，已有可从图书馆执行脚本、运行原生程序的环境。四项都要确认。只有一台样机的使用记录，尚无第二台同型号从零安装的报告。其他型号、其他版本、已有旧安装或无法确认环境时请停在电脑端。欢迎贡献适配。

这次发布的是手工复制的应用试用包。原生主页、图书馆和阅读器保留。机主已验证这台样机可以照常导书阅读。没有附带越狱工具、启动器或系统固件。不能把 ZIP 放到根目录当作系统更新。应用本身不会识别机型，其他机型请勿试装。

### 已有 v37 或更早版本的用户

请保留最新整机用户区备份、原程序、速查和指南。此全量包的检查器会拒绝同名文件，切勿通过删除旧目录来绕过检查。本次从 v37 升级到 v38，在维护样机上单独核对并更换了 `DeskClock/clock-preview`、`DeskClock/help-v1.dat`、`documents/使用指南.mobi`。这三件需配套回退。保留原配置、手记、书籍、所有 `.sdr` 和启动入口。尚无通用自动升级工具。

首次使用默认显示雨雪点缀。升级保留已保存的开关，联网天气仍需单独开启。可在「天气与城市 → 离线效果预览」选择「雪」，核对六枝雪花。

## 一　先在电脑检查

1. 从上面的版本页下载 `Kindle-Desk-daily-v38-pw3.1.zip` 和同名 `.zip.sha256`。GitHub 自动生成的两个 Source code 下载项给开发者使用。
2. PowerShell 执行下列命令。核对输出的 64 位散列值与校验文件首列以及发布页一致。失败即停止，重新下载。解压到电脑上的新目录，确认路径和中文书名正常。
3. 可先在浏览器打开 `PC/guide.html` 阅读离线指南，`PC/usb-notes.html` 用于编写待办。两者都留在电脑。指南里的城市、新闻、二维码及文字都来自模拟场景。请在运行中的设备上生成实际分享码。

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\Kindle-Desk-daily-v38-pw3.1.zip'
Get-Content -LiteralPath '.\Kindle-Desk-daily-v38-pw3.1.zip.sha256'
```

解压后的根目录有 `START-HERE.md`、`preflight.py`、`SHA256SUMS.txt`、授权文件、`PC` 和 `Kindle`。命令行检查为可选操作，需 Python 3.10 或更高版本，无第三方依赖。在解压目录运行 `python -B preflight.py` 检查全部 11 个待复制文件。压缩包中的 `SHA256SUMS.txt` 另列出含电脑端资料在内的文件散列。

## 二　备份与首次安装

1. 退出所有工具，回到原生主页。保证电量充足。连接 USB，核对这次分配的盘符、容量和设备信息。把共享区内的书、阅读记录、所有 `.sdr`、原有工具、配置及个人资料备份到电脑，确认备份可读取且文件完整。若无可靠恢复办法，先不要安装。
2. 检查目标。保留包内 11 件所需空间之外至少 64 MiB 的余量，用于索引和恢复。这是本次试用的保守建议。已有 `DeskClock`、同名脚本、同名书或阅读记录时停止。请勿覆盖、合并旧目录或删除冲突文件。
3. 仅首次安装时，将包内 `Kindle/DeskClock` 整个目录复制到 USB 共享区根目录。再从 `Kindle/documents` **逐一复制下表中五个新文件**到已有的 `documents`。不要替换设备的 `documents` 目录，也不要额外嵌套一层 `Kindle`。如果系统询问是否覆盖，取消并按下文处理。
4. 读回核对路径和散列值。确认无误、写入结束后，通过操作系统安全移除。等待原生图书馆完成索引。缺少入口时先检查启动器是否本来就能运行脚本，以及文件名、可执行权限和中文书名。不要改系统权限或反复覆盖。

| 放在 USB 根目录下的位置 | 仅复制这些文件 |
|---|---|
| `DeskClock/` | `clock-preview`、`help-v1.dat`、`clock.png`、`timer.png`、`notes.png`、`study.png` |
| `documents/` | `DeskClock.sh`、`DeskTimer.sh`、`DailyNotes.sh`、`DeskStudy.sh`、`使用指南.mobi` |

**可选只读检查。** 安装前运行第二行，手工复制完成后运行第三行。输入自己核实的 USB 根路径及机内信息。下列参数仅示范符合条件的组合。程序只检查手工声明的型号、固件、构建号以及指定文件，不能自动识别硬件、启动器或实际写权限。它不写入、清理或弹出设备。未通过时请停止。

```powershell
$usb = Read-Host '已核实的 USB 根目录'
python -B preflight.py --root "$usb" --model PW3-WiFi --firmware 5.16.2.1.1 --build "409747 002"
python -B preflight.py --root "$usb" --model PW3-WiFi --firmware 5.16.2.1.1 --build "409747 002" --after
```

## 三　首次检查和退出

- 先离线打开「日用工具」，确认五个入口、转屏和退出。开时钟，轻触调菜单，再退出。测试一次短计时和一条虚构待办，检查方向、休眠唤醒和前光。打开《使用指南》，核对封面、目录和返回。
- 回到原生图书馆，打开原来的一本书，确认阅读位置。再导入一本自有测试书，检查正常阅读。异常时不要继续联网测试。
- 天气可向 Open-Meteo 发送地点，IP 估算会让服务方看到公网地址，资讯会访问 AIHOT。手机直传仅用可信网络，临时放行明文 HTTP，请勿传敏感信息。工具运行会产生设置、手记、缓存和追加日志。退出工具后定期在电脑上备份。旧电池、前光、Wi-Fi 和刷新都会影响续航。重要提醒请另设备用闹钟。

## 四　中断、退出试用与恢复

- **复制中断或校验失败**　保持工具关闭，先备份当前状态。用安装前清单和散列对照，只把确认是刚新增的部分移到电脑单独保管。不要启动残缺程序，不要覆盖原文件。找不到来源时停下核对。
- **卸载**　正常退出，接 USB，先另存当前 `DeskClock` 全部内容、手记、草稿、书和阅读记录。仅将确由本次新增的四个脚本和指南书移出，再将本次新增的 `DeskClock` 目录完整移到电脑。保留所有 `.sdr`、旧书与其他文件。不要清空或替换整个共享区。
- **恢复**　若有误操作，先确认安装前备份和最新备份，逐件恢复确实被改动的旧项目文件。保持新手记和阅读进度，避免整目录回灌。核对散列后安全移除，确认图书馆和阅读正常。已有旧版用户请先保存两份状态，等对应升级流程，勿直接覆盖。反馈只给型号、固件、操作和脱敏结果。

## English

Already running v37 or earlier? Keep a current backup and stop before copying. This first-install trial refuses conflicts. The program, text help and illustrated guide are a matched set for rollback. Keep your scripts, settings, notes, books and reading progress. New installations enable rain and snow scenes by default. Existing preferences persist. Online weather remains opt-in.

**Trial only.** Requires a Wi-Fi Paperwhite 3, firmware **5.16.2.1.1**, build **409747 002**, and an existing library script launcher and native runtime. Only one reference device has been used. There is no second-device clean-install result. The program has no hardware lock. Stop if anything differs or an earlier installation exists. No firmware, jailbreak or launcher is included.

1. Get `Kindle-Desk-daily-v38-pw3.1.zip` and its SHA-256 file from the linked release. Compare the ZIP hash with the release page, extract on your computer and keep `PC/` there. Optional `python -B preflight.py` checks the eleven files. The two PowerShell checks above use the USB root you specify and the model you confirm. They perform no writes or hardware identification.
2. Close tools and back up all user storage including books, notes and reading sidecars. Verify the backup. Reserve 64 MiB beyond the payload. Stop on a conflicting folder, book, sidecar or script. Copy the new `Kindle/DeskClock` folder to the USB root and the five files in `Kindle/documents` into the existing documents folder individually. Never replace that folder. Verify the eleven files with `--after` before safely ejecting.
3. Test the launcher, rotation, exit, sleep, guide and original reading offline first. Weather and news contact external providers. Use phone transfer only on a trusted LAN with non-sensitive data over plain HTTP.
4. On interruption, do not start an incomplete install. For recovery or removal back up the current state, then move only verified additions to a separate PC folder. Save the entire new DeskClock folder, including any notes. Keep existing books and all reading sidecars. Restore only damaged items from a verified backup. Check reading again. Never overwrite newer personal data. Share only redacted results.
