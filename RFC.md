# RFC MyTeams — Network Protocol v1

## Status

This document describes the application-level protocol used between
`myteams_server` and `myteams_cli`. It follows the spirit of IETF RFC
formatting but is not an IETF document.

---

## 1. Overview

MyTeams is a collaborative communication service modelled after Microsoft
Teams. The protocol is a line-oriented, text-based, request/response
protocol transported over TCP.

Each message is a single line terminated by `\n` (LF). Fields are
separated by single spaces. String arguments are enclosed in double
quotes (`""`). Numeric arguments (codes, integers, Unix timestamps,
boolean flags) are NOT quoted.

---

## 2. Transport

- **Protocol**: TCP
- **Encoding**: UTF-8
- **Line terminator**: `\n` (LF). A `\r\n` terminator MUST also be
  accepted by both sides.
- **Max line length**: 4096 bytes.
- **Concurrency**: The server handles multiple clients simultaneously
  using `poll(2)`. The use of `fork(2)` or threads is prohibited.

---

## 3. Connection Lifecycle

```
CLIENT                          SERVER
  |                               |
  |-------- TCP connect --------->|
  |                               |
  |--- 101 "username"  ---------->|  LOGIN
  |<-- 200 "user_uuid" -----------|  OK + assigned UUID
  |                               |
  |         ... session ...       |
  |                               |
  |--- 102 ---------------------->|  LOGOUT
  |<-- 200 -----------------------|  OK
  |                               |
  |-------- TCP close ----------->|
```

A client that closes the TCP connection without sending LOGOUT is
automatically logged out by the server (equivalent to an implicit LOGOUT).

---

## 4. Message Format

### 4.1 General Grammar (ABNF)

```
message       = code SP args LF
code          = 3DIGIT
args          = *( SP arg )
arg           = quoted-string / integer
quoted-string = DQUOTE *( safe-char ) DQUOTE
integer       = 1*DIGIT
safe-char     = %x20-21 / %x23-7E   ; printable ASCII except DQUOTE
LF            = %x0A
SP            = %x20
```

### 4.2 String Constraints

| Field              | Max length |
|--------------------|------------|
| username / name    | 32         |
| description        | 255        |
| message body       | 512        |
| UUID               | 36 (fixed) |

---

## 5. Command Codes (Client → Server)

| Code | Name         | Arguments                                                        |
|------|--------------|------------------------------------------------------------------|
| 101  | LOGIN        | `"username"`                                                     |
| 102  | LOGOUT       | *(none)*                                                         |
| 103  | USERS        | *(none)*                                                         |
| 104  | USER         | `"user_uuid"`                                                    |
| 105  | SEND         | `"user_uuid"` `"message_body"`                                   |
| 106  | MESSAGES     | `"user_uuid"`                                                    |
| 107  | SUBSCRIBE    | `"team_uuid"`                                                    |
| 108  | SUBSCRIBED   | *[`"team_uuid"`]*                                                |
| 109  | UNSUBSCRIBE  | `"team_uuid"`                                                    |
| 110  | USE          | *[`"team_uuid"` [`"channel_uuid"` [`"thread_uuid"`]]]*           |
| 111  | CREATE       | `"arg1"` *[`"arg2"`]*                                            |
| 112  | LIST         | *(none)*                                                         |
| 113  | INFO         | *(none)*                                                         |

### 5.1 Context-Dependent Commands

Commands 111 (CREATE), 112 (LIST), and 113 (INFO) behave differently
depending on the active context set by the last USE (110) command.

#### CREATE (111)

| Active context                          | Action           | Required args              |
|-----------------------------------------|------------------|---------------------------|
| No context                              | Create team      | `"name"` `"description"`  |
| team_uuid only                          | Create channel   | `"name"` `"description"`  |
| team_uuid + channel_uuid                | Create thread    | `"title"` `"body"`        |
| team_uuid + channel_uuid + thread_uuid  | Create comment   | `"body"`                  |

#### LIST (112)

| Active context                          | Lists                   |
|-----------------------------------------|-------------------------|
| No context                              | All teams               |
| team_uuid only                          | Channels of the team    |
| team_uuid + channel_uuid                | Threads of the channel  |
| team_uuid + channel_uuid + thread_uuid  | Comments of the thread  |

