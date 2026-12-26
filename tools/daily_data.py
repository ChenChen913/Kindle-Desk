"""Generate glyphs and calendar tables using only published inputs."""
import json
import math
import re
from fontTools.ttLib import TTFont
from fontTools.svgLib.path import parse_path
from fonts import font_subset
from fontTools.varLib.instancer import instantiateVariableFont
from pathlib import Path

from build_preview import Outline
import roman_digits
from place_data import CITIES, REGIONS, build_catalog
from next.guide import guide_header
from next.note_compose import native_table
from fontTools.pens.transformPen import TransformPen


def roman_header():
    rows, table = [], []
    for digit in range(10):
        outline = Outline(None)
        pen = outline
        if digit == 9:
            pen = TransformPen(outline, (-1, 0, 0, -1, roman_digits.ADVANCE, 1000))
        parse_path(roman_digits.PATHS[6 if digit == 9 else digit], pen)
        symbol = f"roman_{digit}"
        coords = ",".join(map(str, outline.output + [0]))
        rows.append(f"static const short {symbol}[]={{" + coords + "};")
        table.append("{%d,%d,%s}" % (48 + digit, roman_digits.ADVANCE, symbol))
    rows.append("static const Glyph roman[]={" + ",".join(table) + "};")
    return rows


def sun(day, year_days, sign, lat, lon, zone):
    # Same two iterations and minute rounding as the browser clock.
    c, s = math.cos, math.sin
    phi = math.radians(lat)
    minute = 720 + sign*360
    for _ in range(2):
        g = 2*math.pi*(day + minute/1440 - .5)/year_days
        e = 229.18*(.000075+.001868*c(g)-.032077*s(g)-.014615*c(2*g)-.040849*s(2*g))
        v = (.006918-.399912*c(g)+.070257*s(g)-.006758*c(2*g)
             +.000907*s(2*g)-.002697*c(3*g)+.00148*s(3*g))
        angle = math.degrees(math.acos(c(math.radians(90.833))/(c(phi)*c(v))-math.tan(phi)*math.tan(v)))
        minute = 720-4*lon-e+sign*4*angle+60*zone
    return math.floor(minute+.5)


def make_daily(assets, dest, source_font=None):
    dest.mkdir(parents=True, exist_ok=True)
    nine = json.loads((assets/"dial.json").read_text(encoding="utf-8"))
    assert len(nine) == 10
    out = ["/* Local glyphs extracted during the build. */"]
    out.extend(roman_header())
    for family, name, units in (("Still","figures",1250),("RoundEight","round8",1000),
                                ("Still","nine9",1250),("DayLine","labels",1000)):
        f = TTFont(assets / (family + ".ttf"))
        if f["head"].unitsPerEm != units:
            raise ValueError("Unexpected font units")
        glyphs = f.getGlyphSet()
        points = sorted(f.getBestCmap()) if name=="labels" else list(range(48,58))
        table = []
        for i,cp in enumerate(points):
            key = f.getBestCmap()[cp]
            pen = Outline(glyphs)
            if name == "nine9":
                parse_path(nine[i],pen)
            else:
                glyphs[key].draw(pen)
            width = f["hmtx"][key][0]
            if any(not -32768 <= v <= 32767 for v in pen.output):
                raise ValueError("Out of range")
            symbol = name+"_"+str(i)
            out.append("static const short "+symbol+"[]={"+",".join(map(str,pen.output+[0]))+"};")
            table.append("{%d,%d,%s}"%(cp,width,symbol))
        if name=="labels":
            # Same Noto Sans SC and weight as the local DayLine subset.
            mode_text = "时钟内仅插电随系统按时间休眠已请求常显等待低量暂停整机不可用后台中连接电脑"
            extra = set("前光与电源亮度档退出时钟后恢复原值重新读取暂不可用调节失败已在系统更改整机常显标记开启无未知状态电量充关闭返回当前最低仅本次有效%") - set(map(chr,points))
            extra |= set(mode_text) - set(map(chr,points))
            # Include every visible UI literal. A new page should not need a second
            # hand-maintained list of glyphs. Dynamic calendar strings stay in DayLine.
            native = Path(__file__).resolve().parents[1] / "native"
            guide = guide_header()
            extra.update(ch for ch in native_table(dest) if ord(ch) not in points)
            (dest/"guide_index.h").write_text(guide, encoding="utf-8")
            for title in re.findall(r'L"([^"]*)"', guide):
                extra.update(ch for ch in title if not ch.isspace() and ord(ch) not in points)
            for header in ("daily_ui.h", "daily_face.h", "daily_model.h", "power_ui.h", "weather_demo.h",
                           "timer_ui.h", "focus_ui.h", "duration_ui.h", "goal_ui.h", "weather_ui.h",
                           "themed_faces.h", "notes.h", "note_input.h", "note_import.h", "note_settings.h",
                           "study.h", "news_ui.h", "share_ui.h", "coordinates.h", "note_defer.h", "travel.h", "travel_ui.h", "city_picker.h"):
                for literal in re.findall(r'L"([^"]*)"', (native / header).read_text(encoding="utf-8")):
                    extra.update(ch for ch in re.sub(r"%[-.0-9]*l?[dcs]", "", literal)
                                 if not ch.isspace() and ord(ch) not in points)
            extra.update(ch for ch in "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,+-/" if ord(ch) not in points)
            extra.update(ch for ch in "！？：；、，。·“”‘’（）【】《》…—[]()!?#$&=*%@~_<>;:'"+chr(34) if ord(ch) not in points)
            extra.update(ch for region in REGIONS.values() for ch in region if ord(ch) not in points)
            extra.update(ch for name,*_ in CITIES for ch in name if ord(ch) not in points)
            if source_font:
                font_subset(source_font, "DeskUI", extra)
            with TTFont(assets / "DeskUI.ttf") as sc:
                instantiateVariableFont(sc, {"wght": 475}, inplace=True)
                glyphs = sc.getGlyphSet()
                for ch in sorted(extra):
                    cp = ord(ch)
                    key = sc.getBestCmap()[cp]
                    pen = Outline(glyphs)
                    glyphs[key].draw(pen)
                    symbol = "ui_"+str(cp)
                    if not pen.output or any(not -32768 <= v <= 32767 for v in pen.output):
                        raise ValueError("Invalid control glyph")
                    out.append("static const short "+symbol+"[]={"+",".join(map(str,pen.output+[0]))+"};")
                    table.append("{%d,%d,%s}"%(cp,sc["hmtx"][key][0],symbol))
            table.sort(key=lambda row:int(row[1:row.index(",")]))
        out.append("static const Glyph "+name+"[]={"+",".join(table)+"};")
        f.close()
    dest.mkdir(parents=True,exist_ok=True)
    (dest/"daily_glyphs.h").write_bytes(("\n".join(out)+"\n").encode("ascii"))

    hko = json.loads((assets/"calendar.json").read_text(encoding="utf-8"))
    if len(hko["terms"])!=29 or any(len(row)!=24 for row in hko["terms"]):
        raise ValueError("Expected the original 2023-2051 term table")
    build_catalog(dest)
    (dest/"weather_site.h").write_text("/* Optional routing hint only. */\n",encoding="ascii")
    data = ["/* Calendar data, independent of location. */"]
    for name,typ,rows in (("months","short", hko["months"]),("terms","unsigned char",hko["terms"])):
        data.append("static const %s %s[][%d]={"%(typ,name,len(rows[0])))
        data.extend("{"+",".join(map(str,row))+"}," for row in rows)
        data.append("};")
    (dest/"daily_calendar.h").write_bytes(("\n".join(data)+"\n").encode("utf-8"))
