<h1 align="center">Kindle Desk</h1>

<p align="center">
  <img src="images/readme-v38/badges.svg" alt="v38 试用版 · PW3 Wi-Fi · 原创代码采用 MIT 许可">
</p>

<p align="center">闲置了约九年的 Kindle，成了我的桌钟。想读书，随时翻回原来的那一页。</p>

<p align="center">
  <img src="images/readme-v38/morning.svg" alt="晨光下的书桌插画，白色 Kindle 显示时间，旁边是绿植、书和咖啡">
</p>

<p align="center">
  <a href="#这台-kindle">设备</a> ·
  <a href="#五项日常工具">五项功能</a> ·
  <a href="#下载与安装">安装</a> ·
  <a href="#开发文档">开发</a> ·
  <a href="README.en.md">English</a>
</p>

## 这台 Kindle

| 项&#8288;目 | 样机信息 |
| :--- | :--- |
| 型号 | 白色 **Kindle Paperwhite 3（PW3）Wi-Fi 版**，2015 款 |
| 代际 | Paperwhite 第三代，Kindle 第七代 |
| 屏幕 | 6 英寸触控墨水屏，300 ppi，16 级灰度，内置前光 |
| 显示 | 竖屏实测 1072 × 1448 像素，左右横屏画布均为 1448 × 1072 像素 |
| 机身 | 169 × 117 × 9.1 mm，约 215&nbsp;g |
| 存储 | 同代标称 4 GB。本机 USB 可见分区约 3.04 GiB（FAT32） |
| 连接 | Wi-Fi 802.11 b/g/n，Micro-USB 2.0 |
| 固件 | **5.16.2.1.1**，构建号 `409747 002` |
| 环境 | 设备已注册、已越狱，可从原生图书馆运行脚本 |
| 应用 | **daily-v38**，从图书馆进入「日用工具」，点右上角转屏或退出 |

**还能照常读书吗？** 我在这台 PW3 上试过，安装后仍能照常导入书籍、从图书馆打开阅读，主页、图书馆和阅读界面都保留原样。

