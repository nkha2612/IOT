"""Thống kê một lần chạy dài (nghiệm thu "Theo dõi bình thường": >= 2 giờ, ~1.440 mẫu).

  python tools/thong_ke_chay_dai.py logs/chay_dai_2h.txt [--api http://127.0.0.1:8000] [--out bao_cao.md]

Đầu vào: log Serial do tools/serial_log.py ghi (laptop) + lịch sử trên backend (/api/history).
Laptop vừa ghi log vừa chạy backend nên hai mốc thời gian cùng một đồng hồ:
  độ trễ = received_at (backend nhận) - thời điểm dòng [DO] xuất hiện trên Serial (ESP32 vừa đo).
Kết quả: số mẫu kỳ vọng / ESP32 đo / backend nhận, mẫu mất, tỷ lệ lỗi cảm biến, độ trễ
(trung vị, p95, lớn nhất, số mẫu > 10 s), sự cố mạng, mẫu demo – in dạng bảng Markdown.
"""

import argparse
import json
import re
import statistics
import sys
import urllib.parse
import urllib.request
from datetime import datetime, timedelta, timezone

HEADER_RE = re.compile(r"bat dau (\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2})")
LINE_RE = re.compile(r"^\[\s*([\d.]+)\] (.*)$")
DO_RE = re.compile(r"\[DO\] #(\d+) up=(\d+)s \| .*DHT22=(\S+) BH1750=(\S+)")
BOOT_RE = re.compile(r"boot_id=([0-9a-f]{8})")
SAMPLE_PERIOD_S = 5
LATENCY_TARGET_S = 10


def parse_log(path):
    start = None
    samples = []  # (local datetime, seq, dht, bh, boot_id or None, is_demo)
    events = {"server_fail": 0, "wifi_lost": 0, "reboot": 0}
    boot = None
    with open(path, encoding="utf-8", errors="replace") as f:
        for raw in f:
            raw = raw.rstrip("\n")
            if start is None:
                h = HEADER_RE.search(raw)
                if h:
                    start = datetime.strptime(h.group(1), "%Y-%m-%d %H:%M:%S").astimezone()
                continue
            m = LINE_RE.match(raw)
            if not m:
                continue
            t, text = float(m.group(1)), m.group(2)
            b = BOOT_RE.search(text)
            if b:
                if boot and b.group(1) != boot:
                    events["reboot"] += 1
                boot = b.group(1)
            if "[SERVER] KHONG" in text:
                events["server_fail"] += 1
            if "[WIFI] Mat ket noi" in text:
                events["wifi_lost"] += 1
            d = DO_RE.search(text)
            if d:
                samples.append((start + timedelta(seconds=t), int(d.group(1)), d.group(3), d.group(4), boot,
                                "| DEMO " in text))
    if start is None:
        sys.exit(f"{path}: khong thay dong tieu de cua serial_log.py ('# COMx ... bat dau ...')")
    return start, samples, events


def fetch_history(api, start, end, device_id):
    q = urllib.parse.urlencode({"from": start.isoformat(), "to": end.isoformat(), "device_id": device_id})
    with urllib.request.urlopen(f"{api}/api/history?{q}", timeout=30) as r:
        return json.loads(r.read().decode("utf-8"))["items"]


def pct(values, p):
    if not values:
        return float("nan")
    s = sorted(values)
    return s[min(len(s) - 1, int(round(p / 100 * (len(s) - 1))))]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--api", default="http://127.0.0.1:8000")
    ap.add_argument("--device", default="esp32-phong01")
    ap.add_argument("--out", help="ghi bang ket qua ra file Markdown")
    a = ap.parse_args()

    start, samples, events = parse_log(a.log)
    if not samples:
        sys.exit("Log khong co dong [DO] nao")
    first, last = samples[0][0], samples[-1][0]
    duration = (last - first).total_seconds() + SAMPLE_PERIOD_S

    items = fetch_history(a.api, first - timedelta(minutes=1), last + timedelta(minutes=1), a.device)
    # Ghép theo (boot_id, seq); log không ghi boot_id (bắt đầu ghi giữa chừng) thì ghép theo seq.
    by_key = {(it["boot_id"], it["seq"]): it for it in items}
    by_seq = {}
    for it in items:
        by_seq.setdefault(it["seq"], it)

    latencies, missing = [], []
    for when, seq, _dht, _bh, boot, is_demo in samples:
        it = by_key.get((boot, seq)) if boot else by_seq.get(seq)
        if not it:
            missing.append(seq)
            continue
        recv = datetime.fromisoformat(it["received_at"].replace("Z", "+00:00")).astimezone()
        latencies.append((recv - when).total_seconds())

    n = len(samples)
    expected = int(duration // SAMPLE_PERIOD_S)
    dht_err = sum(1 for s in samples if s[2] != "OK")
    bh_err = sum(1 for s in samples if s[3] != "OK")
    demo = sum(1 for s in samples if s[5])
    over = sum(1 for x in latencies if x > LATENCY_TARGET_S)
    seqs = [s[1] for s in samples]
    gaps = sum(1 for x, y in zip(seqs, seqs[1:]) if y != x + 1 and y != 1)

    rows = [
        ("Thoi gian chay", f"{duration / 3600:.2f} gio ({first:%d/%m %H:%M:%S} -> {last:%H:%M:%S})"),
        ("Mau ky vong (5 s/mau)", f"{expected}"),
        ("ESP32 da do (dong [DO])", f"{n} ({n / expected * 100:.1f} % ky vong)" if expected else f"{n}"),
        ("Backend da nhan", f"{n - len(missing)} ({(n - len(missing)) / n * 100:.2f} %)"),
        ("Mau mat (do ma khong toi backend)", f"{len(missing)}" + (f" – seq {missing[:10]}{'…' if len(missing) > 10 else ''}" if missing else "")),
        ("seq nhay coc tren ESP32", f"{gaps}"),
        ("Loi doc DHT22", f"{dht_err} ({dht_err / n * 100:.2f} %)"),
        ("BH1750 khong OK", f"{bh_err} ({bh_err / n * 100:.2f} %)"),
        ("Do tre do -> backend nhan: trung vi", f"{statistics.median(latencies):.2f} s" if latencies else "-"),
        ("Do tre: p95 / lon nhat", f"{pct(latencies, 95):.2f} s / {max(latencies):.2f} s" if latencies else "-"),
        (f"Mau tre > {LATENCY_TARGET_S} s (muc tieu <= {LATENCY_TARGET_S} s)", f"{over}"),
        ("Su co: [SERVER] KHONG / [WIFI] mat / khoi dong lai", f"{events['server_fail']} / {events['wifi_lost']} / {events['reboot']}"),
        ("Mau demo trong lan chay", f"{demo}" + (" (nen chay dai khi KHONG demo)" if demo else "")),
    ]
    lines = ["| Chi so | Ket qua |", "| --- | --- |"] + [f"| {k} | {v} |" for k, v in rows]
    lines.append("")
    lines.append("Do tre chi tinh toi luc backend nhan; website lay du lieu moi 3 s nen hien thi tre them toi da ~3 s.")
    report = "\n".join(lines)
    print(report)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(f"# Thong ke chay dai – {a.log}\n\n{report}\n")
        print(f"\nDa ghi {a.out}")


if __name__ == "__main__":
    main()
