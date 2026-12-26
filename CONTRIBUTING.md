# 让更多阅读器用得上

[首页](README.md) · [复现构建](docs/build.md) · [样机参数](docs/device.json) · [设备差异](docs/compatibility.md) · [English](#english)

欢迎提交其他机型、固件、显示和输入方式的适配记录。现有预发布包只覆盖 PW3 Wi-Fi 的指定运行环境。即使分辨率相同，也请先做独立验证。

## 提交一份有用的记录

在 [Issues](https://github.com/ChenChen913/Kindle-Desk/issues) 中说明型号、完整固件、构建号、已有的应用启动方式。没有真机也可提交模拟结果。分清「推测」「模拟通过」「单机实测」「多台复测」。反馈可直接按下表填写。

| 项目 | 示例或要求 |
|---|---|
| 范围 | 功能与版本、机型、固件、启动环境。未知项留空 |
| 操作 | 最短可重复步骤、预期和实际结果，注明横竖屏、离线或联网 |
| 观察 | 退出后能否正常读书、恢复触摸或前光、睡眠唤醒和旧书进度 |
| 数据 | 仅合成样本、必要的状态码及脱敏统计，注明使用的测试命令 |

请勿贴序列号、账号、真实地址和坐标、私网地址、令牌、会话二维码、未审查的照片、原始日志或书籍。先在本地复现并去除个人信息。公开报告不要附加设备备份或系统文件。

## 适配顺序

1. **先能退出。** 在已有环境验证最小程序和原生图书馆往返。确认 CPU/ABI、窗口系统、可写目录、屏幕原点、灰阶和系统休眠机制。未经验证时禁用对应能力。
2. **复测显示和输入。** 对照 [开发实录](docs/development.md) 分离逻辑坐标与物理面板，验证四角、返回、长按，分别覆盖竖屏与左右横屏。保留局部刷新，记录闪烁和残影。
3. **保护旧数据。** 使用空目录、合成手记和自有测试书。检查安装中断、只读、空间不足、退出、回退、重装和阅读位置。未经授权勿覆盖现有内容。
4. **最后接入网络。** 分别验证离线回退、超时、天气、资讯和可撤销的同网直传。缺少网络条件也要能看钟、计时和读指南。
5. **提交小范围 PR。** 说明改动、覆盖和未测试范围，必要时分离设备差异，更新对应中英文介绍、指南、插图清单和测试。新增机型使用独立目标与版本标识，不要放宽当前发布包的检查。

贡献原创代码按仓库 [MIT 许可](LICENSE) 提交。第三方内容须附来源和相应许可，参见 [THIRD_PARTY.md](THIRD_PARTY.md)。不提交个人构建目录、工具链、压缩包、整机镜像或运行时数据。

## English

Ports are welcome. Start with the device model, exact firmware, native launcher, ABI and display capabilities. Keep the PW3 release checks intact. Separate simulator evidence from device observations and document unknowns. Test reliable exit, touch mapping in all orientations, sleep, offline use, backup and recovery, and normal reading. Use a separate target and synthetic fixtures.

Submit a focused pull request with the commands you ran and any untested paths. Update the guide and screenshots for visible changes. Please keep personal data, raw logs, live QR codes, books and firmware out of issues and commits. Original contributions follow the MIT license. Include provenance for all third-party material.
