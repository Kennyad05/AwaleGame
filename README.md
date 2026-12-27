# Awalé Game Server — User Manual

**4IF — Network Programming — TP 2/3/4**
**Authors: Adam Kenny, Phillip Gershovich**

A client/server application in C for playing Awalé over the network. Players
connect with a username, challenge each other, and play games whose rules are
checked by the server. Other users can watch games, everyone can chat, and
finished games are saved so they can be replayed later.

The exact messages exchanged between client and server are described in
[`PROTOCOL.md`](PROTOCOL.md).

---

## 1. Features implemented

| Feature (from the assignment) | Status | Commands |
|---|---|---|
| Awalé rules: board, legal moves, captures, scores, winner | ✅ | `MOVE` |
| Register with a username | ✅ | `LOGIN` |
| List online users | ✅ | `LIST` |
| Challenge a player, who can accept or refuse | ✅ | `CHALLENGE`, `ACCEPT`, `REFUSE` |
| Server picks the first player at random and checks every move | ✅ | — |
| Several games at the same time | ✅ | — |
| List games in progress | ✅ | `GAMES` |
| Observer mode (spectators get the board and score live) | ✅ | `WATCH`, `UNWATCH` |
| Chat inside a game (players + spectators) | ✅ | `SAY` |
| Chat outside a game (private and to everyone) | ✅ | `MSG`, `ALL` |
| Bio of up to 10 lines, viewable by others | ✅ | `BIO` |
| Private mode: only friends can watch your games | ✅ | `FRIEND`, `PRIVATE` |
| Save played games and review them later | ✅ | `HISTORY`, `REPLAY` |
| Data kept after a server restart (profiles and games) | ✅ (extra) | — |
| Robust to clients disconnecting at any moment | ✅ | — |

---

## 2. Compiling

### Requirements

- **Linux** (or **WSL** on Windows) with `gcc` and `make`
  (Ubuntu: `sudo apt install build-essential`), or
- **macOS** with the command-line tools (`xcode-select --install`).

The code uses POSIX sockets and `select()`, so it does not compile natively on
Windows: use WSL.

### Build

In the project folder:

```
make
```

This builds four programs:

| Program | What it is |
|---|---|
| `server` | The Awalé server |
| `client` | The client used by each player |
| `test_rules` | Automatic tests of the game rules |
| `test_local` | Two players on one keyboard, without network (rules check) |

Other `make` targets:

| Command | Effect |
|---|---|
| `make test` | Run the rule tests (prints `All rule tests passed.`) |
| `make clean` | Delete compiled files |
| `make reset` | Delete all saved data (`data/` folder): profiles and game history |

---

## 3. Running

### Server

```
./server [port]
```

The default port is **1977**. On start, the server loads the saved data and
prints:

```
Loaded 0 profile(s) and 0 saved game(s) from data/
Awale server listening on port 1977 (type 'quit' to stop)
```

Type **`quit`** (then Enter) in the server terminal to stop it. Saved profiles
and games are kept for the next start.

### Clients

```
./client [host] [name] [port]
```

| Argument | Default | Meaning |
|---|---|---|
| `host` | `localhost` | Name or IP address of the computer running the server |
| `name` | (none) | Username: if given, the client logs in automatically |
| `port` | `1977` | Must match the server's port |

Examples:

```
./client localhost alice          # same computer as the server
./client 192.168.1.23 bob         # server on another computer of the network
./client                          # then type LOGIN <name> yourself
```

The client sends each line you type to the server and prints everything the
server sends. Messages from other players (challenges, moves, chat) appear at
any time, even while you are typing. To leave, type `QUIT` (or press Ctrl+D).

---

## 4. Quick start: a first game

Open three terminals in the project folder.

| Terminal | Type |
|---|---|
| 1 | `./server` |
| 2 | `./client localhost alice` |
| 3 | `./client localhost bob` |

Then, in the clients:

1. **alice:** `CHALLENGE bob` — bob sees
   `INFO alice challenges you! Type ACCEPT alice or REFUSE alice`
2. **bob:** `ACCEPT alice` — the game starts and both see the board:

   ```
   EVENT START 1 alice bob alice
   INFO you play the BOTTOM row, your pits are numbered 1-6 left to right
   BOARD 1
           6    5    4    3    2    1     <- bob (score 0)
         [  4][  4][  4][  4][  4][  4]
         [  4][  4][  4][  4][  4][  4]
           1    2    3    4    5    6     <- alice (score 0)
   Turn: alice
   END
   INFO your turn: MOVE <1-6>
   ```
3. The player whose turn it is types `MOVE <1-6>`, for example `MOVE 3`.
   Both players (and spectators) get the new board after each move.
4. Continue until the game ends. The result is announced and the game is
   saved: `INFO game 1 saved - REPLAY 1 to review it`.

Type `HELP` at any time for the list of commands.

---

## 5. Playing Awalé

### The board

```
        6    5    4    3    2    1     <- top player (second in the challenge)
      [  4][  4][  4][  4][  4][  4]
      [  4][  4][  4][  4][  4][  4]
        1    2    3    4    5    6     <- bottom player (the one who challenged)
```

