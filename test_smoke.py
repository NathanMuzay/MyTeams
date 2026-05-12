#!/usr/bin/env python3
"""
Smoke test suite for myteams_server — aligned with real Epitech lib signatures.

New response codes:
  200 = generic OK / login ack (with UUID)
  201 = user list item         211 = user info (/info)
  202 = team list item         212 = team info (/info)
  203 = channel list item      213 = channel info (/info)
  204 = thread list item       214 = thread info (/info)
  205 = comment list item
  206 = DM history item
  221 = team created           222 = channel created
  223 = thread created         224 = reply created
  225 = subscribed             226 = unsubscribed
  301 = EVT login              302 = EVT logout
  303 = EVT DM                 304 = EVT team created
  307 = EVT channel created    308 = EVT thread created
  309 = EVT reply created
  400 = error
"""
import socket, subprocess, time, signal, os, sys

SERVER_BIN = "./myteams_server"
PORT       = 4250

def sr(s, cmd, delay=0.15):
    s.sendall((cmd + "\n").encode())
    time.sleep(delay)
    try:    return s.recv(4096).decode()
    except: return ""

def conn():
    s = socket.socket()
    s.connect(("127.0.0.1", PORT))
    s.settimeout(2.0)
    return s

def check(label, resp, *expected_codes):
    """Pass if any line starts with any of the expected codes."""
    lines = [l.strip() for l in resp.splitlines() if l.strip()]
    ok = any(l.startswith(str(c)) for l in lines for c in expected_codes)
    sym = "✅" if ok else "❌"
    first = lines[0] if lines else "(empty)"
    print(f"  {sym} {label}: {first[:80]}")
    return ok

def get_uuid(resp):
    """Extract first UUID from any 2xx line."""
    for line in resp.splitlines():
        line = line.strip()
        if line[:1] == "2":
            for p in line.split('"'):
                if len(p) == 36 and p.count('-') == 4:
                    return p
    return ""

all_ok = True

