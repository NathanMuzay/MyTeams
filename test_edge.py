#!/usr/bin/env python3
"""
Edge case & persistence tests — aligned with real Epitech lib protocol codes.
"""
import socket, subprocess, time, signal, os, sys, shutil

SERVER_BIN = "./myteams_server"
PORT       = 4260
SAVE_DIR   = "./save"

if os.path.isdir(SAVE_DIR):
    shutil.rmtree(SAVE_DIR)
os.makedirs(SAVE_DIR, exist_ok=True)

PASS = FAIL = 0

def sr(s, cmd, delay=0.15):
    s.sendall((cmd + "\n").encode())
    time.sleep(delay)
    try:    return s.recv(4096).decode()
    except: return ""

def drain(s, timeout=0.15):
    old = s.gettimeout()
    s.settimeout(timeout)
    buf = ""
    try:
        while True:
            chunk = s.recv(4096).decode()
            if not chunk: break
            buf += chunk
    except: pass
    s.settimeout(old)
    return buf

def conn():
    s = socket.socket()
    s.connect(("127.0.0.1", PORT))
    s.settimeout(2.0)
    return s

def check(label, resp_or_bool, *expected_codes):
    global PASS, FAIL
    if isinstance(resp_or_bool, bool):
        ok = resp_or_bool
        display = "ok" if ok else "FAIL"
    else:
        lines = [l.strip() for l in resp_or_bool.splitlines() if l.strip()]
        ok = any(l.startswith(str(c)) for l in lines for c in expected_codes)
        display = (lines[0] if lines else "(empty)")[:60]
    sym = "✅" if ok else "❌"
    print(f"  {sym}  {label:<47}  {display}")
    if ok: PASS += 1
    else:  FAIL += 1
    return ok

def get_uuid(resp):
    """Extract first UUID from any 2xx line, ignoring 3xx push events."""
    for line in resp.splitlines():
        line = line.strip()
        if line and line[0] == "2":
            for p in line.split('"'):
                if len(p) == 36 and p.count('-') == 4:
                    return p
    return ""