#### INFO (113)

| Active context                          | Displays              |
|-----------------------------------------|-----------------------|
| No context                              | Current user info     |
| team_uuid only                          | Selected team details |
| team_uuid + channel_uuid                | Selected channel details |
| team_uuid + channel_uuid + thread_uuid  | Selected thread details |

---

## 6. Response Codes (Server → Client)

### 6.1 Generic

| Code | Name | Arguments                | When |
|------|------|--------------------------|------|
| 200  | OK   | *[`"user_uuid"`]*        | Generic ack; after LOGIN carries the user's UUID |

### 6.2 List Items (sent N times, followed by `200`)

| Code | Name    | Arguments                                                              |
|------|---------|------------------------------------------------------------------------|
| 201  | USER    | `"uuid"` `"name"` `is_logged_in`                                       |
| 202  | TEAM    | `"uuid"` `"name"` `"description"`                                      |
| 203  | CHANNEL | `"uuid"` `"name"` `"description"`                                      |
| 204  | THREAD  | `"uuid"` `"creator_uuid"` `timestamp` `"title"` `"body"`              |
| 205  | COMMENT | `"thread_uuid"` `"creator_uuid"` `timestamp` `"body"`                  |
| 206  | MESSAGE | `"sender_uuid"` `timestamp` `"body"`                                   |

### 6.3 Single Info Items (response to /info)

| Code | Name         | Arguments                                                         |
|------|--------------|-------------------------------------------------------------------|
| 211  | USER_INFO    | `"uuid"` `"name"` `is_logged_in`                                  |
| 212  | TEAM_INFO    | `"uuid"` `"name"` `"description"`                                 |
| 213  | CHANNEL_INFO | `"uuid"` `"name"` `"description"`                                 |
| 214  | THREAD_INFO  | `"uuid"` `"creator_uuid"` `timestamp` `"title"` `"body"`         |

### 6.4 Creation Confirmations

| Code | Name             | Arguments                                                     |
|------|------------------|---------------------------------------------------------------|
| 221  | TEAM_CREATED     | `"uuid"` `"name"` `"description"`                            |
| 222  | CHANNEL_CREATED  | `"uuid"` `"name"` `"description"`                            |
| 223  | THREAD_CREATED   | `"uuid"` `"creator_uuid"` `timestamp` `"title"` `"body"`     |
| 224  | REPLY_CREATED    | `"thread_uuid"` `"creator_uuid"` `timestamp` `"body"`        |
| 225  | SUBSCRIBED       | `"user_uuid"` `"team_uuid"`                                  |
| 226  | UNSUBSCRIBED     | `"user_uuid"` `"team_uuid"`                                  |

### 6.5 Error Response

| Code | Name  | Arguments                          |
|------|-------|------------------------------------|
| 400  | ERROR | `error_code` `"message"`           |

#### Error Sub-codes

| Value | Meaning               |
|-------|-----------------------|
| 1     | Unknown command       |
| 2     | Not logged in         |
| 3     | Already logged in     |
| 4     | User not found        |
| 5     | Team not found        |
| 6     | Channel not found     |
| 7     | Thread not found      |
| 8     | Already subscribed    |
| 9     | Not subscribed        |
| 11    | Name / body too long  |
| 12    | Bad / missing arguments |
| 13    | Resource already exists |

---

## 7. Push Events (Server → Client, unsolicited)

The server sends push events without a prior request from the recipient.
A client receives an event only if it is logged in **AND**, for
team-related events, subscribed to the relevant team.

| Code | Name            | Arguments                                               | Recipients                  |
|------|-----------------|---------------------------------------------------------|-----------------------------|
| 301  | EVT_LOGIN       | `"user_uuid"` `"username"`                              | All logged-in clients       |
| 302  | EVT_LOGOUT      | `"user_uuid"` `"username"`                              | All logged-in clients       |
| 303  | EVT_DM          | `"sender_uuid"` `"body"`                                | Recipient only              |
| 304  | EVT_TEAM_CREATED| `"team_uuid"` `"name"` `"description"`                  | All logged-in clients       |
| 307  | EVT_CHAN_CREATED | `"chan_uuid"` `"team_uuid"` `"name"` `"description"`    | Team subscribers            |
| 308  | EVT_THR_CREATED | `"uuid"` `"creator"` `timestamp` `"title"` `"body"`    | Team subscribers            |
| 309  | EVT_REPLY_CREATED| `"team_uuid"` `"thread_uuid"` `"creator"` `"body"`     | Team subscribers            |

