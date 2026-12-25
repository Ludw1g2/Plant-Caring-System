"""Local serial dashboard. No commands are written to the development board."""
from collections import deque
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import argparse
import json
import math
import re
import threading
import time
import serial
from serial.tools import list_ports

ROOT = Path(__file__).resolve().parent
PATTERN = re.compile(r"^(SOIL_RAW|LIGHT_RAW|WATER_DISTANCE_MM)\s+value=(NA|\d+)\s+read=(\w+)\s+state=(\w+)(?:\s+ao_guard=(\w+))?")
KEYS = {"SOIL_RAW": "soil", "LIGHT_RAW": "light", "WATER_DISTANCE_MM": "water"}


class Bridge:
    def __init__(self):
        self.lock = threading.RLock()
        self.worker = None
        self.stop = threading.Event()
        self.serial = None
        self.mode = "offline"
        self.port = ""
        self.error = ""
        self.scenario = "normal"
        self.reset()

    def reset(self):
        self.channels = {}
        self.history = {key: deque(maxlen=120) for key in KEYS.values()}
        self.logs = deque(maxlen=100)
        self.events = deque(maxlen=30)
        self.count = 0
        self.uart_fault = None

    def ingest(self, line):
        line = line.strip().rstrip("\\")
        if not line:
            return
        with self.lock:
            now = time.time()
            self.logs.append({"time": now, "text": line[:500]})
            found = PATTERN.match(line)
            if found:
                name, raw, read, state, guard = found.groups()
                key = KEYS[name]
                previous = self.channels.get(key)
                input_match = re.search(r"\binput=(\w+)", line)
                point = {"time": now, "value": None if raw == "NA" else int(raw),
                         "read": read, "state": state, "guard": guard}
                point["input"] = input_match.group(1) if input_match else None
                if not previous or (previous["state"], previous["read"]) != (state, read):
                    self.events.appendleft({"time": now, "channel": key, "state": state, "read": read})
                self.channels[key] = point
                self.history[key].append(point.copy())
                self.count += 1
            elif line.startswith("UART_FAULT_LATCH="):
                try:
                    self.uart_fault = int(line.split("=")[1])
                except ValueError:
                    pass

    def disconnect(self):
        self.stop.set()
        if self.worker:
            self.worker.join(timeout=2)
            if self.worker.is_alive():
                raise RuntimeError("采集线程尚未停止，请稍后重试")
        if self.serial:
            self.serial.close()
        with self.lock:
            self.serial = None
            self.worker = None
            self.mode = "offline"

    def connect(self, port):
        if port not in [item.device for item in list_ports.comports()]:
            raise ValueError("该串口未连接，请刷新端口列表")
        self.disconnect()
        device = serial.Serial()
        device.port = port
        device.baudrate = 115200
        device.timeout = .2
        device.dtr = False
        device.rts = False
        try:
            device.open()
        except Exception:
            device.close()
            raise
        with self.lock:
            self.reset()
            self.serial = device
            self.port = port
            self.error = ""
            self.mode = "serial"
            self.stop = threading.Event()
        self.worker = threading.Thread(target=self.read_loop, daemon=True)
        self.worker.start()

    def read_loop(self):
        buffer = ""
        try:
            while not self.stop.is_set():
                data = self.serial.read(1024)
                if data:
                    buffer += data.decode("ascii", errors="replace")
                    while "\n" in buffer:
                        line, buffer = buffer.split("\n", 1)
                        self.ingest(line)
                    # Discard an overlong partial line and report it, never treat it as data.
                    if len(buffer) > 8192:
                        buffer = ""
                        self.ingest("HOST_WARNING serial partial line discarded")
        except (serial.SerialException, OSError) as exc:
            with self.lock:
                self.error = "串口连接中断，请检查 USB 连接后重新连接。 " + str(exc)
                self.mode = "offline"
        finally:
            if self.serial:
                self.serial.close()

    def demo(self):
        self.disconnect()
        with self.lock:
            self.reset()
            self.mode = "demo"
            self.port = ""
            self.error = ""
            self.scenario = "normal"
            self.stop = threading.Event()
        self.worker = threading.Thread(target=self.demo_loop, daemon=True)
        self.worker.start()

    def demo_loop(self):
        index = 0
        while not self.stop.is_set():
            with self.lock:
                scenario = self.scenario
            soil = round(900 + math.sin(index / 3) * 90)
            light = 1680 + index % 25
            distance = round(200 + math.sin(index / 4) * 18)
            if scenario == "wet":
                soil = 280 + index % 20
            elif scenario == "dry":
                soil = 1840 + index % 30
            elif scenario == "water":
                distance = 540 + index % 15
            elif scenario == "fault":
                distance = None
            elif scenario == "sunny":
                light = 100 + index % 20
            elif scenario == "dark":
                light = 1650 + index % 25
            state = "ALARM" if soil < 400 or soil >= 1800 else "NORMAL"
            self.ingest(f"SOIL_RAW value={soil} read=OK state={state} ao_guard=RANGE_CHECK_ONLY")
            light_state = "BRIGHT" if 90 <= light <= 130 else "DARK"
            self.ingest(f"LIGHT_RAW value={light} read=OK state={light_state} input=ADC_BANDS")
            if distance is None:
                self.ingest("WATER_DISTANCE_MM value=NA read=TIMEOUT state=FAULT")
            else:
                state = "NORMAL" if 90 <= distance <= 250 else "ALARM"
                self.ingest(f"WATER_DISTANCE_MM value={distance} read=OK state={state}")
            self.ingest("UART_FAULT_LATCH=0")
            index += 1
            self.stop.wait(1)

    def snapshot(self):
        with self.lock:
            return {"mode": self.mode, "port": self.port, "error": self.error,
                    "channels": self.channels.copy(),
                    "history": {k: list(v) for k, v in self.history.items()},
                    "logs": list(self.logs), "events": list(self.events),
                    "count": self.count, "uart_fault": self.uart_fault,
                    "server_time": time.time(), "scenario": self.scenario}