print(f"Starting {SERVER_BIN} on port {PORT}...")
proc = subprocess.Popen([SERVER_BIN, str(PORT)],
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(0.4)
if proc.poll() is not None:
    print("ERROR: server exited immediately")
    sys.exit(1)
print("Server running.\n")

try:
    # ── 1. LOGIN ─────────────────────────────────────────────────
    print("=== Test 1: LOGIN ===")
    s1 = conn()
    r = sr(s1, '101 "alice"')
    all_ok &= check("LOGIN alice", r, 200)
    alice_uuid = get_uuid(r)
    print(f"  alice UUID: {alice_uuid}")

    # ── 2. Double LOGIN → error ───────────────────────────────────
    print("\n=== Test 2: LOGIN again (should error) ===")
    r = sr(s1, '101 "alice"')
    all_ok &= check("ALREADY LOGGED", r, 400)

    # ── 3. USERS ──────────────────────────────────────────────────
    print("\n=== Test 3: USERS ===")
    r = sr(s1, "103")
    all_ok &= check("USERS → 201 items", r, 201)

    # ── 4. Bob logs in, alice gets EVT_LOGIN ──────────────────────
    print("\n=== Test 4: Bob logs in ===")
    s2 = conn()
    r2 = sr(s2, '101 "bob"')
    all_ok &= check("LOGIN bob", r2, 200)
    bob_uuid = get_uuid(r2)
    print(f"  bob UUID: {bob_uuid}")
    time.sleep(0.1)
    try:
        evt = s1.recv(4096).decode()
        all_ok &= check("alice receives EVT_LOGIN(bob)", evt, 301)
    except socket.timeout:
        print("  ❌ alice did NOT receive EVT_LOGIN"); all_ok = False

    # ── 5. CREATE TEAM → 221, bob gets EVT 304 ───────────────────
    print("\n=== Test 5: CREATE TEAM ===")
    r = sr(s1, '111 "Engineering" "Our eng team"')
    all_ok &= check("CREATE TEAM → 221", r, 221)
    team_uuid = get_uuid(r)
    print(f"  team UUID: {team_uuid}")
    time.sleep(0.1)
    try:
        evt = s2.recv(4096).decode()
        all_ok &= check("bob receives EVT_TEAM_CREATED (304)", evt, 304)
    except socket.timeout:
        print("  ❌ bob did NOT receive EVT_TEAM_CREATED"); all_ok = False

    # ── 6. CREATE CHANNEL → 222 (creator auto-subscribed) ────────
    print("\n=== Test 6: CREATE CHANNEL ===")
    r = sr(s1, f'110 "{team_uuid}"')
    all_ok &= check("USE team", r, 200)
    r = sr(s1, '111 "general" "General discussion"')
    all_ok &= check("CREATE CHANNEL → 222", r, 222)
    chan_uuid = get_uuid(r)
    print(f"  channel UUID: {chan_uuid}")

    # ── 7. CREATE THREAD → 223 ────────────────────────────────────
    print("\n=== Test 7: CREATE THREAD ===")
    r = sr(s1, f'110 "{team_uuid}" "{chan_uuid}"')
    all_ok &= check("USE channel", r, 200)
    r = sr(s1, '111 "First post" "Hello everyone"')
    all_ok &= check("CREATE THREAD → 223", r, 223)
    thr_uuid = get_uuid(r)
    print(f"  thread UUID: {thr_uuid}")

    # ── 8. CREATE COMMENT → 224 ───────────────────────────────────
    print("\n=== Test 8: CREATE COMMENT ===")
    r = sr(s1, f'110 "{team_uuid}" "{chan_uuid}" "{thr_uuid}"')
    all_ok &= check("USE thread", r, 200)
    r = sr(s1, '111 "Nice post!"')
    all_ok &= check("CREATE COMMENT → 224", r, 224)

    # ── 9. SEND DM → 200, bob gets EVT_DM 303 ────────────────────
    print("\n=== Test 9: SEND DM ===")
    r = sr(s1, f'105 "{bob_uuid}" "Hey Bob!"')
    all_ok &= check("SEND DM → 200", r, 200)
    time.sleep(0.1)
    try:
        evt = s2.recv(4096).decode()
        all_ok &= check("bob receives EVT_DM (303)", evt, 303)
    except socket.timeout:
        print("  ❌ bob did NOT receive EVT_DM"); all_ok = False

    # ── 10. LIST & INFO ───────────────────────────────────────────
    print("\n=== Test 10: LIST & INFO ===")
    sr(s1, "110")  # clear context
    r = sr(s1, "112")
    all_ok &= check("LIST teams → 202", r, 202)
    r = sr(s1, "113")
    all_ok &= check("INFO (self) → 211", r, 211)

    # ── 11. Security — unsubscribed bob ──────────────────────────
    print("\n=== Test 11: SECURITY — unsubscribed user ===")
    r2 = sr(s2, f'110 "{team_uuid}" "{chan_uuid}"')
    all_ok &= check("bob USE channel", r2, 200)
    r2 = sr(s2, '111 "Hack" "I should be blocked"')
    all_ok &= check("bob CREATE THREAD blocked → 400", r2, 400)

    # ── 12. LOGOUT ────────────────────────────────────────────────
    print("\n=== Test 12: LOGOUT ===")
    r = sr(s1, "102")
    all_ok &= check("LOGOUT alice → 200", r, 200)

    s1.close()
    s2.close()

except Exception as e:
    print(f"\n❌ Exception: {e}")
    all_ok = False
finally:
    proc.send_signal(signal.SIGINT)
    time.sleep(0.3)
    proc.terminate()
    proc.wait()
    save = "./save/state.dat"
    sz = os.path.getsize(save) if os.path.exists(save) else 0
    print(f"\n=== Save file: {sz} bytes ===")

print(f"\n{'='*40}")
print(f"Result: {'ALL TESTS PASSED ✅' if all_ok else 'SOME TESTS FAILED ❌'}")
sys.exit(0 if all_ok else 1)
