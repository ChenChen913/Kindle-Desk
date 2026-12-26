"""Compare each native CLOCK_AUDIT row to the user-supplied HKO daily almanacs."""
from datetime import date, timedelta
from pathlib import Path
import re
import sys

TR = str.maketrans("馬龍雞豬驚蟄穀滿種處閏", "马龙鸡猪惊蛰谷满种处闰")
FEASTS = {"正月初一": "春节", "正月十五": "元宵", "五月初五": "端午",
          "七月初七": "七夕", "八月十五": "中秋", "九月初九": "重阳", "腊月初八": "腊八"}


def reference(source):
    today = date(2023, 1, 1)
    year_name = "壬寅虎年"
    month = "腊月"
    days = {}
    for year in range(2023, 2052):
        lines = (source / f"T{year}c.txt").read_text(encoding="utf-8-sig").splitlines()
        title = re.search(r"\((..) *- *肖(.)\)", lines[0])
        for line in lines:
            if not line.startswith(f"{year}年"):
                continue
            stamp, lunar, week, *terms = line.translate(TR).split()
            assert stamp == f"{today.year}年{today.month}月{today.day}日", stamp
            assert week == "星期" + "一二三四五六日"[today.weekday()], stamp
            if lunar.endswith("月"):
                month = lunar.replace("十一月", "冬月").replace("十二月", "腊月")
                if month == "正月":
                    year_name = (title[1] + title[2] + "年").translate(TR)
                lunar = "初一"
            days[today] = (stamp, week, year_name, month + lunar, terms)
            today += timedelta(days=1)
    assert today == date(2052, 1, 1)
    return days


def check(path, source):
    rows = path.read_text(encoding="utf8").splitlines()
    days = reference(source)
    assert len(days) == len(rows) == 10592
    terms_total = doubles = 0
    for i, (day, (stamp, week, year, lunar, terms)) in enumerate(days.items()):
        feast = FEASTS.get(lunar)
        if days.get(day + timedelta(days=1), (None,) * 4)[3] == "正月初一":
            feast = "除夕"
        terms_total += len(terms)
        doubles += bool(feast and terms)
        info = "   ·   ".join([year + "  " + lunar] + ([feast] if feast else []) + terms)
        a, b, c, sunrise, sunset = rows[i].split("\t")
        assert (a, b, c) == (stamp, week, info), (day, rows[i], stamp, week, info)
        assert 0 <= int(sunrise) < int(sunset) < 1440
    assert terms_total == 24 * 29
    print(f"{path.name}: {len(rows)} dates, weekdays, lunar dates, zodiac, festivals, "
          f"{terms_total} solar terms, {doubles} shared dates match. Beijing sunlight ranges OK.")


if __name__ == "__main__":
    if len(sys.argv) != 3 or not __debug__:
        raise SystemExit("Usage: python tests/audit_calendar.py build/calendar.tsv DIRECTORY_WITH_T2023c_TO_T2051c")
    check(Path(sys.argv[1]), Path(sys.argv[2]))
