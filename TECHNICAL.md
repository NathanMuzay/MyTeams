# MyTeams — Documentation Technique Complète

> Projet Epitech — Serveur TCP + client CLI façon Microsoft Teams, en C++17 pur.
> 26 fichiers source, ~2 400 lignes de code. Zéro `.c`, zéro `.h` produits par nous.

---

## Table des matières

1. [Vue d'ensemble](#1-vue-densemble)
2. [Architecture générale](#2-architecture-générale)
3. [Structure des fichiers](#3-structure-des-fichiers)
4. [Les librairies Epitech fournies](#4-les-librairies-epitech-fournies)
5. [Le protocole réseau](#5-le-protocole-réseau)
6. [Modèle de données](#6-modèle-de-données)
7. [Serveur — internals](#7-serveur--internals)
8. [Gestion des connexions et poll()](#8-gestion-des-connexions-et-poll)
9. [Les buffers I/O](#9-les-buffers-io)
10. [Dispatch et commandes](#10-dispatch-et-commandes)
11. [Broadcast et push events](#11-broadcast-et-push-events)
12. [Persistance](#12-persistance)
13. [Client — internals](#13-client--internals)
14. [Sécurité](#14-sécurité)
15. [Builder Msg — le fluent pattern](#15-builder-msg--le-fluent-pattern)
16. [Cycle de vie complet d'une requête](#16-cycle-de-vie-complet-dune-requête)
17. [Compilation et dépendances](#17-compilation-et-dépendances)
18. [Tests](#18-tests)

---

## 1. Vue d'ensemble

MyTeams est une application de communication collaborative TCP en C++17. Elle reproduit les fonctionnalités de base de Microsoft Teams : équipes, canaux, fils de discussion, commentaires, et messages privés.

Le projet est structuré en deux binaires :

- **`myteams_server`** — écoute sur un port TCP, gère N clients simultanés sans fork ni threads, sauvegarde son état sur SIGINT/SIGTERM.
- **`myteams_cli`** — se connecte au serveur, lit les commandes de l'utilisateur sur stdin, affiche les réponses et les événements push.

**Contraintes techniques imposées par le sujet :**
- Multiplexage I/O via `poll(2)` uniquement — interdit d'utiliser `fork(2)` ou des threads.
- Protocole réseau maison documenté style RFC.
- Persistance complète avec rechargement automatique au démarrage.
- Les librairies de logging et d'affichage sont fournies par Epitech sous forme de `.so` précompilé + headers `.h` — on ne les réimplémente pas.

---

## 2. Architecture générale

```
┌─────────────────────────────────────────────────────────────────┐
│                        myteams_server                           │
│                                                                 │
│   Server                                                        │
│   ├── poll() loop                                               │
│   │    ├── listen_fd  →  _acceptClient()                        │
│   │    └── [client_fd, ...]                                     │
│   │         ├── POLLIN   →  _readClient()  →  _dispatch()       │
│   │         └── POLLOUT  →  _writeClient()                      │
│   │                                                             │
│   ├── unordered_map<int, Client>  (fd → Client)                 │
│   │    └── Client : rbuf, wbuf, uuid, ctx, is_logged_in         │
│   │                                                             │
│   ├── DataStore                                                 │
│   │    ├── vector<User>          ├── vector<Thread>             │
│   │    ├── vector<Team>          ├── vector<Comment>            │
│   │    ├── vector<Channel>       ├── vector<Subscription>       │
│   │    └── vector<DirectMessage>                                │
│   │                                                             │
│   ├── Persistence  →  ./save/state.dat                          │
│   └── logging_server.h  →  libmyteams.so (stderr)              │
└─────────────────────────────────────────────────────────────────┘
          ▲  TCP (101–113)              ▼  TCP (200–400, 301–309)
┌─────────────────────────────────────────────────────────────────┐
│                        myteams_cli                              │
│                                                                 │
│   CliState                                                      │
│   ├── poll() loop                                               │
│   │    ├── STDIN  →  cliHandleInput()  →  cliSend()            │
│   │    └── SOCKET →  cliHandleServerLine()                      │
│   │                                                             │
│   └── logging_client.h  →  libmyteams.so (stdout)              │
└─────────────────────────────────────────────────────────────────┘
```

---

## 3. Structure des fichiers

```
myteams/
│
├── Makefile
├── RFC.md                          ─ Spécification protocole (style IETF)
├── TECHNICAL.md                    ─ Ce document
│
├── libs/myteams/                   ─ Librairies fournies par Epitech
│   ├── libmyteams.so               ─ .so précompilé (ne pas modifier)
│   ├── logging_server.h            ─ Déclarations fonctions serveur
│   └── logging_client.h            ─ Déclarations fonctions client
│
├── server/
│   ├── Makefile
│   ├── include/
│   │   ├── DataTypes.hpp           ─ Structs: User, Team, Channel, Thread, Comment, DM
│   │   ├── DataStore.hpp           ─ Classe CRUD sur les collections
│   │   ├── Protocol.hpp            ─ Opcodes constexpr + class Msg + parseLine()
│   │   ├── Client.hpp              ─ État d'une connexion : buffers + identité + contexte
│   │   ├── Persistence.hpp         ─ Interface save/load
│   │   └── Server.hpp              ─ Classe principale : poll, dispatch, broadcast
│   └── src/
│       ├── main.cpp                ─ Entrée : args, Server, Persistence::load
│       ├── Server.cpp              ─ Boucle poll, accept/read/write/disconnect
│       ├── Client.cpp              ─ Buffers I/O d'une connexion
│       ├── Protocol.cpp            ─ newUuid() + parseLine()
│       ├── DataStore.cpp           ─ find/add/remove sur tous les types
│       ├── Persistence.cpp         ─ Sérialisation texte tabulée → state.dat
│       └── commands/
│           ├── CmdDispatch.cpp     ─ Routing opcode → méthode
│           ├── CmdAuth.cpp         ─ LOGIN / LOGOUT
│           ├── CmdUsers.cpp        ─ USERS / USER / SEND / MESSAGES
│           └── CmdTeams.cpp        ─ SUBSCRIBE / USE / CREATE / LIST / INFO / …
│
└── client/
    ├── Makefile
    ├── include/
    │   ├── CliState.hpp            ─ Tout l'état du client en une classe
    │   └── CliLoop.hpp             ─ Déclarations cliConnect, cliRun, cliSend…
    └── src/
        ├── main.cpp
        ├── CliState.cpp            ─ Gestion des 3 buffers (rbuf, ibuf, wbuf)
        ├── CliLoop.cpp             ─ poll() sur stdin + socket
        ├── CliRecv.cpp             ─ Dispatch réponses serveur → lib display
        └── CliInput.cpp            ─ Parsing /commandes → Protocol::Msg → cliSend
```

---

## 4. Les librairies Epitech fournies

### 4.1 Emplacement et contenu

```
libs/myteams/
├── libmyteams.so      ← librairie partagée précompilée
├── logging_server.h   ← fonctions à appeler dans myteams_server
└── logging_client.h   ← fonctions à appeler dans myteams_cli
```

Ces fichiers sont fournis tels quels par Epitech. On ne les compile pas, on ne les modifie pas. Le Makefile les référence directement.

### 4.2 Intégration C++

Les headers sont en C pur (pas de `extern "C"`). Pour les utiliser depuis du C++, chaque `.cpp` qui les inclut doit wrapper l'include :

```cpp
extern "C" {
#include "logging_server.h"
}
```

Sans ce wrapper, le compilateur C++ manglerait les symboles (`_Z22server_event_logged_inPKc`) et le linker ne les trouverait pas dans la `.so` (qui exporte `server_event_user_logged_in`, non mangué).

### 4.3 Fonctions du serveur (`logging_server.h`)

Toutes les fonctions retournent `int` (valeur ignorée). Appelées uniquement côté serveur, écrivent sur **stderr**.

| Fonction | Quand l'appeler |
|----------|----------------|
| `server_event_user_created(uuid, name)` | Lors d'un LOGIN avec un nom inexistant → nouveau compte |
| `server_event_user_loaded(uuid, name)` | Au démarrage, une fois par utilisateur rechargé depuis save |
| `server_event_user_logged_in(uuid)` | Lors de chaque LOGIN réussi |
| `server_event_user_logged_out(uuid)` | Lors d'un LOGOUT ou déconnexion TCP |
| `server_event_team_created(team_uuid, name, user_uuid)` | À la création d'une équipe |
| `server_event_channel_created(team_uuid, channel_uuid, name)` | À la création d'un canal |
| `server_event_thread_created(channel_uuid, thread_uuid, user_uuid, title, body)` | À la création d'un thread |
| `server_event_reply_created(thread_uuid, user_uuid, body)` | À la création d'un commentaire |
| `server_event_user_subscribed(team_uuid, user_uuid)` | Lors d'un /subscribe réussi |
| `server_event_user_unsubscribed(team_uuid, user_uuid)` | Lors d'un /unsubscribe réussi |
| `server_event_private_message_sended(sender_uuid, receiver_uuid, body)` | Lors d'un /send réussi |

### 4.4 Fonctions du client (`logging_client.h`)

Toutes retournent `int`. Appelées uniquement côté client, écrivent sur **stdout**.

**Événements reçus (push events, non initiés par le client) :**

| Fonction | Déclencheur |
|----------|-------------|
| `client_event_logged_in(uuid, name)` | EVT 301 — un utilisateur s'est connecté |
| `client_event_logged_out(uuid, name)` | EVT 302 — un utilisateur s'est déconnecté |
| `client_event_private_message_received(sender_uuid, body)` | EVT 303 — DM reçu |
| `client_event_team_created(uuid, name, description)` | EVT 304 — une équipe a été créée |
| `client_event_channel_created(uuid, name, description)` | EVT 307 — un canal créé dans une équipe abonnée |
| `client_event_thread_created(uuid, user_uuid, timestamp, title, body)` | EVT 308 — un thread créé |
| `client_event_thread_reply_received(team_uuid, thread_uuid, user_uuid, body)` | EVT 309 — commentaire reçu |

**Réponses à des actions initiées par le client :**

| Fonction | Code réponse | Action |
|----------|--------------|--------|
| `client_print_users(uuid, name, status)` | 201 × N | /users ou /subscribed "uuid" |
| `client_print_teams(uuid, name, desc)` | 202 × N | /list, /subscribed |
| `client_team_print_channels(uuid, name, desc)` | 203 × N | /list (contexte team) |
| `client_channel_print_threads(uuid, user, ts, title, body)` | 204 × N | /list (contexte channel) |
| `client_thread_print_replies(thread_uuid, user, ts, body)` | 205 × N | /list (contexte thread) |
| `client_private_message_print_messages(sender, ts, body)` | 206 × N | /messages |
| `client_print_user(uuid, name, status)` | 211 | /user ou /info (no context) |
| `client_print_team(uuid, name, desc)` | 212 | /info (team context) |
| `client_print_channel(uuid, name, desc)` | 213 | /info (channel context) |
| `client_print_thread(uuid, user, ts, title, body)` | 214 | /info (thread context) |
| `client_print_team_created(uuid, name, desc)` | 221 | /create team |
| `client_print_channel_created(uuid, name, desc)` | 222 | /create channel |
| `client_print_thread_created(uuid, user, ts, title, body)` | 223 | /create thread |
| `client_print_reply_created(thread_uuid, user, ts, body)` | 224 | /create comment |
| `client_print_subscribed(user_uuid, team_uuid)` | 225 | /subscribe |
| `client_print_unsubscribed(user_uuid, team_uuid)` | 226 | /unsubscribe |

**Erreurs :**

| Fonction | Déclencheur (code 400) |
|----------|------------------------|
| `client_error_unknown_user(uuid)` | ERR 4 — user not found |
| `client_error_unknown_team(uuid)` | ERR 5 — team not found |
| `client_error_unknown_channel(uuid)` | ERR 6 — channel not found |
| `client_error_unknown_thread(uuid)` | ERR 7 — thread not found |
| `client_error_unauthorized()` | ERR 2, 9 — not logged in / not subscribed |
| `client_error_already_exist()` | ERR 13 — already exists |

---

## 5. Le protocole réseau

### 5.1 Format général

```
CODE "arg1" "arg2" 123\n
```

Le parser `Protocol::parseLine()` retourne un `vector<string>`. Le premier token est le code numérique, les suivants sont les arguments (guillemets consommés par le parser).

### 5.2 Table complète des codes

```
Commandes client → serveur :
  101 LOGIN      102 LOGOUT     103 USERS      104 USER
  105 SEND       106 MESSAGES   107 SUBSCRIBE  108 SUBSCRIBED
  109 UNSUBSCRIBE 110 USE       111 CREATE     112 LIST
  113 INFO

Réponses succès :
  200 OK (ack générique, + UUID après LOGIN)

  Liste :  201 user  202 team  203 channel  204 thread  205 comment  206 DM
  Info :   211 user  212 team  213 channel  214 thread
  Création: 221 team  222 channel  223 thread  224 reply
            225 subscribed  226 unsubscribed

Erreur :  400 (+ sous-code + message)

Push events :
  301 EVT_LOGIN   302 EVT_LOGOUT   303 EVT_DM
  304 EVT_TEAM_CREATED
  307 EVT_CHANNEL_CREATED  308 EVT_THREAD_CREATED  309 EVT_REPLY_CREATED
```

### 5.3 Règle de broadcast

| Événement | Reçu par |
|-----------|----------|
| 301, 302 | Tous les clients connectés |
| 303 | Le destinataire uniquement |
| 304 | Tous les clients connectés |
| 307, 308, 309 | Abonnés de l'équipe concernée |

Le créateur reçoit toujours son code de confirmation (221–226) **avant** le broadcast de l'événement. Il n'est **pas** dans la liste des destinataires du push event.

---

## 6. Modèle de données

### 6.1 Structs (`DataTypes.hpp`)

```cpp
static constexpr size_t MAX_NAME_LEN = 32;
static constexpr size_t MAX_DESC_LEN = 255;
static constexpr size_t MAX_BODY_LEN = 512;

struct User    { string uuid, name; bool is_logged_in = false; };
struct Team    { string uuid, creator_uuid, name, description; };
struct Channel { string uuid, team_uuid, name, description; };
struct Thread  { string uuid, channel_uuid, creator_uuid, title, body; time_t timestamp; };
struct Comment { string uuid, thread_uuid, creator_uuid, body; time_t timestamp; };
struct DirectMessage { string uuid, sender_uuid, receiver_uuid, body; time_t timestamp; };
struct Subscription  { string user_uuid, team_uuid; };

struct Context {
    string team_uuid, channel_uuid, thread_uuid;
    bool has_team = false, has_channel = false, has_thread = false;
    void clear() { *this = Context{}; }
};
```

### 6.2 Hiérarchie

```
User
 ├── crée → Team
 │           ├── contient → Channel
 │           │               └── contient → Thread
 │           │                               └── contient → Comment
 │           └── pivot → Subscription (user ↔ team)
 └── envoie → DirectMessage → User
```

### 6.3 `DataStore` — accès aux collections

```cpp
// Lookups — nullptr si introuvable
User*    findUserByUuid(uuid);   User*    findUserByName(name);
Team*    findTeam(uuid);         Channel* findChannel(uuid);
Thread*  findThread(uuid);

// Insertions — retournent une référence à l'objet créé
User&          addUser(uuid, name);
Team&          addTeam(uuid, creator, name, desc);
Channel&       addChannel(uuid, team_uuid, name, desc);
Thread&        addThread(uuid, channel_uuid, creator, title, body, ts);
Comment&       addComment(uuid, thread_uuid, creator, body, ts);
DirectMessage& addMessage(uuid, sender, receiver, body, ts);

// Subscriptions
bool  isSubscribed(user_uuid, team_uuid);
void  addSub(user_uuid, team_uuid);
void  removeSub(user_uuid, team_uuid);

// Itération directe
vector<User>          users;
vector<Team>          teams;
vector<Channel>       channels;
vector<Thread>        threads;
vector<Comment>       comments;
vector<Subscription>  subscriptions;
vector<DirectMessage> messages;
```

La recherche utilise un template interne avec **pointeur de membre** :

```cpp
template<typename T>
static T* findBy(vector<T>& vec, string T::* field, const string& val) {
    auto it = find_if(vec.begin(), vec.end(),
        [&](const T& x){ return x.*field == val; });
    return it == vec.end() ? nullptr : &*it;
}
// Appel : findBy(users, &User::uuid, "abc-...")
```

---

## 7. Serveur — internals

### 7.1 Classe `Server`

Non-copiable. Possède exactement un `_listen_fd` et une `unordered_map<int, Client>`.

```cpp
class Server {
    int  _listen_fd;
    int  _port;
    unordered_map<int, Client> _clients;  // fd → Client (O(1) lookup)
    DataStore _data;
};
```

`unordered_map` pour l'accès O(1) par fd. `Client` étant move-only (copy supprimé), `emplace()` et `erase()` fonctionnent sans copie.

### 7.2 Initialisation

```
1. socket(AF_INET, SOCK_STREAM)   — fd d'écoute
2. setsockopt(SO_REUSEADDR)       — restart sans attendre TIME_WAIT
3. bind(INADDR_ANY, port)         — toutes les interfaces
4. listen(fd, 10)                 — backlog
5. signal(SIGINT/SIGTERM, ...)    — sauvegarde avant exit
6. signal(SIGPIPE, SIG_IGN)       — évite SIGPIPE sur send() vers client fermé
```

Tout échec lève `std::runtime_error` — un `Server` ne peut jamais être partiellement initialisé.

---

## 8. Gestion des connexions et poll()

### 8.1 Boucle principale

```cpp
void Server::run() {
    while (true) {
        // 1. Reconstruction du vecteur pollfd à chaque itération
        vector<struct pollfd> pollfds;
        pollfds.push_back({_listen_fd, POLLIN, 0});
        for (auto& [fd, client] : _clients) {
            short ev = POLLIN | (client.hasPendingWrite() ? POLLOUT : 0);
            pollfds.push_back({fd, ev, 0});
        }

        // 2. Appel bloquant (timeout = -1)
        poll(pollfds.data(), pollfds.size(), -1);

        // 3. Nouvelle connexion
        if (pollfds[0].revents & POLLIN) _acceptClient();

        // 4. Collecte des fds avant action (évite invalidation d'itérateur)
        vector<int> to_close, to_read, to_write;
        for (size_t i = 1; i < pollfds.size(); ++i) {
            auto rev = pollfds[i].revents;
            if (rev & (POLLERR|POLLHUP|POLLNVAL)) to_close.push_back(pollfds[i].fd);
            else {
                if (rev & POLLIN)  to_read.push_back(pollfds[i].fd);
                if (rev & POLLOUT) to_write.push_back(pollfds[i].fd);
            }
        }
        for (int fd : to_close) _disconnectClient(fd);
        for (int fd : to_read)  _readClient(fd);
        for (int fd : to_write) _writeClient(fd);
    }
}
```

**Pourquoi reconstruire `pollfds` à chaque tour ?** Le nombre de clients change dynamiquement. Un vecteur reconstruit est propre et sans risque de slots vides.

**Pourquoi séparer observation et action ?** `_disconnectClient` supprime une entrée de `_clients`. Modifier la map pendant l'itération invalide les itérateurs.

**Priorité : fermetures → lectures → écritures.** On ne traite pas une lecture sur un fd qu'on vient de fermer.

### 8.2 Déconnexion et logging

```cpp
void Server::_disconnectClient(int fd) {
    Client& c = _clients.at(fd);
    if (c.isLoggedIn()) {
        User* u = _data.findUserByUuid(c.userUuid());
        c.logout();
        if (u) {
            u->is_logged_in = false;
            server_event_user_logged_out(u->uuid.c_str());    // ← lib Epitech
            broadcast(Msg(EVT_LOGOUT).q(u->uuid).q(u->name), fd);
        }
    }
    close(fd);
    _clients.erase(fd);
}
```

---

## 9. Les buffers I/O

### 9.1 Buffer de lecture (`_rbuf` dans `Client`)

TCP est un protocole de flux : un `recv()` peut contenir plusieurs lignes ou une ligne incomplète. Le buffer accumule les octets et extrait les lignes complètes :

```cpp
void Client::appendRead(const char* data, size_t n) {
    _rbuf.append(data, n);
}

vector<string> Client::drainLines() {
    vector<string> lines;
    size_t pos = 0;
    while (true) {
        size_t nl = _rbuf.find('\n', pos);
        if (nl == string::npos) break;
        string line = _rbuf.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(move(line));
        pos = nl + 1;
    }
    _rbuf.erase(0, pos);
    return lines;
}
```

**Invariant** : `_rbuf` contient exactement les octets reçus mais pas encore traités.

### 9.2 Buffer d'écriture (`_wbuf` + `_woff`)

Un offset `_woff` évite les `erase(0, n)` coûteux (déplacement mémoire) lors d'écritures partielles :

```
_wbuf : [ déjà envoyé | à envoyer ]
         ← _woff ────►│
```

Le compactage n'intervient que quand `_woff > taille/2` — amortit les copies à O(log n).

---

## 10. Dispatch et commandes

### 10.1 Routing (`CmdDispatch.cpp`)

```cpp
void Server::_dispatch(Client& c, const string& line) {
    auto tokens = Protocol::parseLine(line);
    int  code   = stoi(tokens[0]);
    auto args   = vector<string>(tokens.begin()+1, tokens.end());

    if (code == CMD_LOGIN) { _cmdLogin(c, args); return; }
    if (!c.isLoggedIn())   { sendError(c, ERR_NOT_LOGGED_IN, "not logged in"); return; }

    switch (code) { /* ... CMD_LOGOUT → _cmdLogout, etc. */ }
}
```

LOGIN est le seul opcode autorisé sans authentification préalable.

### 10.2 Schéma d'une commande

Chaque `_cmdXxx(Client& c, vector<string>& args)` suit invariablement :

```
1. Validation des arguments  →  sendError si invalide
2. Lookup des ressources     →  sendError si not found
3. Vérification des droits   →  sendError si not subscribed / unauthorized
4. Modification du DataStore →  add/remove/update
5. Appel logging Epitech     →  server_event_xxx(...)
6. Ack au demandeur          →  sendTo(c, Msg(221/222/...).str())   ← AVANT broadcast
7. Broadcast aux autres      →  broadcast() ou broadcastTeam()      ← APRÈS ack
```

L'ack est **toujours envoyé avant le broadcast**. Cela garantit que le client reçoit sa confirmation avant l'événement push correspondant.

### 10.3 Commandes contextuelles

`CREATE`, `LIST`, `INFO` lisent `c.ctx()` pour savoir dans quel contexte agir :

```cpp
const Context& ctx = c.ctx();

if      (!ctx.has_team)    { /* team-level */    }
else if (!ctx.has_channel) { /* channel-level */ }
else if (!ctx.has_thread)  { /* thread-level */  }
else                       { /* reply-level */   }
```

---

## 11. Broadcast et push events

### 11.1 Trois fonctions

```cpp
void sendTo(Client& c, const string& msg);                   // à un seul client
void broadcast(const string& msg, int except_fd = -1);       // à tous les loggés
void broadcastTeam(const string& team_uuid,                  // aux abonnés de l'équipe
                   const string& msg, int except_fd = -1);
```

`except_fd` exclut le fd de l'émetteur du broadcast.

### 11.2 Exemple — CREATE TEAM

```cpp
// 1. Log Epitech
server_event_team_created(uuid.c_str(), name.c_str(), creator_uuid.c_str());

// 2. Ack au créateur
sendTo(c, Msg(RES_TEAM_CREATED).q(uuid).q(name).q(desc).str());
// → "221 \"uuid\" \"name\" \"desc\"\n"

// 3. Push event à tous sauf le créateur
broadcast(Msg(EVT_TEAM_CREATED).q(uuid).q(name).q(desc).str(), c.fd());
// → "304 \"uuid\" \"name\" \"desc\"\n"
```

---

## 12. Persistance

### 12.1 Format `./save/state.dat`

Format texte tabulé, un enregistrement par ligne, un type par préfixe :

```
USER    uuid    name
TEAM    uuid    creator_uuid    name    description
CHAN    uuid    team_uuid    name    description
THRD    uuid    channel_uuid    creator_uuid    timestamp    title    body
CMT     uuid    thread_uuid    creator_uuid    timestamp    body
SUB     user_uuid    team_uuid
DM      uuid    sender_uuid    receiver_uuid    timestamp    body
```

Les caractères spéciaux (`\t`, `\n`, `\\`) dans les champs sont échappés.

### 12.2 Sauvegarde sur signal

```cpp
static Server* g_server = nullptr;

static void sigHandler(int) {
    if (g_server) { g_server->saveState(); g_server->shutdown(); }
    exit(0);
}
// Dans Server::Server() :
signal(SIGINT, sigHandler);
signal(SIGTERM, sigHandler);
```

### 12.3 Rechargement et `server_event_user_loaded`

```cpp
void Persistence::load(DataStore& d, ...) {
    // ...
    if (fs[0] == "USER") {
        d.users.push_back({fs[1], fs[2], false});
        server_event_user_loaded(fs[1].c_str(), fs[2].c_str());  // ← obligatoire
    }
    // ...
}
```

`is_logged_in` est reset à `false` — toutes les sessions TCP ont été interrompues lors du redémarrage.

---

## 13. Client — internals

### 13.1 `CliState` — tout l'état

```cpp
class CliState {
    int         _sock_fd;    // fd TCP
    bool        _running;    // contrôle la boucle
    string      _my_uuid;    // UUID reçu après LOGIN
    CliContext  _ctx;        // contexte /use local

    string _rbuf, _ibuf, _wbuf;  // buffers socket-read, stdin, socket-write
    size_t _woff;                 // offset write buffer
};
```

### 13.2 Boucle poll()

```cpp
void cliRun(CliState& state) {
    while (state.running()) {
        pollfd fds[2] = {
            {STDIN_FILENO, POLLIN, 0},
            {state.sockFd(), POLLIN | (state.hasPendingWrite() ? POLLOUT : 0), 0}
        };
        poll(fds, 2, -1);

        if (fds[1].revents & POLLOUT) flushWrite(state);
        if (fds[1].revents & POLLIN)  { recv → drainSocketLines → cliHandleServerLine }
        if (fds[0].revents & POLLIN)  { read → drainStdinLines  → cliHandleInput }
    }
}
```

### 13.3 Dispatch des réponses serveur (`CliRecv.cpp`)

```cpp
switch (code) {
    case RES_USER:           client_print_users(...);              break;
    case RES_TEAM:           client_print_teams(...);              break;
    case RES_CHANNEL:        client_team_print_channels(...);      break;
    case RES_THREAD:         client_channel_print_threads(...);    break;
    case RES_COMMENT:        client_thread_print_replies(...);     break;
    case RES_MESSAGE:        client_private_message_print_messages(...); break;

    case RES_USER_INFO:      client_print_user(...);               break;
    case RES_TEAM_INFO:      client_print_team(...);               break;
    case RES_CHANNEL_INFO:   client_print_channel(...);            break;
    case RES_THREAD_INFO:    client_print_thread(...);             break;

    case RES_TEAM_CREATED:   client_print_team_created(...);       break;
    case RES_CHANNEL_CREATED:client_print_channel_created(...);    break;
    case RES_THREAD_CREATED: client_print_thread_created(...);     break;
    case RES_REPLY_CREATED:  client_print_reply_created(...);      break;
    case RES_SUBSCRIBED:     client_print_subscribed(...);         break;
    case RES_UNSUBSCRIBED:   client_print_unsubscribed(...);       break;

    case RES_ERROR:
        // dispatch selon sous-code vers client_error_unknown_xxx() ou client_error_unauthorized()
        break;

    case EVT_LOGIN:          client_event_logged_in(...);           break;
    case EVT_LOGOUT:         client_event_logged_out(...);          break;
    case EVT_DM:             client_event_private_message_received(...); break;
    case EVT_TEAM_CREATED:   client_event_team_created(...);        break;
    case EVT_CHAN_CREATED:    client_event_channel_created(...);     break;
    case EVT_THR_CREATED:    client_event_thread_created(...);      break;
    case EVT_REPLY_CREATED:  client_event_thread_reply_received(...); break;
}
```

### 13.4 Gestion des erreurs

Le sous-code du `400` est lu pour appeler la bonne fonction d'erreur de la lib :

```cpp
case RES_ERROR: {
    int sub = stoi(tokens[1]);
    switch (sub) {
        case ERR_USER_NOT_FOUND:    client_error_unknown_user(uuid);    break;
        case ERR_TEAM_NOT_FOUND:    client_error_unknown_team(uuid);    break;
        case ERR_CHANNEL_NOT_FOUND: client_error_unknown_channel(uuid); break;
        case ERR_THREAD_NOT_FOUND:  client_error_unknown_thread(uuid);  break;
        case ERR_ALREADY_EXISTS:    client_error_already_exist();       break;
        case ERR_NOT_LOGGED_IN:
        case ERR_NOT_SUBSCRIBED:    client_error_unauthorized();        break;
        default: printf("[error] %s\n", tokens[2].c_str());
    }
}
```

---

## 14. Sécurité

| Règle | Implémentation |
|-------|---------------|
| Commandes sans LOGIN → `400 2` | Vérification dans `_dispatch()` avant tout switch |
| CREATE channel/thread/comment sans subscription → `400 9` | `isSubscribed()` en début de chaque branche CREATE |
| Push events team filtrés aux abonnés | `broadcastTeam()` vérifie `isSubscribed()` sur chaque client |
| Le créateur ne reçoit pas son propre push event | `except_fd = c.fd()` dans tous les broadcast |

---

## 15. Builder `Msg` — le fluent pattern

```cpp
class Msg {
    ostringstream _ss;
public:
    explicit Msg(int code) { _ss << code; }
    Msg& q(const string& s) { _ss << " \"" << s << '"'; return *this; }
    Msg& n(long v)          { _ss << ' ' << v;           return *this; }
    string str() const      { return _ss.str() + '\n'; }
    operator string() const { return str(); }
};

// Exemples :
Msg(200).q(uuid).str()
// → "200 \"9cf47696-...\"\n"

Msg(223).q(thr_uuid).q(creator_uuid).n(timestamp).q(title).q(body).str()
// → "223 \"uuid\" \"creator\" 1712345678 \"title\" \"body\"\n"

Msg(400).n(ERR_NOT_SUBSCRIBED).q("not subscribed").str()
// → "400 9 \"not subscribed\"\n"
```

---

## 16. Cycle de vie complet d'une requête

Exemple : `/create "Engineering" "desc"` depuis alice, bob connecté mais pas abonné.

```
ALICE (cli)              SERVEUR                    BOB (cli)
─────────────────────────────────────────────────────────────────

/create "Engineering" "desc"

CliInput: Msg(CMD_CREATE)
  .q("Engineering").q("desc")
→ "111 \"Engineering\" \"desc\"\n"
cliSend → wbuf

poll POLLOUT
::send()           ─────────────────────────────►

                   _readClient(alice_fd)
                     recv → rbuf
                     drainLines → ["111 \"Engineering\" \"desc\""]
                     _dispatch(alice, ...)

                   CmdDispatch:
                     parseLine → ["111","Engineering","desc"]
                     code=111=CMD_CREATE, args=["Engineering","desc"]
                     → _cmdCreate(alice, args)

                   CmdTeams (_cmdCreate):
                     ctx.has_team == false  → CREATE TEAM
                     args[0].size() ≤ 32 ✓
                     uuid = newUuid()  → "a2655ee6-..."
                     DataStore::addTeam(uuid, alice_uuid, ...)
                     DataStore::addSub(alice_uuid, uuid)  ← auto-subscribe

                     server_event_team_created(           ← lib Epitech (stderr)
                       uuid, "Engineering", alice_uuid)

                     sendTo(alice,                        ← ACK d'abord
                       Msg(221).q(uuid).q("Engineering").q("desc"))
                     → alice.wbuf += "221 \"a2655ee6-...\" ...\n"

                     broadcast(                           ← push ensuite
                       Msg(304).q(uuid).q("Engineering").q("desc"),
                       except_fd=alice.fd)
                     → bob.wbuf += "304 \"a2655ee6-...\" ...\n"

poll POLLOUT alice:
::send("221 ...\n") ◄──────────────────────────

                                                ─────────────────►
                                                ::send("304 ...\n")

CliRecv (alice):                                CliRecv (bob):
  code = 221                                      code = 304
  → client_print_team_created(                    → client_event_team_created(
      uuid, "Engineering", "desc")                    uuid, "Engineering", "desc")
  [stdout]                                        [stdout]
```

---

## 17. Compilation et dépendances

### 17.1 Dépendances

| Dépendance | Rôle | Paquet |
|-----------|------|--------|
| `g++` ≥ 9 | Compilateur C++17 | `build-essential` |
| `libuuid` | `uuid_generate()` + `uuid_unparse_lower()` | `uuid-dev` |
| `libmyteams.so` | Logging serveur + affichage client | Fourni dans `libs/myteams/` |

### 17.2 Flags

```makefile
CXXFLAGS = -Wall -Wextra -Werror -std=c++17 -I./include -I../libs/myteams
LDFLAGS  = -luuid -L../libs/myteams -lmyteams '-Wl,-rpath,$$ORIGIN/../libs/myteams'
```

**`-Wl,-rpath,$ORIGIN/../libs/myteams`** : encode dans l'ELF le chemin relatif au binaire pour trouver `libmyteams.so` à l'exécution. `$ORIGIN` est remplacé par le répertoire du binaire par le dynamic linker. Sans ça, il faudrait passer par `LD_LIBRARY_PATH`.

**`-fPIC`** sur la lib (si recompilée) : Position Independent Code, obligatoire pour les shared objects.

### 17.3 Ordre de compilation

```
1. libs/myteams/libmyteams.so  (fournie — pas à recompiler)
2. server/myteams_server        (linke -lmyteams)
3. client/myteams_cli           (linke -lmyteams, partage Protocol.cpp avec server)
```

`Protocol.cpp` est partagé entre server et client via l'include direct dans le Makefile client (`../server/src/Protocol.cpp`).

---

## 18. Tests

### 18.1 `test_smoke.py` — 12 scénarios fonctionnels

| Test | Ce qu'il vérifie |
|------|-----------------|
| 1 | LOGIN → reçoit UUID, code 200 |
| 2 | Double LOGIN → `400 3` |
| 3 | USERS → items code 201 |
| 4 | Second client → EVT_LOGIN (301) reçu |
| 5 | CREATE TEAM → `221`, bob reçoit EVT 304 |
| 6 | CREATE CHANNEL → `222` (créateur auto-abonné) |
| 7 | CREATE THREAD → `223` |
| 8 | CREATE COMMENT → `224` |
| 9 | SEND DM → `200`, bob reçoit EVT_DM `303` |
| 10 | LIST → `202`, INFO → `211` |
| 11 | Sécurité : CREATE sans subscription → `400 9` |
| 12 | LOGOUT → `200` avant EVT_LOGOUT `302` aux autres |

### 18.2 `test_edge.py` — 46 scénarios limites

| Section | Scénarios | Ce qu'ils couvrent |
|---------|-----------|-------------------|
| 1 | 5 | Toutes les commandes avant LOGIN → `400 2` |
| 2 | 3 | Noms trop longs, corps trop long |
| 3 | 7 | Arguments manquants pour chaque commande |
| 4 | 5 | UUIDs inexistants (team, user, channel) → `400 4-7` |
| 5 | 3 | CREATE channel/thread/comment sans subscription → `400 9` |
| 6 | 6 | Double subscribe `400 8`, unsubscribe `226`, double-unsub `400 9`, re-subscribe `225`, SUBSCRIBED |
| 7 | 9 | Toutes les transitions de contexte USE + LIST (201-205) + INFO (211-214) |
| 8 | 1 | Déconnexion TCP brutale → EVT_LOGOUT `302` propagé |
| 9 | 7 | Cycle complet save/restart/reload : users, teams, channels, threads, comments, DMs |

### 18.3 Résultats

```
test_smoke.py :  12/12 ✅
test_edge.py  :  46/46 ✅
Total         :  58/58 ✅
```

---

*Fin de la documentation technique — MyTeams v1, C++17, libs Epitech réelles.*
