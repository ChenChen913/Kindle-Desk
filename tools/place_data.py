"""Build a small offline transition table and independent civil-time test vectors."""
from datetime import datetime, timezone
from hashlib import sha256
from pathlib import Path
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[1]
import tzdata
if tzdata.IANA_VERSION != "2026f":
    raise RuntimeError("Install tzdata==2026.6 from requirements.txt")

ZONES = ("Asia/Shanghai","Asia/Tokyo","Europe/London","America/New_York",
         "Asia/Kathmandu","Australia/Sydney")
# Include a one-year margin around the entire DG1 goal range.
START = int(datetime(1999,1,1,tzinfo=timezone.utc).timestamp())
STOP = int(datetime(2101,1,1,tzinfo=timezone.utc).timestamp())

# Preserve the original six IANA indices. Country grouping is independent.
REGIONS = {}
CITIES = []
for line in (ROOT/"tools/world_cities.tsv").read_text(encoding="utf-8").splitlines():
    if not line or line.startswith("#"):
        continue
    iso,region,city,zone,lat,lon,py,abbr,en=line.split("\t")
    if not iso.isalpha() or not iso.isupper() or len(iso)!=2 or not 1<=len(city)<=7:
        raise ValueError(line)
    if not -62<float(lat)<62 or not -180<float(lon)<180:
        raise ValueError(line)
    if zone not in ZONES:
        ZONES += (zone,)
    if REGIONS.setdefault(iso,region)!=region:
        raise ValueError(iso)
    CITIES.append((city,ZONES.index(zone),float(lat),float(lon),iso,py,abbr,en))
if len(set((iso,n) for n,_,_,_,iso,*_ in CITIES))!=len(CITIES):
    raise ValueError("Duplicate city name in region")


# Search can return places outside the offline catalogue. Include zone.tab
# identifiers as well as all earlier entries, without reordering those entries.
zone_tab = Path(tzdata.__file__).parent/"zoneinfo"/"zone.tab"
for line in zone_tab.read_text(encoding="utf-8").splitlines():
    if line and not line.startswith("#"):
        name=line.split("\t")[2]
        if name not in ZONES:
            ZONES += (name,)

GROUPS=(
    "CN JP KR HK MO TW SG TH MY VN ID PH KH LA MM IN NP LK PK BD AE SA QA TR IL JO KZ UZ MN GE AM",
    "GB FR DE IT ES PT NL BE CH AT IE PL CZ HU GR DK SE NO FI RS HR RU",
    "US CA MX CU", "BR AR CL PE CO", "EG ZA KE MA ET TZ NG MU", "AU NZ")
assert sorted(" ".join(GROUPS).split())==sorted(REGIONS)


def build_catalog(dest):
    generate(vectors=False, dest=dest)
    lines = ["static const wchar_t *const region_names[]={"]
    lines.extend(f'    L"{region}",' for region in REGIONS.values())
    lines.extend(["};","static const unsigned char region_group[]={",
                  ",".join(str(next(i for i,g in enumerate(GROUPS) if iso in g.split())) for iso in REGIONS),
                  "};","static const Place places[]={",
                  '    {L"未选城市",0,"","",0,"",0,0,"","",""},'])
    keys = set()
    for name,zone,lat,lon,iso,py,abbr,en in CITIES:
        query = f"latitude={lat:.6f}&longitude={lon:.6f}"
        key = sha256(("Open-Meteo/"+ZONES[zone]+"/"+query).encode()).hexdigest()[:16]
        if key in keys or not all(s.isascii() and s.isalpha() for s in (py,abbr,en)):
            raise ValueError(name)
        keys.add(key)
        group = list(REGIONS).index(iso)
        lines.append(f'    {{L"{name}",{zone},"{key}","{query}",{group},"{iso}",{lat:.6f},{lon:.6f},"{py}","{abbr}","{en}"}},')
    lines.append("};")
    (dest/"travel_catalog.h").write_text("\n".join(lines)+"\n",encoding="utf-8")


def generate(vectors=True, dest=ROOT/"build/travel"):
    dest.mkdir(parents=True,exist_ok=True)
    stamp=sha256(repr((tzdata.IANA_VERSION,START,STOP,ZONES,Path(__file__).read_bytes())).encode()).hexdigest()
    header=dest/"zone_table.h"
    marker=f"/* {stamp} */"
    if not vectors and header.exists() and header.read_text(encoding="ascii").startswith(marker):
        return
    tables=[]
    checks=[]
    for i,name in enumerate(ZONES):
        with (Path(tzdata.__file__).parent/"zoneinfo"/name).open("rb") as source:
            zone=ZoneInfo.from_file(source,key=name)

        def offset(stamp):
            return int(datetime.fromtimestamp(stamp,zone).utcoffset().total_seconds())

        changes=[(START,offset(START))]
        # The selected zones have at most one transition per day.
        for probe in range(START+86400,STOP+1,86400):
            if offset(probe)==changes[-1][1]:
                continue
            lo,hi=probe-86400,probe
            while lo+1<hi:
                mid=(lo+hi)//2
                if offset(mid)==changes[-1][1]:
                    lo=mid
                else:
                    hi=mid
            if hi<STOP:
                changes.append((hi,offset(hi)))
        tables.append(changes)
        if not vectors:
            continue
        moments=set(range(START,STOP,86400 if i<6 else 7*86400 if i<99 else 31*86400))
        for instant,delta in changes:
            assert delta%60==0
            moments.update((instant-1,instant,instant+1))
        for utc in sorted(moments|{STOP-1}):
            if not START<=utc<STOP:
                continue
            t=datetime.fromtimestamp(utc,zone)
            checks.append(f"{i} {utc} {offset(utc)//60} {t.year} {t.month} {t.day} {t.hour} {t.minute} {t.second}")
    lines=[marker,f"/* Generated from IANA tzdata {tzdata.IANA_VERSION}. */",
           f"#define ZONE_BEGIN {START}LL", f"#define ZONE_END {STOP}LL",
           "static const struct ZoneChange zone_steps[]={"]
    zones=[]
    at=0
    for name,changes in zip(ZONES,tables):
        lines.extend(f"    {{{utc}u,{delta//60}}}," for utc,delta in changes)
        zones.append(f'    {{"{name}",{at},{len(changes)}}},')
        at+=len(changes)
    lines.extend(["};","static const struct ZoneSpan zone_spans[]={",*zones,"};"])
    (dest/"zone_table.h").write_text("\n".join(lines)+"\n",encoding="ascii")
    if not vectors:
        return
    (dest/"local-time.txt").write_text("\n".join(checks)+"\n",encoding="ascii")
    print("IANA",tzdata.IANA_VERSION,len(tables),"zones",at,"records",len(checks),"samples")


if __name__=="__main__":
    generate()