- The player who sent the challenge plays the **bottom row**, the other one
  the **top row**. The server chooses at random who plays first.
- Each player numbers **their own six pits 1 to 6**, as printed next to their
  row: left to right for the bottom player, right to left for the top player.
  `MOVE 1` always means your first pit.
- Seeds move **counter-clockwise**: along the bottom row to the right, then
  along the top row to the left.

### Rules applied by the server

- **Sowing:** you take all the seeds of one of your pits and drop one in each
  following pit. With 12 seeds or more, the pit you started from is skipped.
- **Capture:** if your last seed lands on your opponent's side and that pit now
  holds **2 or 3** seeds, you capture them, as well as the previous pits on
  their side that also hold 2 or 3 (going backwards).
- **Grand slam:** a capture that would take **all** your opponent's seeds is
  cancelled (the move is played but nothing is captured).
- **Feeding:** if your opponent has no seeds, you **must** play a move that
  gives them some.
- **End of the game:**
  - a player reaches **25 seeds** or more: highest score wins;
  - the player to move has no legal move (e.g. cannot feed the opponent):
    each player adds the seeds left on their side to their score;
  - a safety limit of 400 moves stops endless games the same way;
  - a player gives up (`FORFEIT`) or disconnects: the opponent wins.
- Equal scores give a **draw**.

Illegal moves are refused with an explanation, and you can play again:

```
ERR not your turn
ERR That pit is empty
ERR Pit must be between 1 and 6
ERR Your opponent has no seeds: you must play a move that gives them some
```

---

## 6. Client commands

Commands are **not case-sensitive** (`move 3` = `MOVE 3`). Every command
gets an answer starting with `OK` (success) or `ERR` (failure, with the
reason). Commands other than `LOGIN`, `HELP` and `QUIT` need you to be logged in.

### Account

| Command | Description |
|---|---|
| `LOGIN <name>` | Log in. Names: 1 to 16 letters, digits or `_`, not already used by an online player. Logging in again later with the same name gets your profile back (`OK welcome back alice`). |
| `LIST` | Online users and what they are doing (idle, playing, watching). |
| `QUIT` | Disconnect. |
| `HELP` | List of commands. |

```
LIST online users:
  alice (you) - idle
  bob - playing vs carl (game 2)
  dave - watching game 2
END
```

### Games

| Command | Description |
|---|---|
| `CHALLENGE <name>` | Challenge an online player who is not already in a game. One pending challenge at a time: a new one replaces the previous one. |
| `ACCEPT <name>` | Accept `<name>`'s challenge: the game starts. |
| `REFUSE <name>` | Refuse it: `<name>` gets `EVENT REFUSED <you>`. |
| `MOVE <1-6>` | Play one of your pits (see section 5). |
| `BOARD` | Show the board of your game (or the game you watch) again. |
| `FORFEIT` | Give up: your opponent wins. |

### Spectating

| Command | Description |
|---|---|
| `GAMES` | List the games in progress, with scores, whose turn it is and the number of spectators. Private games are marked `PRIVATE`. |
| `WATCH <game_id>` | Watch a game: you receive the board after every move, the chat and the result. Not possible while playing. Up to 10 spectators per game. |
| `UNWATCH` | Stop watching. |

```
GAMES in progress:
  game 1: alice (0) vs bob (0) - alice to play - 0 spectator(s)
END
```

Players are told when someone starts or stops watching their game.

### Chat

| Command | Description | Received as |
|---|---|---|
| `SAY <text>` | Message to everyone in the game you play or watch (players and spectators). | `CHAT alice <text>` (or `CHAT carl(spectator) <text>`) |
| `MSG <name> <text>` | Private message to one online user, in or out of a game. | `PM alice <text>` |
| `ALL <text>` | Message to every online user. | `BROADCAST alice <text>` |

### Profile: bio, friends, private mode

| Command | Description |
|---|---|
| `BIO` | Show your bio. |
| `BIO <name>` | Show someone's bio (also works when they are offline). |
| `BIO ADD <text>` | Add a line to your bio: up to 10 lines of 80 plain ASCII characters. |
| `BIO CLEAR` | Erase your bio. |
| `FRIEND` (or `FRIEND LIST`) | Your friends, with who is online. |
| `FRIEND ADD <name>` | Add a friend (any user who has logged in at least once). They are told about it if online. |
| `FRIEND DEL <name>` | Remove a friend. |
| `PRIVATE` | Show whether private mode is on. |
| `PRIVATE ON` / `PRIVATE OFF` | Private mode on/off. |

**Private mode:** when you are in private mode, only your friends can watch
your games, and only your friends and opponents can see your saved games
(`HISTORY`, `REPLAY`). If you turn it on during a game, or remove a friend who
is watching, spectators who are no longer allowed are removed straight away.
Friendship is one-way: adding carl as a friend lets carl watch your games, not
the other way round.

### Saved games

Every finished game is saved, whatever the way it ended.

