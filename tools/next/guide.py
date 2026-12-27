"""Typeset an offline PW3 reference from local, original program renders."""
from pathlib import Path
from html import escape
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
from xml.etree import ElementTree as ET
import base64
import hashlib
import re
import subprocess

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/"build"/"next"
import os
KIT=Path(os.getenv("EPUB3_KINDLE",ROOT/".deps"/"guide"/"kf8"/"epub3-kindle.exe"))
# Keep IDs stable for saved HTML links. The order below is the reading order.
RELEASE="daily-v37"
CHAPTERS=[
    ("开始使用", "启动、显示与前光", "从图书馆打开工具，先把方向、字形和亮度调好。", [
        (1, "打开和退出", "九款表盘的入口", "nine-menu",
         "在图书馆打开 Desk Clock。轻点表盘，选一张缩略图，点「完成」回到时钟。",
         "专注计时、每日手记和日用工具也能从图书馆直接打开。退出时钟请点「关闭时钟」。",
         "点「本章目录」可换一节，再点「总目录」可换章。用 Kindle 阅读菜单调方向和字号。"),
        (11, "字形与夜间", "转屏、换字和配色", "roman-settings-cw90-day",
         "点表盘 → 显示设置。选横屏、反向横屏或竖屏。点时间样例换字，再点「返回」和「完成」。",
         "日历、纯数字、双行、翻页和漫画猫耳支持四种字形。手记可在自己的设置里转屏。",
         "自动夜间按当地时间从 23:00 到次日 05:00 切换配色。前光亮度单独调节。"),
        (12, "前光与常显", "调节亮度与休眠", "on-clock",
         "进入「前光与电源」。点加减号逐档调节，也能点刻度。点「恢复原值」撤回本次调光。",
         "「时钟内」在前台请求常显。「仅插电」适合接电源使用。「随系统」按平常的休眠设置执行。",
         "手动按电源键仍能锁屏。未接电源且电量不高于 10% 时，程序暂停请求常显。"),
    ]),
    ("桌面时钟", "九款表盘与读法", "轻点表盘，点一张缩略图，再点「完成」。", [
        (2, "日历", "日期、节气和日照", "compare-1-cw90-day",
         "轻点表盘选「日历」。未选城市时按 UTC+08 走时。选城后按当地时间显示日期和日照。",
         "北京时间地区按当天显示农历，节气只在当日标出。日出、日落直接显示时间。",
         "底栏显示天气或昼长。在「显示设置」选「简明」可隐藏底栏。"),
        (3, "指针", "刻度和辅助时间", "compare-2-cw90-day",
         "短针看小时，长针看分钟。刻度每五分钟加粗一次，旁边的数字可以用来核对。",
         "选「完整」可看日照和天气。国内显示农历，海外显示城市和时区。「简明」隐藏辅助信息。",
         "指针位置按分钟更新。切换数字字形不会改变指针或旁边的辅助时间。"),
        (4, "纯数字", "大字与冒号", "compare-3-cw90-day",
         "只保留时间，适合把 Kindle 放在书桌另一端。到「显示设置」选择细体、黑体、圆体或衬线。",
         "想让四个数字更干净，可以隐藏冒号。若改用 12 小时制，屏幕会加上上午或下午。",
         "字太细时，先试黑体，再按环境调整前光。"),
        (5, "双行", "上下两行看时间", "compare-4-portrait-day",
         "上面一行是小时，下面一行是分钟。图中上方是 19，下方是 42，合起来就是晚上 7 点 42 分。",
         "竖放时数字更大。在「显示设置」中选「竖屏」，再点「返回」和「完成」。",
         "横放时也分两行，小时和分钟之间没有冒号。"),
        (6, "翻页", "分钟切换效果", "compare-5-cw90-day",
         "横屏左边是小时，右边是分钟。竖屏上面是小时，下面是分钟。中间细缝表示翻片转轴。",
         "停留至下一分钟，看旧页收起和新页落下。平时只翻分钟，整点两片一起翻。",
         "切换夜间配色、唤醒或操作菜单时，可能直接显示当前时间，不补播错过的分钟。"),
        (7, "点阵", "圆点与时间制", "compare-6-cw90-day",
         "每个数字由七列、十一行圆点组成。横屏从左读到右，竖屏先读小时再读分钟。",
         "圆点形状固定，适合喜欢车站电子钟的人。显示设置中的四个字形选项不会改变它。",
         "竖屏选 12 小时制时，两行之间显示上午或下午。"),
        (8, "像素夜城", "天际线和夜间配色", "compare-7-cw90-day",
         "从上到下依次是日期、像素时间和城市天际线。屋顶上的小猫和月亮是静态装饰。",
         "白天也会看到月亮。想改成黑底，打开「显示设置」，将夜间设为「常开」。",
         "像素字形固定，冒号可以隐藏。"),
        (9, "漫画猫耳", "插画与字形", "compare-8-cw90-day",
         "猫耳角色下方是时间，再往下是日期和星期。插画保持静止，换分时只更新需要变化的画面。",
         "可更换四种字形，也可隐藏冒号。想试复古的效果，点「显示设置」最右边的「衬线」。",
         "夜间配色可在「显示设置」里切换。"),
        (10, "极客仪表", "分钟刻度和方格", "compare-9-portrait-day",
         "大字是 19:42。小三角指向第 42 分钟。下方四组 BCD 方格逐位表示 1、9、4、2。",
         "每组从左到右代表 8、4、2、1。把实心格相加。第二组首尾填实，8 加 1 就是 9。"),
    ]),
    ("天气与城市", "选城、定位与预报", "轻点表盘，进入「天气与城市」。离线也能选城。", [
        (14, "选择城市", "从大洲找到城市", "travel-list",
         "点「选择城市」。可直接选常用城市，或依次点大洲、国家或地区、城市。翻页键只在多页时出现。",
         "预览时差、跨日和日照。已设目标日时，也能看换城后的安排。点「确认使用」才切换。",
         "未选城市时沿用 UTC+08。手动确认会关闭自动换城，保留上次定位。"),
        (31, "搜索城市", "拼音、首字母和英文", "city-search",
         "点「选择城市」→「搜索或添加城市」。在键盘上输入拼音、首字母或英文。",
         "例如输入 JDMD，就能找到加德满都。点结果预览，核对后点「确认使用」。",
         "输入时只在本机查找。按「退格」删一个字符，点「清空」重新输入。"),
        (32, "添加自定义城市", "联网查找小城镇", "city-found",
         "本地没有想找的城市时，连好 Wi-Fi，输入英文名。可加逗号和国家代码，如 REYKJAVIK,IS。",
         "点「联网查找」才把地名发给 Open-Meteo。核对国家和坐标，再点结果预览。",
         "确认后保留最近一个自定义城市。下次在选城页底部点它，离线也能用。"),
        (33, "自动换城", "开启和查看上次定位", "travel-geo",
         "点「选择城市」右上角的「自动换城」，阅读提示后点「开启自动」。默认关闭。",
         "ipwho.is 会看到公网地址。估算可能有偏差，匹配附近城市后才更新「上次定位」。",
         "飞行模式或未匹配时保留当前选择。手动确认城市会关闭自动换城。"),
        (42, "输入经纬度", "离线坐标和时区", "coord",
         "点「选择城市」→「坐标与手机」。先填纬度，再填经度。南纬和西经点「正负」加负号。",
         "时区默认就近估算。点「选时区参考城市」，离线搜索同一时区的城市。原坐标不变。",
         "点「预览地点」，核对后确认。替换上次自定义地点并关闭自动换城。联网天气将使用此坐标。"),
        (43, "手机发地点", "自愿分享一次位置", "point-phone",
         "在坐标页点「手机发送」。同一可信家庭网络下点「放行并接收」，三分钟内扫码发送。",
         "在手机地图复制十进制度坐标，按纬度、经度粘贴。普通局域网页面无法直接取 GPS。",
         "请核对预览中的时区和日照，再确认使用。极地可能显示极昼或极夜。"),
        (13, "联网天气", "开启预报和图标", "weather-clock",
         "连好 Wi-Fi，选日历或指针的完整模式。点「天气与城市」开启联网，向 Open-Meteo 发送所选城市坐标。",
         "约每 20 分钟更新。满 45 分钟标缓存，满 3 小时或跨当地午夜恢复昼长。",
         "开「雨雪点缀」，雨雪时表盘自动留白。转晴或缓存时复原。「离线效果预览」重复点同种雨雪可换图。"),
        (28, "天气没有更新", "缓存与网络排查", "weather-cache",
         "看到「缓存」时，旁边的时间是旧数据的观测时间。先确认已选城市，再检查 Wi-Fi 和联网开关。",
         "选日历或指针的完整模式，点「立即更新」。飞行模式下可查看本地日照。",
         "天气来自 Open-Meteo，温度取整，天气码转为文字或图标。许可为 CC BY 4.0。"),
    ]),
    ("专注计时", "番茄钟与普通计时", "打开「专注计时」，选番茄钟或一次普通计时。", [
        (15, "启动番茄钟", "开始第一轮专注", "focus",
         "在书库打开「专注计时」。空闲时首先看到「番茄钟」，有计时任务时优先恢复原来的进度或结果。",
         "选「正计时」或「倒计时」，点「开始专注」。默认专注 25 分钟，短休 5 分钟，长休 15 分钟。",
         "想计一段普通时间，点旁边的「计时」。准备页的「退出」会关闭程序。"),
        (19, "调整专注与休息", "设置三段时长", "durations",
         "在番茄钟准备页点「时长设置」。分别调整专注、短休和长休，每项可设 1 至 99 分钟。",
         "两边的按钮每次调整 5 分钟，中间的按钮每次调整 1 分钟。点「保存」生效。",
         "点「恢复默认」后仍需保存。点「返回」放弃修改。"),
        (21, "到点与休息", "继续、休息或跳过", "focus-choice",
         "专注结束后会停在选择页。点「开始休息」或「跳过休息」，不会替你直接开始下一轮。",
         "前三轮为短休，第四轮为长休。正在休息时也能跳过，需再次确认。",
         "休息结束后点「开始专注」直接开下一轮，或点「下一轮准备」修改设置。"),
        (16, "普通计时", "设定目标时长", "plain-ready",
         "在「专注计时」中点第二页「计时」。先选方向，再点常用分钟数，或用加减号微调，范围是 1 至 99 分钟。",
         "普通正计时和倒计时都要选目标时长。图中设置了 15 分钟正计时。点下方的黑色按钮开始。",
         "到点会提醒。点「再来一次」重计，点「知道了」回到准备页。"),
        (17, "读懂正计时", "整分钟和暂停读数", "plain-up",
         "大字表示已经过去的整分钟。刚开始显示 00，经过一分钟才显示 01。暂停后显示已用的分和秒。",
         "例如目标是 15 分钟。正计时从 00 开始，到 15 分钟时提醒。倒计时从 15 开始，01 表示最后一分钟。",
         "两种方式都以实际经过的时间为准。"),
        (20, "切换正倒计时", "保留计时进度", "focus-up",
         "在普通计时、专注或休息期间，点顶部的黑色方向按钮，可切换正数和倒数。",
         "例如专注 25 分钟，已过 5 分钟。正数显示 05，切到倒数显示 20。暂停后可核对分秒。",
         "切换只改变读数，轮次和到点时刻都不变。"),
        (18, "单独转屏", "调整计时器方向", "plain-ready-portrait",
         "在计时准备页或进行中点右上方的「转竖屏」，可直接改为竖放。点「转横屏」切回横放。",
         "竖屏下常用时长分两排，按钮与横屏对应。计时页会记住方向，不改变时钟的摆放方向。"),
        (22, "看表盘与锁屏", "提醒和退出", "timer-link",
         "计时中点「表盘」继续看钟。轻点表盘，再点菜单上方的「看计时」返回。计时期间会请求常显。",
         "按电源键仍可锁屏。普通计时和番茄钟到点时尝试唤醒，深睡时尚待验证。",
         "长按两秒松手可退出。退出后不主动唤醒，重开可查看进度。重要提醒请另设备用闹钟。"),
    ]),
    ("目标日", "重要日期与倒计时", "在表盘菜单点「目标日」，或从手记月历选一天。", [
        (23, "设置目标日", "选标签、日期和时间", "goal-edit",
         "在桌面时钟轻点表盘，点右下角「目标日」，再点「设置目标日」。",
         "选自定义、考试或生日，按当地 24 小时制设置。点「保存」。夏令时跳过或重复的时间请另选。",
         "可同时计时。一次保存一个目标日。"),
        (44, "只看日期", "按当地日历数天", "goal-date",
         "在设置目标日页点上方的「精确时刻」，切换到「只看日期」。选好年月日再保存。",
         "出行时这一天不变，剩余天数按当地日期计算。到当地当天即显示「已到达」。",
         "考试等有明确时间的安排，可点「只看日期」切回精确时刻，再设置时分。"),
        (24, "查看与修改", "剩余时间和到期提示", "goal-seconds",
         "打开「目标日」看星期、所在地和剩余时间。点「查看秒数」可看 10 秒，再点一次可隐藏。",
         "要更改时间，点「修改日期」。清除前需要确认。到期显示「已到达」，不会单独唤醒。",
         "精确时刻按目标当天的时区换算。选城时可先看当地目标时刻，取消预览不影响原计划。"),
    ]),
    ("每日手记", "待办、导入与设置", "在图书馆打开「每日手记」，先选日期再记事项。", [
        (25, "管理当天清单", "完成、撤回与移除", "notes-day",
         "打开「每日手记」进入今天的清单。点事项标为完成，再点可撤回。移除事项需要确认。",
         "点「前一天」或「后一天」查看其他日期。点顶部日期回到今天，点「退出」关闭手记。",
         "清单按日期分开。点「设置」可顺延未完成项或让手机直传，详见第八章。"),
        (40, "手记设置", "方向与清单顺序", "notes-settings",
         "点当天清单右上角「设置」。可选竖屏、横屏、反向横屏，或跟随时钟。选择后立即转屏。",
         "选择「未完成优先」，勾选后事项会移到下面。改回「默认顺序」可恢复原排列。",
         "设置只影响手记。点「传输说明」可查看电脑导入步骤。"),
        (26, "添加待办", "常用事项和时长", "notes-add",
         "在当天清单点「添加待办」，进入「常用事项」。先选时长，再点要添加的事项。",
         "例如选「20 分」，再点「读书」。选「不限」可只记事项。时长只作记录，不会启动计时。",
         "一天最多六项。同一事项与时长不能重复添加。"),
        (36, "写一句", "离线拼音和数字", "notes-write",
         "选日期，点「添加待办」→「写一句」。输入 MINGZAO，选「明早」。再输入 QUKUAIDI，选「取快递」。",
         "候选提前出现就能点。也能逐字拼写，ü 用 V。可翻页选字，选完再点数字。",
         "最多 16 个字。退格先删拼音再删文字。点「加入清单」才保存。"),
        (37, "保存与撤回", "短句和常用事项", "notes-mixed",
         "短句和常用事项合计每天最多六项。默认先列常用事项，再列短句。两种都能勾选和复用。",
         "写到一半点「取消」，可选「继续写」或「放弃」。遇到重复提示，修改后再加入。",
         "清单只存在本机。移除时请核对内容。长按退出不会保存未加入的文字。"),
        (34, "复用前七天", "把旧事项加到新日期", "notes-reuse",
         "先选要写入的日期。点「添加待办」→「复用前七天」，再点一条旧事项。",
         "手记会保留原时长，在所选日期加一条未完成的待办。原记录和完成状态不变。",
         "列表从所选日期往前找七天。已添加的项目不会再加一次。"),
        (38, "电脑准备清单", "文本格式与传输", "notes-transfer",
         "电脑每行写一项，限 16 个常用汉字或数字，存为 UTF-8 文本 tasks.txt。",
         "也可在电脑打开「手机录入试用」。同一家庭网络下，三分钟内扫码发送。勿填隐私，电脑核对后导出。",
         "退出手记，接线。同名旧稿先另存。放进 DeskClock，安全弹出后选日期，点「添加待办」→「电脑导入」。"),
        (39, "预览与导入", "日期、去重与保存", "notes-import",
         "先核对日期。原有待办和勾选状态保留。只列新事项，能放下时默认全选。",
         "点选要添加的行，点下方「添加」保存。点「返回清单」不写入。重复内容自动跳过。",
         "全部添加后原文件按日期改名。若全部重复，可点「归档原稿」给文件改名。"),
        (41, "只选几项", "位置不足时挑选", "notes-overflow",
         "一天最多六项。当天已有三项时，还能再加三项。有四项可选时，需要自己勾选。",
         "点一行选中，再点取消。选满后，先取消一项才能换另一项。只加入勾选内容。",
         "只选部分时保留原文件。当天已满可以换日期，或从「设置」进入电脑导入。"),
        (27, "使用月历", "标记和目标日", "notes-month",
         "点「月历」查看整月。方框标今天，黑底是所选日期，下划线表示有待办，圆点代表目标日。",
         "选一天，点「查看待办」进入清单。点顶部月份可回到今天。",
         "点「设为目标日」，核对标签和时间后保存。时钟和手记共用一个目标日。"),
    ]),
    ("日用工具", "五个入口与每日资讯", "在图书馆点「日用工具」，选择功能。右上角可转屏或退出。", [
        (29, "打开日用工具", "切换功能与方向", "study",
         "上排是桌面时钟和专注计时。中排左侧是每日手记，右侧是使用指南。底部可读每日 AI 资讯。",
         "点右上角「转屏」切换竖屏和两个横屏方向。时钟和手记各自设置，不影响原生阅读。",
         "点「退出」回到 Kindle。查找图书、继续阅读或做批注，请在图书馆选书。"),
        (30, "每日 AI 资讯", "热点、日报与原文", "news",
         "先连接无线网络。点「每日 AI 资讯」查看 AIHOT 热点前五名，点「AI 日报」切换栏目。",
         "点标题读摘要，长文可翻页。点「原文二维码」用手机扫码。点「列表」返回，再点「工具」。",
         "图片为示例。实读需联网，个人非商业使用无需密钥，不消耗模型额度。刷新受限时请稍后再试。"),
        (35, "打开图文指南", "原生阅读与文字速查", "guide-open",
         "点第二排右侧「图文指南」，等几秒打开《使用指南》。也可直接在图书馆点这本书。",
         "若提示无法打开，可选「文字速查」，先选章节，再选小节。点「工具」可回到五个入口。",
         "若速查也不可用，请退出后到图书馆找《使用指南》。请保留原有资料和阅读记录。"),
    ]),
    ("传送与顺延", "手机直传和次日安排", "从每日手记选好日期，打开「设置」里的清单工具。", [
        (45, "手机直传", "无需电脑的临时接收", "notes-phone",
         "手机和 Kindle 连到同一可信家庭网络。打开手记，选日期，点「设置」→「手机直传」。",
         "点「放行并接收」，再用手机相机扫码。用系统浏览器打开。明文传输，请勿填写敏感内容。",
         "放行仅限本次同网接收，最长三分钟。也可选「普通接收」，连不上再点「临时放行」。"),
        (46, "核对手机清单", "去重和勾选保存", "notes-received",
         "手机显示已发送后，请在 Kindle 核对日期。重复项自动跳过，已有清单和完成状态保留。",
         "每天合计六项。空位不足时手动选要加入的行。点「添加」才保存，未勾选内容不会留下。",
         "手机每行一项，每项最多 16 个常用汉字或数字。点「返回清单」放弃本次内容。"),
        (47, "顺延待办", "复制到次日", "notes-carry-many",
         "在原日期点「设置」→「顺延待办」。列表只显示未完成且次日还没有的事项。",
         "勾选多项或点「全选」。余位不足时可先选前几项，再点行调整。核对日期和数量后复制。",
         "原日记录与时长保留。复制后打开次日清单。若提示部分已复制，先核对次日再补选。"),
    ]),
]
ENTRIES=[item for _,_,_,items in CHAPTERS for item in items]
PAGES=[(name,key,*paragraphs) for _,name,_,key,*paragraphs in ENTRIES]
assert len({row[0] for row in ENTRIES})==len(ENTRIES)
assert 0<len(CHAPTERS)<=10 and all(0<len(items)<=10 for _,_,_,items in CHAPTERS)
TITLE="使用指南"
IDENT="urn:uuid:01ff062b-2722-443e-aa04-831b407b6f18"


