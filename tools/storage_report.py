"""Report DeskClock metadata only. Does not open the files or change the device."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import shutil
import stat


def safe_stat(path):
    meta = path.lstat()
    if stat.S_ISLNK(meta.st_mode) or getattr(meta, "st_file_attributes", 0) & 1024:
        raise ValueError("A link or reparse point was found")
    return meta


def category(name):
    if name in ("preview.txt", "screen-check.txt", "clock-check.txt"):
        return "logs"
    if re.fullmatch(r"weather-[0-9a-f]{16}\.dat", name):
        return "weather_by_place"
    if re.fullmatch(r"(notes|sentences)-\d{8}\.cfg", name):
        return "daily_notes"
    if re.fullmatch(r"tasks-\d{8}-\d{2}\.txt", name):
        return "archived_imports"
    if name == "tasks.txt":
        return "pending_import"
    if re.fullmatch(r"(clock|DeskClock)-v\d+\.bak", name):
        return "rollback"
    return "other_keep"


def report(folder, cluster=None):
    folder = Path(folder).absolute()
    if folder.name != "DeskClock" or ".." in folder.parts:
        raise ValueError("Select the DeskClock folder itself")
    if cluster is not None and (cluster < 512 or cluster & (cluster-1)):
        raise ValueError("Expected a power-of-two allocation unit in bytes")
    for parent in (*reversed(folder.parents), folder):
        if not stat.S_ISDIR(safe_stat(parent).st_mode):
            raise ValueError("Not a directory")
    if not stat.S_ISREG(safe_stat(folder / "clock-preview").st_mode):
        raise ValueError("Missing application")
    counts, logical, rounded = Counter(), Counter(), Counter()
    ignored = 0
    pending = [(folder, False)]
    while pending:
        directory, backup = pending.pop()
        safe_stat(directory)
        for p in directory.iterdir():
            meta = safe_stat(p)
            if stat.S_ISDIR(meta.st_mode):
                if backup or re.fullmatch(r"backup-(v\d+|guide\d+)", p.name):
                    pending.append((p, True))
                else:
                    ignored += 1
                continue
            if not stat.S_ISREG(meta.st_mode):
                raise ValueError("Unexpected file type")
            key = "rollback" if backup else category(p.name)
            counts[key] += 1
            logical[key] += meta.st_size
            if cluster:
                rounded[key] += ((meta.st_size + cluster - 1) // cluster) * cluster
    usage = shutil.disk_usage(folder)
    result = dict(volume_total=usage.total, volume_free=usage.free,
                  files=sum(counts.values()), bytes=sum(logical.values()),
                  skipped_directories=ignored, allocation_unit=cluster, groups={})
    for key in sorted(counts):
        item = dict(files=counts[key], bytes=logical[key])
        if cluster:
            item["estimated_file_allocation"] = rounded[key]
        result["groups"][key] = item
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--cluster", type=int, help="optional allocation unit in bytes")
    options = parser.parse_args()
    try:
        print(json.dumps(report(options.folder, options.cluster), indent=2))
    except (OSError, ValueError):
        parser.error("Cannot inspect this DeskClock folder. Check the path, links, permissions and cluster size.")