| Command | Description |
|---|---|
| `HISTORY` | Your saved games, most recent first (20 at most). |
| `HISTORY <name>` | Someone else's saved games. |
| `REPLAY <id>` | A saved game: players, result, the list of all moves and the final board. |
| `REPLAY <id> <n>` | The board after move `n` (`0` = starting position). Use it to step through a game move by move. |

```
HISTORY of alice: 2 game(s)
  game 2  2026-11-02 08:23  alice 0 - 0 bob  winner: alice by forfeit, 3 moves
  game 1  2026-11-02 08:23  alice 19 - 26 bob  winner: bob, 104 moves
  REPLAY <id> to review a game
END
```

```
REPLAY game 1 (2026-11-02 08:23): alice vs bob, alice started
  result: alice 19 - 26 bob, winner: bob
   1. alice 2    2. bob 3    3. alice 1    4. bob 6    5. alice 4    6. bob 4
   ...
  final position:
        6    5    4    3    2    1     <- bob (score 26)
      [  0][  0][  0][  0][  0][  0]
      [  1][  0][  0][  0][  0][  2]
        1    2    3    4    5    6     <- alice (score 19)
Game over: bob wins 19 - 26
  REPLAY 1 <n> shows the board after move n
END
```

---

## 7. Server side

### Console

The server prints what happens, which is useful during a demonstration:

```
[+] new connection from 127.0.0.1
[*] alice logged in
[alice] CHALLENGE bob
[G] match 1 started: alice vs bob, bob starts
[-] bob disconnected
[G] match 1 ended: alice 0 - 0 bob (winner: alice)
```

`[+]`/`[-]` connections, `[*]` logins, `[name]` each command received,
`[G]` games, `[!]` errors (e.g. a file could not be written).

The only keyboard command is `quit`.

### Saved data

Everything is stored as plain text in the `data/` folder, created
automatically next to the server:

| File | Contents | Written |
|---|---|---|
| `data/profiles.txt` | Each user's bio, friends and private mode | After every change (via a temporary file renamed over the old one, so the file is never half-written) |
| `data/games.txt` | One line per finished game: players, who started, result, how it ended, date and the list of moves | When a game ends (added at the end) |

A game is stored as its list of moves: `REPLAY` rebuilds any position by
replaying the moves with the same rules engine as the live game. Damaged or
unknown lines are ignored when loading. `make reset` deletes `data/` to start
from an empty server.

---

## 8. Behaviour in special situations

| Situation | What happens |
|---|---|
| A player disconnects (or closes the client) during a game | They lose by forfeit; the opponent and spectators are told; the game is saved. |
| A spectator disconnects | They are removed from the game's spectators. |
| A user with a pending challenge disconnects | The challenge is cancelled and the challenger is told. |
| A client sends several commands at once, or a command in several pieces | Handled correctly: the server only processes complete lines. |
| The server stops | Clients print `Disconnected from server.` Profiles and finished games are kept. |
| The server is full (100 clients, 50 games) | New connections get `ERR server full`; new games get an error. |

---

## 9. Limits

| Item | Limit |
|---|---|
| Connected clients | 100 |
| Games in progress | 50 |
| Spectators per game | 10 |
| Username | 1-16 characters: letters, digits, `_` |
| Bio | 10 lines of 80 ASCII characters |
| Friends | 20 per user |
| Users ever registered | 200 |
| Moves per game | 400 (the game then ends) |
| Line length | 1024 bytes |

These are constants in the header files (`server.h`, `profile.h`, `awale.h`,
`common.h`) and can be changed before compiling.

---

## 10. Project structure

| File | Role |
|---|---|
| `awale.c/h` | The game rules: board, moves, captures, end of game, ASCII board. Knows nothing about the network. |
| `net.c/h` | Socket helpers shared by server and client: listen, connect, send a line, read complete lines. |
| `server.c/h` | Server main loop with `select()`, connections and disconnections. |
| `commands.c/h` | One function per client command, and the table linking command names to functions. |
| `match.c/h` | A game in progress: players, spectators, turns, sending the board, end of game. |
| `profile.c/h` | What the server remembers about a username: bio, friends, private mode. |
| `storage.c/h` | Saving and loading profiles and games in `data/`. |
| `client.c` | The client: sends what you type, prints what the server sends. |
| `common.h` | Settings shared by server and client (port, sizes). |
| `test_rules.c`, `test_local.c` | Rule tests and local two-player game. |
| `PROTOCOL.md` | The client/server protocol and the design choices. |

**Adding a command** only requires writing its function in `commands.c` and
adding one line to the `COMMANDS` table: the server loop, `HELP` and the
client do not change.

---

## 11. Testing

- `make test` runs the automatic tests of the tricky rules (captures,
  grand slam, feeding, 12+ seeds, illegal moves).
- `./test_local` plays a game on one keyboard without network.
- The server can be tested without the client, with `nc localhost 1977`, by
  typing protocol commands directly.

---

## 12. Known limitations

- **No passwords:** a username is only reserved while its owner is online.
  Someone else can log in with it when its owner is offline, and gets that
  profile.
- **No reconnection:** a player who disconnects loses the game in progress.
- Games still in progress when the server is stopped are not saved.
- Messages are not encrypted.
- Bios and messages use plain ASCII.