def guide_header():
    # Generated together with the UI font for the independent reading room.
    rows=['/* Same order as the illustrated guide. */',
          'static const struct { const wchar_t *title,*hint; unsigned first,count; } guide_chapters[]={']
    first=0
    for name,hint,_,items in CHAPTERS:
        rows.append(f'    {{L"{name}",L"{hint}",{first},{len(items)}}},')
        first+=len(items)
    rows.extend(['};','static const struct { const wchar_t *title,*hint; } guide_topics[]={'])
    rows.extend(f'    {{L"{title}",L"{hint}"}},' for _,title,hint,*_ in ENTRIES)
    rows.extend(['};', 'enum { GUIDE_CHAPTERS=sizeof guide_chapters/sizeof *guide_chapters,',
                 '       GUIDE_TOPICS=sizeof guide_topics/sizeof *guide_topics };'])
    return "\n".join(rows)+"\n"


CSS="""
body {margin:0 2%; line-height:1.46;}
h1 {font-size:1.26em; margin:0 0 .46em; padding-bottom:.24em; border-bottom:1px solid; text-indent:0; text-align:left; page-break-after:avoid; page-break-inside:avoid;}
p {margin:0 0 .36em; text-indent:0; text-align:left; orphans:2; widows:2;}
a {color:inherit; text-decoration:underline;}
.back,.up {font-weight:normal; font-size:.76em; white-space:nowrap;}
.num {font-size:.75em; font-weight:normal;}
.topic {display:inline-block; white-space:nowrap;}
.ending {white-space:nowrap;}
.shot {width:91%; margin:0 auto .42em; text-align:center; page-break-inside:avoid;}
.short {width:97%;}
.long {width:81%;}
.tall {width:54%;}
.shot img,.scene img {width:100%; height:auto; border:1px solid;}
.index {font-size:1.34em; margin:0 0 .42em;}
.links {text-indent:0; text-align:left; padding:0; margin:0;}
.links a {display:block; text-indent:0; padding:.57em 0; line-height:1.4; text-decoration:none; border-bottom:1px solid #999; page-break-inside:avoid;}
.links b {display:inline-block; width:10%; font-size:.84em; vertical-align:middle;}
.links strong {display:inline-block; width:43%; font-size:.95em; vertical-align:middle;}
.links span {display:inline-block; width:46%; font-size:.82em; vertical-align:middle;}
.medium a {padding:.88em 0;}
.dense a {padding:.47em 0;}
.main a {padding:.68em 0;}
.main strong {font-size:1.11em;}
.lead {font-size:.88em; margin:0 0 .55em;}
.scene {width:80%; margin:.7em auto .5em; page-break-inside:avoid;}
@media (orientation: landscape) {
.shot {float:left; width:56%; margin:.14em 3.5% .35em 0;}
.short {width:59%;}
.long {width:52%;}
.tall {width:39%;}
.tip {clear:both; padding-top:.38em; border-top:1px solid;}
.scene {float:right; width:42%; margin:.3em 0 0 3%;}
.compact {width:53%;}
.compact strong {width:87%;}
.compact span {display:block; width:auto; padding-left:10%;}
.links a {padding:.20em 0; line-height:1.35;}
.medium a {padding:.58em 0;}
.dense a {padding:.12em 0;}
.main a {padding:.37em 0;}
.compact a {padding:.51em 0;}
}
"""