**Important**: the client that triggered the action receives its
confirmation code (221–226 or 200) first. It does NOT receive the
corresponding push event — only other clients do.

---

## 8. Security Constraints

- A client that has not sent a successful LOGIN MUST NOT receive any
  response other than `400 2 "not logged in"` or the LOGIN ack.
- A client that is not subscribed to a team MUST NOT receive events
  307–309 for that team.
- A client that is not subscribed to a team MUST NOT be able to create
  channels, threads, or comments within that team
  (server returns `400 9 "not subscribed"`).

---

## 9. Persistence

On receiving SIGINT or SIGTERM, the server saves all state to a single
file `./save/state.dat` using a tab-delimited text format.

On startup, if the save file exists, the server reloads all data
automatically. For each reloaded user, `server_event_user_loaded()` is
called. Runtime-only fields (`is_logged_in`) are reset to their default
values after loading.

**Save file format** — each line is a record:

```
USER    uuid    name
TEAM    uuid    creator_uuid    name    description
CHAN    uuid    team_uuid    name    description
THRD    uuid    channel_uuid    creator_uuid    timestamp    title    body
CMT     uuid    thread_uuid    creator_uuid    timestamp    body
SUB     user_uuid    team_uuid
DM      uuid    sender_uuid    receiver_uuid    timestamp    body
```

Fields are separated by `\t`. Embedded tabs, newlines, and backslashes
are escaped as `\t`, `\n`, `\\`.

---

## 10. Example Session

```
# Alice connects and logs in (new user — server calls server_event_user_created)
C→S:  101 "alice"
S→C:  200 "9cf47696-..."      ← UUID assigned to alice

# Bob connects — alice receives a push event
C→S:  101 "bob"
S→C:  200 "0b978c34-..."
Alice receives:  301 "0b978c34-..." "bob"

# Alice creates a team (server calls server_event_team_created)
C→S:  111 "Engineering" "Our eng team"
S→C:  221 "a2655ee6-..." "Engineering" "Our eng team"
Bob receives:    304 "a2655ee6-..." "Engineering" "Our eng team"

# Alice navigates and creates a channel
C→S:  110 "a2655ee6-..."
S→C:  200
C→S:  111 "general" "General discussion"
S→C:  222 "92e57bfe-..." "general" "General discussion"

# Alice creates a thread
C→S:  110 "a2655ee6-..." "92e57bfe-..."
S→C:  200
C→S:  111 "First post" "Hello!"
S→C:  223 "c6add9-..." "alice-uuid" 1712345678 "First post" "Hello!"

# Alice creates a comment
C→S:  110 "a2655ee6-..." "92e57bfe-..." "c6add9-..."
S→C:  200
C→S:  111 "Nice post!"
S→C:  224 "c6add9-..." "alice-uuid" 1712345679 "Nice post!"

# Alice subscribes to a team
C→S:  107 "some-team-uuid"
S→C:  225 "alice-uuid" "some-team-uuid"

# Alice lists teams
C→S:  112
S→C:  202 "a2655ee6-..." "Engineering" "Our eng team"
S→C:  200

# Alice gets info about herself
C→S:  113
S→C:  211 "alice-uuid" "alice" 1
S→C:  200

# Alice sends a DM to Bob
C→S:  105 "0b978c34-..." "Hey Bob!"
S→C:  200
Bob receives:    303 "alice-uuid" "Hey Bob!"

# Alice lists DM history with Bob
C→S:  106 "0b978c34-..."
S→C:  206 "alice-uuid" 1712345680 "Hey Bob!"
S→C:  200

# Alice logs out (server calls server_event_user_logged_out)
C→S:  102
S→C:  200
Bob receives:    302 "alice-uuid" "alice"
```

---

## 11. UUID Generation

The server generates all UUIDs using `uuid_generate()` from
`<uuid/uuid.h>` (libuuid). UUIDs are formatted as lowercase strings
per RFC 4122 using `uuid_unparse_lower()`.

---

*End of RFC MyTeams v1*
