#!/usr/bin/env python3
"""
Kiểm tra sơ đồ Wokwi (diagram.json) có nối đúng với các chân khai báo trong sketch.ino không.

    python kiem_tra_noi_day.py                      # kiểm diagram.json + sketch.ino cùng thư mục
    python kiem_tra_noi_day.py diagram.json sketch.ino
    python kiem_tra_noi_day.py --bang               # in thêm bảng nối dây theo từng lỗ breadboard

Cách làm: dựng "mạng nối" (net) từ mọi dây, cộng với quy tắc của breadboard (5 lỗ a-e cùng cột ở
nửa trên thông nhau, 5 lỗ f-j cùng cột ở nửa dưới thông nhau, mỗi thanh nguồn thông dọc) và cấu tạo
nút nhấn (1.l-1.r luôn thông, 2.l-2.r luôn thông, bấm thì 1 thông 2). Sau đó kiểm từng linh kiện.
Chỉ dùng thư viện chuẩn của Python.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
DIAGRAM = args[0] if len(args) > 0 else os.path.join(HERE, "diagram.json")
SKETCH = args[1] if len(args) > 1 else os.path.join(HERE, "sketch.ino")
SHOW_TABLE = "--bang" in sys.argv

errors, oks = [], []


def ok(msg):
    oks.append(msg)


def err(msg):
    errors.append(msg)


# ------------------------------------------------------------------ đọc sketch
src = open(SKETCH, encoding="utf-8").read()
pins = {m.group(1): int(m.group(2)) for m in re.finditer(r"const int (PIN_[A-Z_]+)\s*=\s*(\d+);", src)}
gnd_block = re.search(r"GND_PINS\[\]\s*=\s*\{(.*?)\};", src, re.S).group(1)
gnd_pins = [int(x) for x in re.findall(r"^\s*(\d+),", gnd_block, re.M)]
need = ["PIN_RELAY_LOCK", "PIN_RELAY_ALARM", "PIN_LED_RED", "PIN_LED_GREEN",
        "PIN_BUZZER", "PIN_BTN_EXIT", "PIN_BTN_LOCK", "PIN_PIR"]
for n in need:
    if n not in pins:
        sys.exit(f"Không tìm thấy {n} trong {SKETCH}")
# GND phụ theo thứ tự trong code: LED đỏ, LED xanh, nút EXIT, nút LOCK, PIR
G_RED, G_GREEN, G_EXIT, G_LOCK, G_PIR = gnd_pins

# ------------------------------------------------------------------ đọc diagram
d = json.load(open(DIAGRAM, encoding="utf-8"))
parts = {p["id"]: p for p in d["parts"]}
esp_id = next(p["id"] for p in d["parts"] if "esp32" in p["type"])
bb_ids = {p["id"] for p in d["parts"] if p["type"] == "wokwi-breadboard"}

parent = {}


def find(x):
    parent.setdefault(x, x)
    while parent[x] != x:
        parent[x] = parent[parent[x]]
        x = parent[x]
    return x


def union(a, b):
    parent[find(a)] = find(b)


def node(ep):
    """Quy một đầu dây "part:pin" về nút điện: lỗ breadboard -> cả dải 5 lỗ; GND.x của ESP32 -> GND."""
    part, _, pin = ep.partition(":")
    if part in bb_ids:
        m = re.match(r"^(\d+)([tb])\.([a-j])$", pin)
        if m:
            return f"{part}:col{m.group(1)}{m.group(2)}"
        m = re.match(r"^(tp|tn|bp|bn)\.\d+$", pin)
        if m:
            return f"{part}:rail-{m.group(1)}"
        raise ValueError(f"Không hiểu lỗ breadboard {ep}")
    if part == esp_id:
        if pin.startswith("GND"):
            return f"{esp_id}:GND"
        if pin in ("5V", "VIN"):
            return f"{esp_id}:5V"
    return ep


wires = [(c[0], c[1]) for c in d["connections"] if not c[0].startswith("$") and not c[1].startswith("$")]
for a, b in wires:
    union(node(a), node(b))
# nút nhấn: hai chân cùng số luôn thông nhau
for p in d["parts"]:
    if p["type"] == "wokwi-pushbutton":
        union(f'{p["id"]}:1.l', f'{p["id"]}:1.r')
        union(f'{p["id"]}:2.l', f'{p["id"]}:2.r')


def net(ep):
    return find(node(ep))


def esp_pins_in(n):
    """Các chân ESP32 nằm trong mạng n."""
    out = set()
    for k in list(parent):
        if k.startswith(esp_id + ":") and find(k) == n:
            out.add(k.split(":", 1)[1])
    return out


def esp(pin):
    return net(f"{esp_id}:{pin}")


GND, V5 = esp("GND"), esp("5V")

# ------------------------------------------------------------------ chập mạch
for n in {find(k) for k in parent}:
    e = esp_pins_in(n)
    if len(e) > 1:
        err(f"CHẬP: các chân ESP32 {sorted(e)} bị nối chung một mạng")

# ------------------------------------------------------------------ LED + điện trở
resistors = [p for p in d["parts"] if p["type"] == "wokwi-resistor"]
leds = {p["attrs"].get("color"): p for p in d["parts"] if p["type"] == "wokwi-led"}
if "yellow" in leds:
    err("Sơ đồ còn LED vàng: đã bỏ LED vàng, báo động chỉ dùng LED đỏ + còi + relay 2")
for color, sig, gpin, label in (("red", pins["PIN_LED_RED"], G_RED, "LED đỏ"),
                                ("green", pins["PIN_LED_GREEN"], G_GREEN, "LED xanh"),
                                ):
    led = leds.get(color)
    if not led:
        err(f"{label}: không có trong sơ đồ")
        continue
    a, c = net(f'{led["id"]}:A'), net(f'{led["id"]}:C')
    good = True
    if esp_pins_in(c) != {str(gpin)}:
        err(f"{label}: chân âm C phải về D{gpin} (GND phụ), đang nối {sorted(esp_pins_in(c)) or 'không gì'}")
        good = False
    if esp_pins_in(a):
        err(f"{label}: chân dương A nối thẳng vào {sorted(esp_pins_in(a))}, thiếu điện trở hạn dòng")
        good = False
    via = [r for r in resistors if {net(f'{r["id"]}:1'), net(f'{r["id"]}:2')} == {a, esp(str(sig))}]
    if not via:
        err(f"{label}: không có điện trở nối giữa D{sig} và chân dương A (LED cắm ngược cực hoặc sai chân?)")
        good = False
    else:
        val = via[0]["attrs"].get("value", "?")
        if val != "220":
            err(f"{label}: điện trở {via[0]['id']} là {val}Ω, mạch thật dùng 220Ω")
            good = False
    if good:
        ok(f"{label}: D{sig} -> {via[0]['id']} 220Ω -> A, C -> D{gpin} (GND phụ)")

# ------------------------------------------------------------------ relay
relays = [p for p in d["parts"] if p["type"] == "wokwi-relay-module"]
want = {pins["PIN_RELAY_LOCK"]: "Relay chốt khóa (IN1)", pins["PIN_RELAY_ALARM"]: "Relay báo động (IN2)"}
seen = set()
for r in relays:
    ins = esp_pins_in(net(f'{r["id"]}:IN'))
    gpio = next((int(x) for x in ins if x.isdigit()), None)
    lab = want.get(gpio, f"Relay {r['id']}")
    good = True
    if gpio not in want:
        err(f"{r['id']}: chân IN nối {sorted(ins) or 'không gì'}, phải là D{pins['PIN_RELAY_LOCK']} hoặc D{pins['PIN_RELAY_ALARM']}")
        good = False
    seen.add(gpio)
    if net(f'{r["id"]}:VCC') != V5:
        err(f"{lab}: VCC chưa nối 5V/VIN")
        good = False
    if net(f'{r["id"]}:GND') != GND:
        err(f"{lab}: GND chưa nối GND thật của ESP32")
        good = False
    # Wokwi: mặc định (transistor "npn") IN mức LOW thì COM nối NO, tức kích mức LOW;
    # "pnp" đảo lại. Phải khớp với RELAY_ACTIVE_LOW trong code.
    active_low_code = re.search(r"RELAY_ACTIVE_LOW\s*=\s*(true|false)", src).group(1) == "true"
    active_low_part = r.get("attrs", {}).get("transistor", "npn") != "pnp"
    if active_low_code != active_low_part:
        err(f"{lab}: relay Wokwi kích mức {'LOW' if active_low_part else 'HIGH'} nhưng code đặt RELAY_ACTIVE_LOW = {str(active_low_code).lower()}")
        good = False
    if good:
        ok(f"{lab}: IN -> D{gpio}, VCC -> 5V, GND -> GND, kích mức {'LOW' if active_low_part else 'HIGH'} khớp code")
for g in want:
    if g not in seen:
        err(f"Thiếu relay có IN nối D{g}")

# ------------------------------------------------------------------ nút nhấn
for gp, gg, label in ((pins["PIN_BTN_EXIT"], G_EXIT, "Nút EXIT"), (pins["PIN_BTN_LOCK"], G_LOCK, "Nút LOCK")):
    found = False
    for p in d["parts"]:
        if p["type"] != "wokwi-pushbutton":
            continue
        s1, s2 = esp_pins_in(net(f'{p["id"]}:1.l')), esp_pins_in(net(f'{p["id"]}:2.l'))
        if {frozenset(s1), frozenset(s2)} == {frozenset({str(gp)}), frozenset({str(gg)})}:
            ok(f"{label} ({p['id']}): bấm thì nối D{gp} với D{gg} (GND phụ)")
            found = True
    if not found:
        err(f"{label}: không có nút nào nối D{gp} với D{gg} khi bấm")

# ------------------------------------------------------------------ nút giả lập AI Cam (chỉ có ở Wokwi)
for nm, label in (("PIN_SIM_AI_MATCH", "AI Cam: mặt quen"), ("PIN_SIM_AI_UNKNOWN", "AI Cam: mặt lạ"),
                  ("PIN_SIM_AI_NOFACE", "AI Cam: không thấy mặt")):
    m = re.search(nm + r"\s*=\s*(\d+);", src)
    if not m:
        err(f"{label}: sketch thiếu {nm}")
        continue
    gp, hit = m.group(1), False
    for p in d["parts"]:
        if p["type"] != "wokwi-pushbutton":
            continue
        s1, s2 = net(f'{p["id"]}:1.l'), net(f'{p["id"]}:2.l')
        if esp_pins_in(s1) == {gp} and s2 == GND or esp_pins_in(s2) == {gp} and s1 == GND:
            hit = True
            ok(f"{label} ({p['id']}): bấm thì nối D{gp} xuống GND")
    if not hit:
        err(f"{label}: không có nút nối D{gp} với GND")

# ------------------------------------------------------------------ PIR, còi
pir = next((p for p in d["parts"] if p["type"] == "wokwi-pir-motion-sensor"), None)
if pir:
    o, g, v = (esp_pins_in(net(f'{pir["id"]}:{x}')) for x in ("OUT", "GND", "VCC"))
    if o == {str(pins["PIN_PIR"])} and g == {str(G_PIR)} and net(f'{pir["id"]}:VCC') == V5:
        ok(f"PIR: OUT -> D{pins['PIN_PIR']}, GND -> D{G_PIR} (GND phụ), VCC -> 5V")
    else:
        err(f"PIR: OUT={sorted(o)} GND={sorted(g)} VCC={sorted(v)}; cần OUT=D{pins['PIN_PIR']}, GND=D{G_PIR}, VCC=5V")
else:
    err("Không có cảm biến PIR")
bz = next((p for p in d["parts"] if p["type"] == "wokwi-buzzer"), None)
if bz:
    plus, minus = esp_pins_in(net(f'{bz["id"]}:2')), net(f'{bz["id"]}:1')
    if plus == {str(pins["PIN_BUZZER"])} and minus == GND:
        ok(f"Còi: chân 2 (+) -> D{pins['PIN_BUZZER']}, chân 1 (−) -> GND thật")
    else:
        err(f"Còi: chân 2 (+) phải về D{pins['PIN_BUZZER']} và chân 1 (−) về GND thật")
else:
    err("Không có còi")

# ------------------------------------------------------------------ bảng nối dây
if SHOW_TABLE:
    print("Vị trí chân linh kiện trên breadboard và dây nối (theo diagram.json):")
    for a, b in wires:
        print(f"  {a:<14} <-> {b}")
    print()

for m in oks:
    print("ĐÚNG ", m)
for m in errors:
    print("SAI  ", m)
print()
print(f"Kết quả: {len(oks)} đúng, {len(errors)} sai -> {'ĐẠT' if not errors else 'CHƯA ĐẠT'}")
sys.exit(1 if errors else 0)
