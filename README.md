# MyTeams — Collaborative Communication Application

> Epitech project — TCP server + CLI client in C, inspired by Microsoft Teams.

---

## Requirements

| Dependency | Package (Ubuntu/Debian)  |
|-----------|--------------------------|
| gcc       | `build-essential`        |
| make      | `build-essential`        |
| libuuid   | `uuid-dev`               |

```bash
sudo apt-get install build-essential uuid-dev
```

---

## Build

```bash
# Build both binaries from the root
make

# Or individually
make -C server
make -C client

# Clean
make fclean
make re
```

Produces:
- `server/myteams_server`
- `client/myteams_cli`

---

## Usage

### Server

```bash
./server/myteams_server <port>
# Example:
./server/myteams_server 4242
```

- Listens on the given TCP port.
- Handles multiple simultaneous clients via `poll(2)`.
- On `SIGINT` / `SIGTERM`: saves state to `./save/` then exits.
- On startup: loads `./save/` if it exists.

### Client

```bash
./client/myteams_cli <ip> <port>
# Example:
./client/myteams_cli 127.0.0.1 4242
```

---

## CLI Commands

| Command | Description |
|---------|-------------|
| `/help` | Show all available commands |
| `/login "username"` | Log in (creates account if new) |
| `/logout` | Disconnect |
| `/users` | List all registered users |
| `/user "uuid"` | Show details of a specific user |
| `/send "uuid" "message"` | Send a direct message |
| `/messages "uuid"` | Show DM history with a user |
| `/subscribe "team_uuid"` | Subscribe to a team |
| `/subscribed ["team_uuid"]` | List subscriptions / team members |
| `/unsubscribe "team_uuid"` | Leave a team |
| `/use ["team"] ["chan"] ["thread"]` | Set navigation context |
| `/create ...` | Create a resource (context-dependent) |
| `/list` | List sub-resources (context-dependent) |
| `/info` | Show details of current resource |

### Context-dependent commands

`/create`, `/list` and `/info` behave differently depending on the
context set by `/use`:

| Context | `/create` | `/list` | `/info` |
|---------|-----------|---------|---------|
| none | new team | all teams | logged-in user |
| team | new channel | team's channels | team details |
| team + channel | new thread | channel's threads | channel details |
| team + channel + thread | new comment | thread's comments | thread details |

### Example session

```
/login "alice"
/create "Engineering" "Our eng team"
/use "team-uuid"
/create "general" "General discussion"
/use "team-uuid" "channel-uuid"
/create "First post" "Hello everyone!"
/use "team-uuid" "channel-uuid" "thread-uuid"
/create "Nice post!"
/list
/info
/send "bob-uuid" "Hey Bob!"
/messages "bob-uuid"
/subscribed
/logout
```

---

## Project Structure

```
myteams/
├── Makefile                        Root Makefile
├── RFC.md                          Network protocol specification
├── libs/
│   └── myteams/
│       ├── myteams_logging.h/.c    Server logging library (→ stderr)
│       └── myteams_display.h/.c    Client display library (→ stdout)
├── server/
│   ├── Makefile
│   ├── include/
│   │   ├── protocol.h              All opcodes (101–309) and error codes
│   │   ├── data.h                  Data model structs + API
│   │   └── server.h                t_server, t_client, function prototypes
│   └── src/
│       ├── main.c                  Entry point
│       ├── server.c                poll() main loop, signal handlers
│       ├── client.c                accept / read / write / disconnect
│       ├── protocol.c              proto_send, proto_parse, broadcast helpers
│       ├── data.c                  CRUD: users, teams, channels, threads, DMs
│       ├── persistence.c           Binary save/load (./save/*.dat)
│       └── commands/
│           ├── cmd_dispatch.c      Route by opcode
│           ├── cmd_auth.c          LOGIN / LOGOUT
│           ├── cmd_users.c         USERS / USER / SEND / MESSAGES
│           └── cmd_teams.c         SUBSCRIBE / USE / CREATE / LIST / INFO
└── client/
    ├── Makefile
    ├── include/client.h
    └── src/
        ├── main.c
        ├── cli.c                   poll() on stdin + socket
        ├── cli_send.c              Buffered write to socket
        ├── cli_recv.c              Parse server responses → display library
        └── cli_commands.c          /command parser → send to server
```

---

## Protocol

The client-server protocol is fully documented in [RFC.md](RFC.md).

**Summary:**
- Line-oriented text over TCP, terminated by `\n`.
- String arguments double-quoted; numerics unquoted.
- Codes `101–113`: client commands.
- Codes `200–206`: server success responses.
- Code `400`: error with numeric sub-code and message.
- Codes `301–309`: push events (server → client, unsolicited).

---

## Persistence

On `SIGINT`/`SIGTERM`, the server saves all state to `./save/`:

| File | Contents |
|------|----------|
| `users.dat` | All registered users |
| `teams.dat` | All teams |
| `channels.dat` | All channels |
| `threads.dat` | All threads |
| `comments.dat` | All comments |
| `subscriptions.dat` | All team subscriptions |
| `messages.dat` | All direct messages |

On the next startup, if `./save/` exists, the server reloads everything
automatically.

---

## Security

- Any command (except `/login`) is rejected with `400 2` if the client
  is not logged in.
- `CREATE` channel / thread / comment requires the client to be
  subscribed to the relevant team.
- Push events for a team are only sent to subscribed clients.
- A client does not receive its own broadcast events.

---

## Tests

```bash
# Functional smoke test (12 scenarios)
python3 test_smoke.py

# Edge cases + persistence (52 scenarios)
python3 test_edge.py
```

Both test suites start/stop the server automatically and clean up
after themselves.

---

## Technical constraints met

| Constraint | Implementation |
|-----------|----------------|
| `poll()` for I/O multiplexing | `server.c`, `cli.c` |
| No `fork()` or threads | enforced — only `poll()` used |
| Custom protocol with RFC | `protocol.h`, `RFC.md` |
| Logging via provided library | all events go through `myteams_logging.h` |
| Display via provided library | all output through `myteams_display.h` |
| UUID generation via libuuid | `uuid_generate()` + `uuid_unparse_lower()` |
| Save on SIGINT/SIGTERM | `persistence.c`, `server.c` signal handlers |
| Reload on startup | `persist_load()` called in `main.c` |
| No write to stderr directly | only logging library touches stderr |
| `re`, `clean`, `fclean` rules | all three Makefiles |
| Libs at `libs/myteams/` | as required by the subject |