def navigation():
    """Generate actual chapter landing pages and a two-level Kindle Go To menu."""
    rows=['<div id="toc"><h1 class="index">使用指南</h1><div class="links main">']
    menu=['<nav epub:type="toc" id="menu"><h1>总目录</h1><ol>']
    ncx=[]
    order=0
    def point(target,label):
        nonlocal order
        order+=1
        return (f'<navPoint id="p{order}" playOrder="{order}"><navLabel><text>{label}</text></navLabel>'
                f'<content src="{target}.xhtml"/>')
    for g,(name,hint,_,topics) in enumerate(CHAPTERS,1):
        rows.append(link(f"m{g}",g,name,hint))
        label=f"{g:02}　{name}"
        menu.append(f'<li><a href="m{g}.xhtml">{label}</a><ol>')
        ncx.append(point(f"m{g}",label))
        for j,(i,title,*_) in enumerate(topics,1):
            label=f"{g}.{j}　{title}"
            menu.append(f'<li><a href="s{i}.xhtml">{label}</a></li>')
            ncx.append(point(f"s{i}",label)+'</navPoint>')
        menu.append('</ol></li>')
        ncx.append('</navPoint>')
    return (''.join(rows)+'</div></div>', ''.join(menu)+'</ol></nav>', ''.join(ncx))


