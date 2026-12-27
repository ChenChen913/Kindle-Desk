# Kindle 存储预算与电脑端归档

[主页](../README.md) · [只读统计脚本](../tools/storage_report.py) · [迭代实录](field-notes.md) · [发布评估](release.md) · [电脑端归档与版本找回](#电脑端归档与版本找回) · [English](#english)

本机 USB 可见的 FAT32 卷约 3.04 GiB，分配单元为 8 KiB。系统分区、索引和其他书籍也会影响设备体验。下面只评估本项目能观察到的共享区文件。

## 哪些文件会一直增长

下表保留 v36 的样机测算。实际容量请在自己的设备上复查。

| 内容 | v36 写入方式 | 预算或处理 |
|---|---|---|
| 主程序、封面、图文书、文字速查 | 安装或升级时替换 | 日常看钟不会持续产生安装包。旧版备份须在升级后主动整理 |
| 表盘、计时、目标、方向、前光偏好 | 反复使用版本化的固定文件 | 保留旧格式，读取回退和恢复旧版可能用到。勿按文件年龄批量删除 |
| 天气 | 一个地点一条 61 字节记录，刷新同地更新原文件 | 100 个不同地点约需 800 KiB 的文件分配空间。高频更换自定义地点仍会增多 |
| AI 资讯 | 当前进程内暂存榜单、摘要和二维码 | 不持续下载整站或积累每日正文。网络事件会增加诊断日志 |
| 每日手记 | 每日最多六项。日期文件 23 字节，短句文件 208 字节，按需生成 | 极端按每天两个文件算，365 天原始约 82 KiB，按本机分配单元约 5.70 MiB，保留个人原件 |
| 电脑导入 | 输入限 16 KiB。确认后符合条件才把原稿更名归档，每日编号 01～99。取消、只导入一部分或归档失败时检查原稿 | 每天一份按 8～16 KiB 约 2.85～5.70 MiB/年。重复导入也可能归档原稿，不能用待办条数估计文件数。手机提交不生成电脑原稿 |
| 诊断日志 | 多个入口追加同一份 preview.txt。v36 尚无自动轮转 | 本次两段运行增加 2,732 字节。假设每天一次同等活动约 0.95 MiB/年。若每天追加 100 KiB 则约 35.6 MiB/年。交互、重试和使用时长会改变结果 |
| 指南阅读记录、旧书房、个人书籍 | 由程序或系统单独维护 | 保护 .sdr、阅读位置和原书。系统数据的变化不计入以上估算 |

这些数字只是样机容量规划，不包含目录本身、文件系统开销和其他应用。按实际分配单元向上取整。评估小文件时，仅看内容字节数会明显低估占用。

## 在电脑上复查

脚本只需 Python 3.10+ 标准库。先退出应用、接线并识别卷，使用实际的 DeskClock 目录作为参数。示例中的 X 是占位盘符。分配单元不确定时省略第二个参数。

```powershell
python -B tools/storage_report.py "X:\DeskClock" --cluster 8192
python -B tools/test_storage_report.py
```

脚本只读目录元数据，检查主程序文件存在，拒绝遇到的链接和重解析点，不打开待办、书籍或日志内容。输出按类别汇总文件数、字节数、可选的分配空间估计与卷剩余量。仅统计应用目录顶层和识别出的备份子树，其他目录记入 skipped_directories。整卷剩余量还受其他程序影响。测试用临时模拟目录，不能创建符号链接的环境会跳过链接用例。

## 一次清理怎么留下退路

本机整理时，先核对旧安装器和恢复脚本依赖，把选中的历史备份另存两种可核对的副本，再从 Kindle 移出 55 件，释放约 273 MiB。保留了近期回退文件、带有阅读记录的旧目录和所有现行数据。清理后重新读取原先纳入清单的其余 83 件，内容全部一致。旧备份是这次空间变化的主要来源。

- **先看变化速度。** 每月或升级前记录一次可用量。若空间不足以容纳新文件、旧文件备份和临时写入，先停止升级。
- **只收拾能找回的副本。** 保留原路径、字节数、SHA-256、版本号和恢复步骤。比较程序与数据两类文件，回滚程序时保留新版产生的个人记录。
- **电脑也会越存越多。** 每轮备份把老备份再复制一遍，历史体积会加速增加。归档校验后移除相同暂存副本，模拟输出按内容校验。未替代的原始输入和唯一证据必须保留。
- **正式发布前仍需补齐。** 日志限额与轮换、低空间写入保护、天气缓存淘汰和旧备份管理都应有自动化测试。即便空间不足也不能自动丢弃个人记录。

## 电脑端归档与版本找回

如果你只想继续使用 Kindle Desk，电脑上无需常驻编译器或每一次模拟的截图。若要重新开发，先确定使用的标签、目标设备与要保留的数据，再看[从零重建与二次开发指南](build.md)。下面的整理对象仅限电脑上的开发副本。

| 手头的资料 | 长期保留的内容 | 需要时怎样找回 |
|---|---|---|
| 公开源码 | 当前提交号、分支与自己尚未公开的修改 | 按下表取回标签。先检查 `git status --short`，另外核实被忽略的原始文件 |
| 项目发布的试用附件 | 版本、文件名和 SHA-256。需要离线恢复时另留已校验的包 | 在对应版本页下载 ZIP 和同名 `.sha256`，核对文件名、字节数和摘要 |
| 编译环境 | 工具版本、依赖来源和校验值。离线使用时保留需要的介质 | 按指南恢复 Zig、Python、Git、WSL、QEMU 和第三方依赖。构建时仍需预留临时空间 |
| 界面与指南 | 与版本对应的基准清单、人工复核结论及不能重做的原件 | 重跑两套模拟，按文件名和摘要比较。散列值只用于核验，无法还原原图 |
| 本机升级与恢复 | 旧程序、速查、对应指南、启动入口和个人数据的可靠备份 | 先在电脑验证回退所需的实际文件及路径。GitHub 不保存书籍、进度、配置和手记 |

### 公开试用附件索引

仅用于核验、复现或历史比较。试用包有[机型与运行环境要求](install.md)。已经安装的设备请核对原版本和专用恢复步骤，切勿用首次试用包直接覆盖。GitHub 自动生成的 Source code 压缩包另供开发者取源码。

| 发布页 | 源码提交 | 试用 ZIP 字节数 |
|---|---|---:|
| [daily-v38-pw3.1](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) | [`b3320c8`](https://github.com/ChenChen913/Kindle-Desk/tree/b3320c8017215e312fe4234aad8135d45f0f05a5) | 13,993,430 |
| [daily-v37-pw3.1](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v37-pw3.1) | [`2ee92d2`](https://github.com/ChenChen913/Kindle-Desk/tree/2ee92d27bac3e1977415aab34fda71fe39af2ab2) | 13,960,537 |
| [daily-v36-pw3.1](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v36-pw3.1) | [`17b59b6`](https://github.com/ChenChen913/Kindle-Desk/tree/17b59b61aeecefefb40297ee26cedb2c7f072999) | 13,980,563 |

各版试用 ZIP 的 SHA-256 如下。可在下载目录使用 `Get-FileHash -Algorithm SHA256 -LiteralPath '.\Kindle-Desk-daily-v38-pw3.1.zip'` 核验 v38。

```text
716bf931a157d152530b002729a1991c94346e6d842a25dfb4376e59a5e1eb4c  Kindle-Desk-daily-v38-pw3.1.zip
a772ff94bbf30a8712880d342357bd5dd3af3d279f5e2cbb908a8dac265007ad  Kindle-Desk-daily-v37-pw3.1.zip
0d3af27bb7bb2ef80c7a4d5d71d4bf9a567cc5e4b0246461db2a0f3f777854c7  Kindle-Desk-daily-v36-pw3.1.zip
```

### 如何避免备份越存越大

1. 分开管理版本库、原始资料、生成目录和设备备份。每轮只记录变化内容，避免把旧备份连同整个工作目录重复归档。
2. 对同一内容的多个副本，逐件记录原相对路径、字节数、摘要和保留位置。涉及设备数据时，在独立目录演练恢复，保留一份独立介质上的副本更稳妥。
3. 清理后复查生成来源、文档链接、可用空间和真正的恢复文件。模拟通过只能证明电脑侧结果，另记真机观察结论。

## English

The table above lists the project’s v36–v38 PW3 trial archives, their exact sizes and source commits. Verify the SHA-256 of the named release attachment. The automatically generated source archive has a different purpose and digest. For development, use the [rebuild guide](build.md#english). Keep local changes, unique inputs, personal files and a tested rollback set separately. A checksum can verify a file but cannot restore it. A trial archive is intended for a matching first installation. Check the [device limits](install.md#english) before copying anything.