bridge = Bridge()
operation_lock = threading.Lock()


class Handler(SimpleHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def json_response(self, payload, status=200):
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = self.path.split("?")[0]
        if path == "/api/state":
            return self.json_response(bridge.snapshot())
        if path == "/api/ports":
            ports = sorted(list_ports.comports())
            return self.json_response([{"device": p.device, "description": p.description}
                                       for p in ports])
        files = {"/": "index.html", "/index.html": "index.html",
                 "/style.css": "style.css", "/app.js": "app.js",
                 "/garden3d.js": "garden3d.js",
                 "/shade-logic.js": "shade-logic.js", "/light-level.js": "light-level.js",
                 "/vendor/three.module.js": "vendor/three.module.js",
                 "/vendor/three.core.js": "vendor/three.core.js"}
        if path not in files:
            return self.send_error(404)
        file = ROOT / files[path]
        data = file.read_bytes()
        self.send_response(200)
        mime = {".html": "text/html", ".css": "text/css", ".js": "text/javascript"}
        self.send_header("Content-Type", mime[file.suffix] + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        # Local-only service. Reject cross-origin commands and unexpected body types.
        origin = self.headers.get("Origin")
        if origin and origin != "http://" + self.headers.get("Host", ""):
            return self.json_response({"error": "来源不匹配"}, 403)
        if not self.headers.get("Content-Type", "").startswith("application/json"):
            return self.json_response({"error": "需要 JSON 请求"}, 415)
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if length < 0 or length > 2048:
                raise ValueError("请求过长")
            data = json.loads(self.rfile.read(length) or b"{}")
            with operation_lock:
                if self.path == "/api/connect":
                    bridge.connect(str(data.get("port", "")))
                elif self.path == "/api/disconnect":
                    bridge.disconnect()
                elif self.path == "/api/demo":
                    bridge.demo()
                elif self.path == "/api/scenario":
                    scenario = data.get("scenario")
                    if bridge.mode != "demo" or scenario not in ("normal", "wet", "dry", "water", "fault", "sunny", "dark"):
                        raise ValueError("请先进入演示模式")
                    with bridge.lock:
                        bridge.scenario = scenario
                else:
                    return self.json_response({"error": "接口不存在"}, 404)
            self.json_response({"ok": True})
        except (ValueError, serial.SerialException, OSError, RuntimeError) as exc:
            self.json_response({"error": str(exc)}, 400)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"Plant dashboard http://127.0.0.1:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        bridge.disconnect()
        server.server_close()