def start_server():
    p = subprocess.Popen([SERVER_BIN, str(PORT)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        env={**__import__("os").environ, "LD_LIBRARY_PATH": "./libs/myteams"})
    time.sleep(0.4)
    return p

def stop_server(p):
    p.send_signal(signal.SIGINT)
    try:   p.wait(timeout=2)
    except subprocess.TimeoutExpired: p.kill()

print("═" * 62)
print("  MyTeams — edge case & persistence test suite")
print("═" * 62)

p = start_server()

# ── 1. Pre-login security ─────────────────────────────────────────
print("\n── 1. Pre-login security ──────────────────────────────────────")
s = conn()
check("USERS before login → 400",     sr(s, "103"),           400)
check("LIST before login → 400",      sr(s, "112"),           400)
check("INFO before login → 400",      sr(s, "113"),           400)
check("SEND before login → 400",      sr(s, '105 "x" "hi"'),  400)
check("SUBSCRIBE before login → 400", sr(s, '107 "x"'),       400)
s.close()

# ── 2. String length limits ───────────────────────────────────────
print("\n── 2. String length limits ────────────────────────────────────")
s = conn()
check("LOGIN 33-char name → 400",
      sr(s, '101 "' + 'A'*33 + '"'), 400)
check("LOGIN 32-char name → 200",
      sr(s, '101 "' + 'B'*32 + '"'), 200)
check("SEND 513-char body → 400",
      sr(s, '105 "00000000-0000-0000-0000-000000000000" "' + 'X'*513 + '"'), 400)
s.close()

# ── 3. Bad argument counts ────────────────────────────────────────
print("\n── 3. Missing / bad arguments ─────────────────────────────────")
s = conn()
sr(s, '101 "argtest"'); drain(s)
check("LOGIN no args → 400",           sr(s, "101"),    400)
check("SUBSCRIBE no args → 400",       sr(s, "107"),    400)
check("CREATE no args → 400",          sr(s, "111"),    400)
check("USER no uuid → 400",            sr(s, "104"),    400)
check("MESSAGES no uuid → 400",        sr(s, "106"),    400)
check("UNSUBSCRIBE no args → 400",     sr(s, "109"),    400)
check("Unknown opcode 999 → 400",      sr(s, "999"),    400)
s.close()

# ── 4. Not-found errors ───────────────────────────────────────────
print("\n── 4. Not-found errors ────────────────────────────────────────")
s = conn()
sr(s, '101 "notfound_user"'); drain(s)
fake = "00000000-0000-0000-0000-000000000000"
check("SUBSCRIBE phantom team → 400",  sr(s, f'107 "{fake}"'),         400)
check("USE phantom team → 400",        sr(s, f'110 "{fake}"'),         400)
check("USER phantom uuid → 400",       sr(s, f'104 "{fake}"'),         400)
check("SEND to phantom user → 400",    sr(s, f'105 "{fake}" "hi"'),    400)
check("MESSAGES phantom user → 400",   sr(s, f'106 "{fake}"'),         400)
s.close()

# ── 5. Security: CREATE without subscription ──────────────────────
print("\n── 5. Security: no CREATE without subscription ─────────────────")
s1 = conn(); s2 = conn()
drain(s1); drain(s2)
sr(s1, '101 "owner_sec"');     drain(s1); drain(s2)
sr(s2, '101 "outsider_sec"');  drain(s1); drain(s2)

r = sr(s1, '111 "SecretTeam" "Private"'); drain(s1); drain(s2)
team_uuid = get_uuid(r)
print(f"    team_uuid  = {team_uuid or '(not found)'}")

sr(s1, f'110 "{team_uuid}"'); drain(s1)
r = sr(s1, '111 "chan_sec" "desc"'); drain(s1); drain(s2)
chan_uuid = get_uuid(r)
print(f"    chan_uuid   = {chan_uuid or '(not found)'}")

# outsider tries channel create (not subscribed)
sr(s2, f'110 "{team_uuid}"'); drain(s2)
r = sr(s2, '111 "hijack_chan" "evil"')
check("Unsubscribed CREATE channel → 400",  r, 400)

# outsider tries thread create
sr(s2, f'110 "{team_uuid}" "{chan_uuid}"'); drain(s2)
r = sr(s2, '111 "hijack_thr" "evil"')
check("Unsubscribed CREATE thread → 400",   r, 400)

# owner creates a thread so outsider can try to comment
sr(s1, f'110 "{team_uuid}" "{chan_uuid}"'); drain(s1)
r = sr(s1, '111 "RealThread" "body"'); drain(s1); drain(s2)
thr_uuid = get_uuid(r)

sr(s2, f'110 "{team_uuid}" "{chan_uuid}" "{thr_uuid}"'); drain(s2)
r = sr(s2, '111 "hijack_cmt"')
check("Unsubscribed CREATE comment → 400",  r, 400)

s1.close(); s2.close()

# ── 6. Subscribe edge cases ───────────────────────────────────────
print("\n── 6. Subscribe edge cases ────────────────────────────────────")
s = conn()
sr(s, '101 "subtest3"'); drain(s)

r = sr(s, '111 "SubTeam2" "desc"'); drain(s)
sub_team = get_uuid(r)

# Creator is auto-subscribed, so double-subscribe should fail
r = sr(s, f'107 "{sub_team}"')
check("Double subscribe → 400",           r, 400)

# Unsubscribe → 226
r = sr(s, f'109 "{sub_team}"')
check("Unsubscribe → 226",                r, 226)

r = sr(s, f'109 "{sub_team}"')
check("Double unsubscribe → 400",         r, 400)

# Re-subscribe → 225
r = sr(s, f'107 "{sub_team}"')
check("Re-subscribe after leave → 225",   r, 225)

# SUBSCRIBED my teams → 202 items
r = sr(s, "108")
check("SUBSCRIBED (my teams) → 202",      r, 202, 200)

# SUBSCRIBED "team_uuid" → 201 items
r = sr(s, f'108 "{sub_team}"')
check("SUBSCRIBED team uuid → 201",       r, 201, 200)

s.close()

# ── 7. LIST and INFO context transitions ──────────────────────────
print("\n── 7. LIST and INFO context transitions ───────────────────────")
s = conn()
sr(s, '101 "ctxtest"'); drain(s)

check("LIST no context → 200/202",     sr(s, "112"),           200, 202)
check("INFO no context (self) → 211",  sr(s, "113"),           211)

r = sr(s, '111 "CtxTeam" "d"'); drain(s)
ct = get_uuid(r)
sr(s, f'110 "{ct}"'); drain(s)
r = sr(s, '111 "CtxChan" "d"'); drain(s)
cc = get_uuid(r)
sr(s, f'110 "{ct}" "{cc}"'); drain(s)
r = sr(s, '111 "CtxThread" "b"'); drain(s)
ch_thr = get_uuid(r)

sr(s, f'110 "{ct}"'); drain(s)
check("LIST channels → 203",           sr(s, "112"),           203)
check("INFO team → 212",               sr(s, "113"),           212)

sr(s, f'110 "{ct}" "{cc}"'); drain(s)
check("LIST threads → 204",            sr(s, "112"),           204)
check("INFO channel → 213",            sr(s, "113"),           213)

sr(s, f'110 "{ct}" "{cc}" "{ch_thr}"'); drain(s)
check("LIST comments → 200/205",       sr(s, "112"),           205, 200)
check("INFO thread → 214",             sr(s, "113"),           214)

sr(s, "110"); drain(s)
check("LIST after clear → 200/202",    sr(s, "112"),           200, 202)

s.close()

# ── 8. Abrupt disconnect → EVT_LOGOUT ────────────────────────────
print("\n── 8. Abrupt disconnect → EVT_LOGOUT ──────────────────────────")
s1 = conn(); s2 = conn()
drain(s1); drain(s2)
sr(s1, '101 "watcher3"');  drain(s1); drain(s2)
sr(s2, '101 "leaver3"');   drain(s1); drain(s2)

s2.close()
time.sleep(0.3)
try:
    evt = s1.recv(4096).decode()
    check("Watcher gets EVT_LOGOUT (302) on TCP close", evt, 302)
except socket.timeout:
    check("Watcher gets EVT_LOGOUT (302) on TCP close", "",   302)

s1.close()
stop_server(p)
time.sleep(0.3)

# ── 9. Persistence: save → restart → full reload ──────────────────
print("\n── 9. Persistence: save → restart → full reload ───────────────")
p = start_server()
s = conn()
drain(s)
sr(s, '101 "persist_u"'); drain(s)

r = sr(s, '111 "PTeam" "Saved team"');        drain(s)
pu_team = get_uuid(r)
sr(s, f'110 "{pu_team}"');                     drain(s)
r = sr(s, '111 "pchan" "Saved channel"');      drain(s)
pu_chan = get_uuid(r)
sr(s, f'110 "{pu_team}" "{pu_chan}"');          drain(s)
r = sr(s, '111 "pthread" "Saved body"');       drain(s)
pu_thr = get_uuid(r)
sr(s, f'110 "{pu_team}" "{pu_chan}" "{pu_thr}"'); drain(s)
sr(s, '111 "saved comment"');                  drain(s)

sr(s, "110"); drain(s)
r_info = sr(s, "113")
my_uuid = get_uuid(r_info)

s_b = conn(); drain(s_b)
r = sr(s_b, '101 "dm_partner"'); drain(s); drain(s_b)
partner_uuid = get_uuid(r)
sr(s, f'105 "{partner_uuid}" "history test"'); drain(s); drain(s_b)
s_b.close()
s.close()

stop_server(p)
time.sleep(0.3)

# Check state.dat was written
state_path = os.path.join(SAVE_DIR, "state.dat")
sz = os.path.getsize(state_path) if os.path.exists(state_path) else 0
ok = sz > 50
sym = "✅" if ok else "❌"
if ok: PASS += 1
else:  FAIL += 1
print(f"  {sym}  {'state.dat written':<47}  {sz} bytes")

# Restart and verify
p2 = start_server()
s2 = conn(); drain(s2)

r = sr(s2, '101 "persist_u"')
reloaded_uuid = get_uuid(r); drain(s2)
check("UUID identical after reload",           reloaded_uuid == my_uuid, True)

r = sr(s2, "112")
check("PTeam present after reload",            pu_team in r,             202)

sr(s2, f'110 "{pu_team}"'); drain(s2)
r = sr(s2, "112")
check("pchan present after reload",            pu_chan  in r,            203)

sr(s2, f'110 "{pu_team}" "{pu_chan}"'); drain(s2)
r = sr(s2, "112")
check("pthread present after reload",          pu_thr  in r,            204)

sr(s2, f'110 "{pu_team}" "{pu_chan}" "{pu_thr}"'); drain(s2)
r = sr(s2, "112")
check("saved comment present after reload",    "saved comment" in r,    205, 200)

r = sr(s2, f'106 "{partner_uuid}"')
check("DM history persists across restart",    "history test" in r,     206)

s2.close()
stop_server(p2)

total = PASS + FAIL
print(f"\n{'═'*62}")
print(f"  Results: {PASS}/{total} passed  "
      f"{'✅  ALL TESTS PASSED' if FAIL == 0 else f'❌  {FAIL} FAILED'}")
print(f"{'═'*62}")
sys.exit(0 if FAIL == 0 else 1)
