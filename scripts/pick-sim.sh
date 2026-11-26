#!/bin/bash
# Друкує UDID придатного iPhone-симулятора (SIM_DEVICE — частина назви, наприклад "iPhone 17").
python3 - "$SIM_DEVICE" <<'PY'
import json, os, subprocess, sys
want = sys.argv[1] if len(sys.argv) > 1 else ""
data = json.loads(subprocess.check_output(["xcrun", "simctl", "list", "devices", "available", "-j"]))
base = os.path.expanduser("~/Library/Developer/CoreSimulator/Devices")
cands = []
for runtime, devs in data["devices"].items():
    if "iOS" not in runtime: continue
    for d in devs:
        if not d["name"].startswith("iPhone"): continue
        if want and want not in d["name"]: continue
        if not os.path.isdir(os.path.join(base, d["udid"], "data")): continue   # зламані пристрої пропускаємо
        # пріоритет: звичайна модель з числом у назві, без Pro/Duo/Air; потім решта
        plain = not any(x in d["name"] for x in ("Pro", "Duo", "Air", "Plus"))
        cands.append((runtime, plain, -len(d["name"]), d["name"], d["udid"]))
if not cands: sys.exit("Немає придатних iPhone-симуляторів. Створіть у Xcode -> Window -> Devices and Simulators")
cands.sort()
print(cands[-1][4])
PY