def link(target,n,name,hint):
    return (f'<a href="{target}.xhtml"><b>{n:02}</b>'
            f'<strong>{escape(name)}</strong><span>{escape(hint)}</span></a>')


def chapter_index(g,name,lead,topics):
    short=len(topics)<=4
    body=(f'<h1 class="index"><a class="back" href="toc.xhtml">总目录</a>　'
          f'<span class="num">{g:02}</span>　{name}</h1><p class="lead">{lead}</p>')
    if short:
        body+=f'<div class="scene"><img src="i{topics[0][0]}.png" alt="{name}"/></div>'
    kind="compact" if short else "medium" if len(topics)<=6 else "dense" if len(topics)==10 else "many"
    body+=f'<div class="links {kind}">'
    return body+''.join(link(f"s{i}",j,title,hint)
                        for j,(i,title,hint,*_) in enumerate(topics,1))+'</div>'


def image_path(key):
    return ROOT/"build"/f"daily-{key}.png"

def xhtml(name,body):
    return ('<?xml version="1.0" encoding="utf-8"?>'
            '<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops" xml:lang="zh-CN">'
            '<head><title>'+escape(name)+'</title><link rel="stylesheet" type="text/css" href="style.css"/></head>'
            '<body>'+body+'</body></html>')

def paragraph(text):
    # Keep short Chinese endings together without locking a line of body text.
    # Leave Latin words, numbers and attribution links intact.
    end=re.search(r"(?:「[一-龥]{2,5}」|[一-龥]{4})。$",text)
    if not end:
        return escape(text)
    return escape(text[:end.start()])+'<span class="ending">'+escape(end.group())+'</span>'

