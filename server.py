import http.server
import socketserver
import json
import os
import subprocess
import re
import urllib.parse

PORT = 5000

def resolve_leaks(report, fallback_bin):
    user_leaks = []
    user_leaked_bytes = 0

    for leak in report.get("leaks", []):
        binary = leak.get("binary") or fallback_bin
        addr = leak.get("offset") or leak.get("caller")

        if binary and any(lib in binary for lib in ("/lib/", "libc.so", "libstdc++.so")):
            continue

        loc = ""
        line_num = None
        if binary and addr and addr != "0x0" and os.path.exists(binary):
            res = subprocess.run(
                ["addr2line", "-f", "-C", "-p", "-e", binary, addr],
                capture_output=True, text=True
            )
            out = res.stdout.strip()
            if out and "??" not in out and "/libio/" not in out and "/stdlib/" not in out:
                loc = out
                m = re.search(r":(\d+)", out)
                if m:
                    line_num = int(m.group(1))

        if loc:
            leak["location"] = loc
            leak["line"] = line_num
            user_leaks.append(leak)
            user_leaked_bytes += leak.get("size", 0)

    report["leaks"] = user_leaks
    report["leaked_bytes"] = user_leaked_bytes

def compile_and_profile(source_file, display_name):
    if not os.path.exists("profiler.so"):
        subprocess.run(["gcc", "-shared", "-fPIC", "profiler.c", "-o", "profiler.so", "-ldl", "-lpthread"], check=True)

    with open(source_file, "rb") as f:
        raw_bytes = f.read()

    source_text = raw_bytes.decode("utf-8", errors="replace")
    is_cpp = source_file.lower().endswith((".cpp", ".cc", ".cxx")) or b"<iostream>" in raw_bytes
    compiler = "g++" if is_cpp else "gcc"
    out_bin = "./custom_target"

    comp = subprocess.run([compiler, "-g", "-no-pie", source_file, "-o", out_bin], capture_output=True, text=True)
    if comp.returncode != 0:
        return 400, {"error": f"{compiler.upper()} Compilation Error:\n{comp.stderr}"}

    env = os.environ.copy()
    env["LD_PRELOAD"] = "./profiler.so"
    try:
        proc = subprocess.run([out_bin], env=env, input="", capture_output=True, text=True, timeout=5)
    except subprocess.TimeoutExpired:
        return 400, {"error": "Execution Timed Out (5s): Remove scanf/cin or infinite loops."}

    with open("report.json", "r") as f:
        report = json.load(f)
    resolve_leaks(report, out_bin)
    report["target_program"] = display_name
    report["console_output"] = proc.stdout + proc.stderr
    report["source_code"] = source_text
    return 200, report


class ProfilerHandler(http.server.SimpleHTTPRequestHandler):
    def send_json(self, status_code, payload):
        self.send_response(status_code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(json.dumps(payload).encode("utf-8"))

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path
        qs = urllib.parse.parse_qs(parsed.query)

        if path == "/" or path == "/index.html":
            self.path = "/index.html"
            return super().do_GET()

        elif path == "/api/files":
            ignored = {"profiler.c", "uploaded_target.c", "uploaded_target.cpp"}
            files = sorted([
                f for f in os.listdir(".")
                if f.endswith((".c", ".cpp")) and f not in ignored
            ])
            self.send_json(200, {"files": files})

        elif path == "/api/run-file":
            fname = os.path.basename(qs.get("name", [""])[0])
            if not fname or not os.path.exists(fname):
                self.send_json(404, {"error": f"File '{fname}' not found in workspace."})
                return
            try:
                code, res = compile_and_profile(fname, fname)
                self.send_json(code, res)
            except Exception as e:
                self.send_json(500, {"error": str(e)})

        else:
            super().do_GET()

    def do_POST(self):
        if self.path == "/api/upload":
            content_length = int(self.headers.get("Content-Length", 0))
            content_type = self.headers.get("Content-Type", "")
            body = self.rfile.read(content_length)

            boundary_match = re.search(r"boundary=(.+)", content_type)
            if not boundary_match:
                self.send_json(400, {"error": "Invalid upload format"})
                return

            boundary = boundary_match.group(1).encode("utf-8")
            parts = body.split(b"--" + boundary)
            file_content = None
            filename = "uploaded_target.c"

            for part in parts:
                if b"filename=" in part:
                    header_end = part.find(b"\r\n\r\n")
                    headers_raw = part[:header_end].decode("utf-8", errors="ignore")
                    fn_match = re.search(r'filename="([^"]+)"', headers_raw)
                    if fn_match:
                        filename = os.path.basename(fn_match.group(1))
                    file_content = part[header_end + 4:].rstrip(b"\r\n")
                    break

            if file_content is None:
                self.send_json(400, {"error": "No file received"})
                return

            is_cpp = filename.lower().endswith((".cpp", ".cc", ".cxx")) or b"<iostream>" in file_content
            temp_file = "uploaded_target.cpp" if is_cpp else "uploaded_target.c"
            with open(temp_file, "wb") as f:
                f.write(file_content)

            try:
                code, res = compile_and_profile(temp_file, filename)
                self.send_json(code, res)
            except Exception as e:
                self.send_json(500, {"error": str(e)})


if __name__ == "__main__":
    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(("", PORT), ProfilerHandler) as httpd:
        print(f"\n🚀 Heap Profiler Web Dashboard is running!")
        print(f"👉 Open in your Windows Browser: http://localhost:{PORT}\n")
        httpd.serve_forever()