屏幕、机身、存储与接口的标称值见[同代产品手册第 47 页](https://d1ergij2b6wmg5.cloudfront.net/EC/Kindle_User_Guide_EN-US.pdf#page=47)。[样机实测与参数来源](docs/device.md) · [未注册设备与其他型号](docs/compatibility.md)

## 五项日常工具

![晴天日历表盘与日用工具的五个入口](images/readme-v38/overview.webp)

- **桌面时钟**　九款表盘、四种数字字形和 12 或 24 小时制。看天气、农历和日照，出门前核对时差。
- **专注计时**　正计时、倒计时和番茄钟，专注与休息时长都能调。
- **每日手记**　用离线拼音写待办，也能从电脑导入或由手机同网发送。月历上可顺延待办、设置目标日。
- **图文指南**　用原生阅读器翻看八章、47 节带图说明。
- **每日 AI 资讯**　看 AIHOT 热点前五和日报，读摘要或扫码看原文。

![九款表盘、番茄钟和手记月历](images/readme-v38/tools.webp)

[看操作指南](docs/usage.md) · [查看原尺寸截图](images/daily-v38) · [图片来源](docs/verification.md#核对-v38-readme-图片)

## 下载与安装

只想看界面？解压试用包，在电脑上打开 `PC/guide.html` 即可，Kindle 无需连接。

> **仅限 PW3 Wi-Fi 试用**
>
> 仅有一台 Paperwhite 3 的升级记录。安装前请备份书籍、进度和个人数据，确认固件为 **5.16.2.1.1（409747 002）**，并已具备原生脚本运行环境。其他机型或固件请勿直接安装。

[先看安装与恢复](docs/install.md) · [下载 v38 试用包与校验文件](https://github.com/ChenChen913/Kindle-Desk/releases/tag/daily-v38-pw3.1) · [已知限制](docs/release.md)

这是首次安装用的手动试用包，不含系统固件、越狱工具或启动器。已有个人数据时，请先读恢复说明。

## 日常使用

**桌面时钟**　日历与指针表盘在完整模式下会随雨雪换景。转晴、改用缓存或关闭点缀后恢复原排版。

![横屏雷雨中的帆船与竖屏雪景](images/readme-v38/weather.webp)

<details>
<summary>如何预览雨雪、换城市和设置目标日？</summary>

在「天气与城市」里点「离线效果预览」，再点同一天气切换画面。预览不会改动实况。雨雪点缀新装默认开，升级沿用旧设置。图标可独立开关，联网天气需主动开启。

离线目录覆盖 72 个国家和地区的 613 座城市，支持拼音、首字母、英文和坐标查询。IP 估算默认关。生日可固定日期，航班可按同一时刻换算时区。应用不改系统时钟。

</details>

**每日 AI 资讯**　通过 Wi-Fi 打开 [AIHOT 热点](https://aihot.news/hot)和日报，点标题读摘要，手机扫码访问来源网站。

![竖屏工具页、五条示例热点和文章摘要](images/readme-v38/news.webp)

<details>
<summary>资讯怎么更新？需要个人模型密钥吗？</summary>

热点按原榜前五排序，缺名次时可重试。日报按北京时间 08:00 出刊。二维码由本机生成，扫码由手机访问原文，和手记临时放行互不影响。

读取资讯无需个人模型密钥，也不消耗个人模型 Token。设备仍消耗流量与电量，外部文章可能需要登录或付费。[资讯来源与缓存](docs/ai-news.md) · [站点规则](https://aihot.news/terms) · [隐私说明](https://aihot.news/privacy)

</details>

**联网与隐私**　基础走时、计时、手记和指南可离线使用。天气更新、在线搜城和新资讯按需联网。手机直传使用局域网明文，仅在可信网络临时放行，避免发送敏感内容。电脑也可通过 USB 导入。

## 开发文档

v38 五项工具的完整源码已开放。可从[原生程序](native)、[启动脚本](device)、[构建工具](tools)和[测试](tests)开始。仓库也包含字体子集、离线数据和指南源文件。

| 想做什么 | 参考资料 |
|---|---|
| 编译和测试 | [从源码构建](docs/build.md) · [验证记录](docs/verification.md) · [技术选型](docs/design.md) |
| 适配其他设备 | [设备参数](docs/device.md) · [参数 JSON](docs/device.json) · [兼容性](docs/compatibility.md) · [贡献指南](CONTRIBUTING.md) |
| 了解开发过程 | [最小程序与触摸测试](docs/development.md) · [开发复盘](docs/field-notes.md) · [给 AI 助手](AI_CONTEXT.md) |
| 维护与排查 | [常见问题](docs/troubleshooting.md) · [存储估算](docs/storage.md) · [只读统计脚本](tools/storage_report.py) |

<details>
<summary>运行环境与开发工具</summary>

样机此前通过 WinterBreak2 越狱。工具在 Linux 上以 XCB 普通窗口运行，使用 PlutoVG 绘制。X11 返回的 8 位 StaticGray 表示程序提交像素的格式，屏幕标称为 16 级灰度。转屏时绘制和触摸坐标同步转换，系统阅读方向保持不变。

程序用 C99 编写，由 Zig 0.14.1 构建为 ARM EABI5 软浮点静态程序。开发和测试使用 Windows、WSL 与 QEMU。模拟器的 CPU 设置不能用来判断另一台 Kindle 的硬件型号。

这台灰阶阅读器便携，在环境光下适合看静态页面。墨水屏保持画面耗电少，前光、联网和频繁刷新仍耗电。翻页有延迟和残影，彩色图表在本机失去颜色信息，长文字输入也慢。建议让它承担瞥一眼时间、短清单和安静阅读，把复杂输入留给手机或电脑。重要提醒保留第二种渠道，别把唯一副本存在阅读器上。[屏幕取舍与其他设备](docs/compatibility.md)

</details>

<details>
<summary>三个能少走弯路的经验</summary>

1. **工具正常退出，书也可能没有打开。** 有一次日志显示退出成功，最后一行却是指南请求被取消。把图书馆直开与应用转交分开测试，才能找到故障发生在哪一步。
2. **横屏画对了，点击还可能是反的。** 绘制和触点使用一对逆变换。顺时针 90° 时逻辑左上角落在物理坐标 (1071, 0)。[运行四角测试](docs/development.md)可以在装机前查出差一像素的错误。
3. **能更新天气，不代表手机能把待办发进来。** 前者由 Kindle 主动联网，后者是手机访问 Kindle。新闻二维码又是手机直接访问来源网站。[按连接方向排查](docs/troubleshooting.md)。

</details>

<details>
<summary>截图来源与验证范围</summary>

页首的晨光插画和状态标签为原创 SVG，插画中的时间和天气仅作示意。四张[轻量预览](images/readme-v38/manifest.json)展示十个界面，另有两张原图用于[资讯说明](docs/ai-news.md)。[十二张原图](images/daily-v38/manifest.json)均来自 daily-v38 模拟运行，日期、城市、手记和资讯使用测试数据。电脑与模拟 ARM 生成的 356 对图片逐一一致，53 类界面覆盖竖屏和两个横屏方向。

- **v35 真机记录**确认取得五条热点、四条日报重点和两次单篇详情，最后正常退出。
- **v36 记录**精简四个工具入口，更新《使用指南》配图。电脑和 ARM 各 356 张画面一致，主程序与指南已装机回读。真机记录已确认五条热点、四条日报、转到时钟及正常退出。
- **v37 运行**已有样机启动记录。机主检查后提出雪天识别和开关默认值两处改进。
- **v38 装机**后，主程序、文字速查和图文指南经 USB 回读核对，机主已打开工具并认可显示效果。仅有一台样机的升级记录，尚未验证另一台 PW3 的全新安装或长期残影情况。

</details>

## 许可与来源

本仓库原创内容采用 [MIT 许可](LICENSE)。AIHOT 新闻、第三方文章、字体、商标及数据按各自规则使用。新闻仅在个人设备按需读取。仓库不收集或发布榜单、新闻正文、书库、手记或运行日志。[第三方许可、字体与数据来源](THIRD_PARTY.md)
