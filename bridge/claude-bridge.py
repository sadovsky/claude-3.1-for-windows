#!/usr/bin/env python3
"""Bridge between the Windows 3.1 Claude client (DOSBox COM1 -> TCP) and the claude CLI."""
import socket, subprocess, sys, tempfile, time, unicodedata, re

PORT = 5000
SYSTEM = ("You are Claude, running as Claude 3.1, a native 16-bit application on Microsoft Windows 3.1, "
          "reached over a 9600 baud serial line. Reply in plain ASCII text only: no markdown, "
          "no emoji, no bullet symbols. Keep replies under 70 words. Be warm and a little playful "
          "about the retro setting, but answer the question properly. If asked who you are, you are "
          "Claude 3.1 for Windows; do not mention any other model or version numbers.")
WORKDIR = tempfile.mkdtemp(prefix="claude31-")

def ascii_clean(s):
    for a, b in (("\u2019", "'"), ("\u2018", "'"), ("\u201c", '"'), ("\u201d", '"'),
                 ("\u2014", " - "), ("\u2013", "-"), ("\u2026", "...")):
        s = s.replace(a, b)
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()
    return re.sub(r"[*_`#]", "", s).strip()

def ask(history):
    prompt = "\n".join(("User: " if r == "u" else "Claude: ") + t for r, t in history) + "\nClaude:"
    try:
        r = subprocess.run(["claude", "-p", "--model", "haiku", "--system-prompt", SYSTEM,
                            "--tools", "", "--no-session-persistence"],
                           input=prompt, capture_output=True, text=True, timeout=120, cwd=WORKDIR)
        out = r.stdout.strip() or ("[bridge error: " + r.stderr.strip()[:200] + "]")
    except Exception as e:
        out = "[bridge error: %s]" % e
    return ascii_clean(out)

srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", PORT)); srv.listen(1)
print("bridge listening on 127.0.0.1:%d" % PORT, flush=True)
while True:
    conn, _ = srv.accept()
    print("client connected", flush=True)
    history, buf = [], b""
    try:
        while True:
            d = conn.recv(256)
            if not d: break
            buf += d
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("cp437", "replace").strip()
                if not text: continue
                if text == "\x18":
                    history = []; print("[new chat]", flush=True); continue
                print("> " + text, flush=True)
                history.append(("u", text))
                reply = ask(history)
                history.append(("c", reply))
                print("< " + reply, flush=True)
                data = reply.encode("ascii", "ignore")
                for i in range(0, len(data), 4):        # trickle it out, modem style
                    conn.sendall(data[i:i+4]); time.sleep(0.03)
                conn.sendall(b"\x04")
    except OSError:
        pass
    conn.close()
    print("client disconnected", flush=True)
