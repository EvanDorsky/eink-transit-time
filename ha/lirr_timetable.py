#!/usr/bin/env python3
"""Next scheduled LIRR trips between two stations, from the LIRR static GTFS timetable.

Feeds the transit display's flight mode when the LIRR realtime feed is down: Home Assistant
runs this (shell_command lirr_timetable) and publishes the output, retained, to
transit-display/flight/lirr_timetable. The display only uses it after the realtime feed has
been stale for 4 hours.

  lirr_timetable.py <origin_stop_id> <dest_stop_id> [count]

Prints "dep:arr dep:arr ..." (epoch seconds, departure from origin, arrival at dest), the
next `count` (default 16) trips departing from now on. Stdlib only. The GTFS zip is cached
next to this file and re-downloaded once it's a day old.
"""
import csv
import datetime as dt
import io
import os
import sys
import time
import urllib.request
import zipfile
from zoneinfo import ZoneInfo

GTFS_URL = "https://rrgtfsfeeds.s3.amazonaws.com/gtfslirr.zip"
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".lirr_gtfs.zip")
TZ = ZoneInfo("America/New_York")


def gtfs_zip():
    fresh = os.path.exists(CACHE) and time.time() - os.path.getmtime(CACHE) < 86400
    if not fresh:
        try:
            data = urllib.request.urlopen(GTFS_URL, timeout=60).read()
            zipfile.ZipFile(io.BytesIO(data)).testzip()
            with open(CACHE + ".tmp", "wb") as f:
                f.write(data)
            os.replace(CACHE + ".tmp", CACHE)
        except Exception as e:  # keep using a stale copy rather than nothing
            if not os.path.exists(CACHE):
                raise
            print(f"lirr_timetable: refresh failed, using cached timetable: {e}", file=sys.stderr)
    return zipfile.ZipFile(CACHE)


def rows(z, name):
    with z.open(name) as f:
        yield from csv.DictReader(io.TextIOWrapper(f, encoding="utf-8-sig"))


def secs(hms):
    h, m, s = (int(x) for x in hms.split(":"))
    return h * 3600 + m * 60 + s  # may pass 24:00 for trips running past midnight


def service_base(day):
    # GTFS times count from "noon minus 12 h" of the service day, which is right across DST changes
    return dt.datetime(day.year, day.month, day.day, 12, tzinfo=TZ).timestamp() - 12 * 3600


def main():
    origin, dest = sys.argv[1], sys.argv[2]
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 16
    z = gtfs_zip()

    today = dt.datetime.now(TZ).date()
    days = [today + dt.timedelta(d) for d in (-1, 0, 1)]
    want = {d.strftime("%Y%m%d"): d for d in days}
    services = {}  # service_id -> service days among `days`
    for r in rows(z, "calendar_dates.txt"):
        if r["date"] in want:
            day = want[r["date"]]
            if r["exception_type"] == "1":
                services.setdefault(r["service_id"], set()).add(day)
            elif r["exception_type"] == "2":
                services.get(r["service_id"], set()).discard(day)
    trip_days = {r["trip_id"]: services[r["service_id"]]
                 for r in rows(z, "trips.txt") if services.get(r["service_id"])}

    legs = {}  # trip_id -> {stop: (seq, arrival, departure)}
    for r in rows(z, "stop_times.txt"):
        if r["stop_id"] in (origin, dest) and r["trip_id"] in trip_days:
            legs.setdefault(r["trip_id"], {})[r["stop_id"]] = (
                int(r["stop_sequence"]), secs(r["arrival_time"]), secs(r["departure_time"]))

    now = time.time()
    out = []
    for trip, st in legs.items():
        if origin not in st or dest not in st or st[origin][0] >= st[dest][0]:
            continue  # doesn't serve both, or runs the other way
        for day in trip_days[trip]:
            base = service_base(day)
            dep, arr = base + st[origin][2], base + st[dest][1]
            if dep >= now - 60:
                out.append((int(dep), int(arr)))
    out.sort()
    print(" ".join(f"{d}:{a}" for d, a in out[:count]))


if __name__ == "__main__":
    main()