def chapter(g,j,i,name,key,paragraphs):
    size=sum(map(len,paragraphs))
    kind="shot"+(" tall" if "portrait" in key else " short" if size<=106 else " long" if size>=130 else "")
    tip=len(paragraphs)-1 if "portrait" not in key else -1
    text="".join(('<p class="tip">' if n==tip else '<p>')+paragraph(t)+"</p>"
                 for n,t in enumerate(paragraphs))
    if i==28:
        text=text.replace("Open-Meteo",'<a href="https://open-meteo.com/">Open-Meteo</a>').replace(
            "CC BY 4.0",'<a href="https://creativecommons.org/licenses/by/4.0/">CC BY 4.0</a>')
    return (f'<h1><a class="up" href="m{g}.xhtml">本章目录</a>　'
            f'<span class="topic"><span class="num">{g}.{j}</span>　{name}</span></h1>'
            f'<div class="{kind}"><img src="i{i}.png" alt="{name}界面"/></div>'+text)

def build():
    OUT.mkdir(parents=True,exist_ok=True)
    window=(ROOT/"native/static_window.c").read_text(encoding="utf-8")
    if ('"native='+RELEASE+r'\n"') not in window or (ROOT/"build/guide_index.h").read_text(encoding="utf-8")!=guide_header():
        raise ValueError("先核对指南版本、章节和本轮 daily 构建")
    cover=(OUT/"guide.png").read_bytes()
    data={"cover.png":cover,"style.css":CSS,
          "cover.xhtml":xhtml("封面",'<div style="text-align:center"><a href="toc.xhtml"><img style="width:96%" src="cover.png" alt="使用指南"/></a></div>')}
    toc,menu,points=navigation()
    ncx=('<?xml version="1.0" encoding="utf-8"?>'
        '<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1">'
        f'<head><meta name="dtb:uid" content="{IDENT}"/><meta name="dtb:depth" content="2"/></head>'
        f'<docTitle><text>{TITLE}</text></docTitle><navMap>')
    manifest=['<item id="nav" href="menu.xhtml" media-type="application/xhtml+xml" properties="nav"/>',
              '<item id="index" href="toc.xhtml" media-type="application/xhtml+xml"/>',
              '<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>',
              '<item id="cover" href="cover.png" media-type="image/png" properties="cover-image"/>',
              '<item id="first" href="cover.xhtml" media-type="application/xhtml+xml"/>',
              '<item id="css" href="style.css" media-type="text/css"/>']
    spine=['<itemref idref="first"/>','<itemref idref="index"/>']
    bodies={}
    def append_page(target,title,body):
        manifest.append(f'<item id="{target}" href="{target}.xhtml" media-type="application/xhtml+xml"/>')
        spine.append(f'<itemref idref="{target}"/>')
        data[f'{target}.xhtml']=xhtml(title,body)
        bodies[target]=body
    for g,(module,_,lead,topics) in enumerate(CHAPTERS,1):
        append_page(f"m{g}",module,chapter_index(g,module,lead,topics))
        for j,(i,name,_,key,*paragraphs) in enumerate(topics,1):
            manifest.append(f'<item id="i{i}" href="i{i}.png" media-type="image/png"/>')
            data[f'i{i}.png']=image_path(key).read_bytes()
            append_page(f"s{i}",name,chapter(g,j,i,name,key,paragraphs))
    data['menu.xhtml']=xhtml("导航",menu)
    data['toc.xhtml']=xhtml("目录",toc)
    data['toc.ncx']=ncx+points+'</navMap></ncx>'
    data['content.opf']=f"""<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" unique-identifier="uid" version="3.0">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:identifier id="uid">{IDENT}</dc:identifier><dc:title>{TITLE}</dc:title>
<dc:creator>Kindle Desk</dc:creator><dc:language>zh-CN</dc:language>
<meta property="dcterms:modified">2026-12-26T01:35:00Z</meta><meta name="cover" content="cover"/>
<meta property="rendition:layout">reflowable</meta><meta property="rendition:orientation">auto</meta>
</metadata><manifest>{''.join(manifest)}</manifest><spine toc="ncx">{''.join(spine)}</spine>
<guide><reference type="cover" title="封面" href="cover.xhtml"/>
<reference type="toc" title="目录" href="toc.xhtml"/><reference type="text" title="开始" href="toc.xhtml"/></guide>
</package>"""
    epub=OUT/"guide.epub"
    with ZipFile(epub,"w",compression=ZIP_DEFLATED) as z:
        z.writestr('mimetype','application/epub+zip',compress_type=ZIP_STORED)
        z.writestr('META-INF/container.xml','<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        for k,content in data.items():
            if k.endswith((".xhtml",".opf",".ncx")):
                for node in ET.fromstring(content).iter():
                    for a in ["href","src"]:
                        if a in node.attrib and not node.attrib[a].startswith("https:"):
                            assert node.attrib[a] in data
            z.writestr("OEBPS/"+k,content)
    # Browser proof uses the same text and PNG files, with no external dependencies.
    proof='<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
    proof+=f'<title>{TITLE}</title><style>'+CSS+"""
body{background:#f0f0ec;margin:0 auto;max-width:1050px;font-family:"Microsoft YaHei",sans-serif;font-size:20px}
section,#toc{background:white;padding:4%;margin:1em 0;display:flow-root}
section{min-height:56vh}.links a:hover{text-decoration:underline}
@media(max-width:650px){body{font-size:18px}section,#toc{margin:0 0 .75em}}
@media(max-width:435px){.links b{width:12%}.links strong{width:87%}.links span{display:block;width:auto;padding-left:12%}}
</style>"""+toc
    def web(text):
        text=re.sub(r'href="(toc|[sm][0-9]+)\.xhtml"',r'href="#\1"',text)
        return re.sub(r'src="(i[0-9]+\.png)"',lambda m:'src="data:image/png;base64,'+
                      base64.b64encode(data[m[1]]).decode()+'"',text)
    proof=web(proof)
    for target,body in bodies.items():
        proof+=f'<section id="{target}">{web(body)}</section>'
    (OUT/"guide.html").write_text(proof+"</html>",encoding="utf-8")
    mobi=OUT/"guide.mobi"
    subprocess.run([str(KIT),str(epub),'-o',str(mobi),'-c1'],check=True)
    print(len(CHAPTERS),"chapters,",len(PAGES),"topics, HTML, EPUB and MOBI",hashlib.sha256(mobi.read_bytes()).hexdigest())

if __name__=="__main__":
    build()
