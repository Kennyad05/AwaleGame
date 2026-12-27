# Awalé Server Protocol

## General rules

- Text over TCP, **one message per line**, ending with `\n`.
- A message is a **command word** followed by arguments separated by spaces.
  The last argument may contain spaces (chat text, bio lines).
- Commands are case-insensitive (`move 3` = `MOVE 3`).
- Usernames: 1-16 characters, letters/digits/underscore, unique among online users.
- Max line length: 1024 bytes.
- Every client command gets either `OK ...` or `ERR <reason>` back.
  Other server lines (`EVENT`, `BOARD`, `CHAT`...) can arrive **at any time**,
  so the client must always be listening to the socket (with `select()`).

## Client -> Server

| Command | Meaning |
|---|---|
| `LOGIN <name>` | Register with a username (must be the first command) |
| `LIST` | List online users and their state (idle / in game) |
| `CHALLENGE <name>` | Challenge a player |
| `ACCEPT <name>` | Accept a pending challenge from `<name>` |
| `REFUSE <name>` | Refuse a pending challenge from `<name>` |
| `MOVE <1-6>` | Play a pit in your current game |
| `BOARD` | Show your current game's board again |
| `FORFEIT` | Give up your current game |
| `GAMES` | List games in progress |
| `WATCH <game_id>` | Spectate a game |
| `UNWATCH` | Stop spectating |
| `SAY <text>` | Chat to everyone in your game (players + spectators) |
| `MSG <name> <text>` | Private message to one user |
| `ALL <text>` | Message to everyone online |
| `BIO` / `BIO <name>` | Show your bio / someone's bio (works for offline users too) |
| `BIO ADD <text>` | Add a line to your bio (max 10 lines of 80 ASCII characters) |
| `BIO CLEAR` | Empty your bio |
| `FRIEND` / `FRIEND LIST` | Show your friends |
| `FRIEND ADD <name>` / `FRIEND DEL <name>` | Add / remove a friend (friends may watch your private games) |
| `PRIVATE` / `PRIVATE ON` / `PRIVATE OFF` | Show / set private mode: only your friends may watch your games |
| `HISTORY` / `HISTORY <name>` | List the saved games of a player (yours if no name), most recent first |
| `REPLAY <game_id>` | Review a saved game: result, list of all moves, final board |
| `REPLAY <game_id> <n>` | Board after move `n` (`0` = starting position), to step through a game |
| `HELP` | List commands |
| `QUIT` | Disconnect |

## Server -> Client

| Message | Meaning |
|---|---|
| `INFO <text>` | Informational message (e.g. welcome message on connection) |
| `OK <info>` | Last command succeeded |
| `ERR <reason>` | Last command failed (e.g. `ERR not your turn`) |
| `EVENT CHALLENGE <name>` | `<name>` challenges you |
| `EVENT REFUSED <name>` | `<name>` refused your challenge |
| `EVENT START <game_id> <p0> <p1> <first>` | A game starts, `<first>` plays first |
| `EVENT MOVE <game_id> <name> <pit>` | A move was played |
| `EVENT END <game_id> <winner\|draw> <score0> <score1>` | Game over (sent to players and spectators) |
| `EVENT WATCH <game_id> <p0> <p1>` | You are now spectating this game |
| `BOARD <game_id>` ... `END` | ASCII board, several lines, ended by a line `END` |
| `CHAT <from> <text>` | Game chat, sent to players and spectators (`<from>` is `name(spectator)` for spectators) |
| `PM <from> <text>` | Private message |
| `BROADCAST <from> <text>` | Message to everyone |
| `LIST` ... `END` | Multi-line answer (user list, games, bio, history...) |
| `HISTORY of <name>: ...` ... `END` | List of saved games |
| `REPLAY game <id> ...` ... `END` | A saved game: summary, moves and a board |

## Example session

```
C(alice): LOGIN alice                 S: OK welcome alice
C(bob):   LOGIN bob                   S: OK welcome bob
C(alice): CHALLENGE bob               S->alice: OK challenge sent
                                      S->bob:   EVENT CHALLENGE alice
C(bob):   ACCEPT alice                S->both:  EVENT START 1 alice bob bob
                                      S->both:  BOARD 1 ... END
C(alice): MOVE 3                      S->alice: ERR not your turn
C(bob):   MOVE 3                      S->both:  EVENT MOVE 1 bob 3
                                      S->both:  BOARD 1 ... END
```

## Design choices

- **The server is the only authority.** The client only sends text and prints
  what it receives; all rules are checked by the server with `awale_play()`.
  A modified client cannot cheat.
- **Text protocol:** easy to debug — you can test the server with
  `nc localhost 1977` and type commands by hand.
- **Extensible:** adding a feature = adding one command name + one handler
  function in the server's command table. Nothing else changes.
- **Profiles vs connections:** a `Client` is one network connection; a `Profile`
  is what the server remembers about a username (bio, friends, private mode).
  It survives disconnections: log in again with the same name and it is still there.
- **Private mode:** a game can be watched only if, for each player in private
  mode, the spectator is in that player's friend list. Turning private mode on
  (or removing a friend) during a game removes spectators who are no longer allowed.
- **Disconnection:** if a player disconnects during a game, they lose it by
  forfeit and the opponent is told. Their challenges are cancelled, and a
  spectator who disconnects simply stops watching. The server keeps running.
- **Saving (persistence):** everything is stored as plain text in `data/`:
  - `data/profiles.txt` — bios, friends, private mode. Rewritten after every
    change, through a temporary file + `rename()`, so a crash can never leave
    it half-written.
  - `data/games.txt` — one line per finished game (players, who started,
    result, how it ended, date and the list of moves). Only appended to.
  A game is saved as its list of moves, not as boards: replaying the moves
  from the start with the rules engine rebuilds any position. On restart the
  server reloads profiles and continues the game numbering. `make reset`
  deletes `data/`.
- **Private mode and saved games:** a player in private mode only lets their
  friends (and their opponent) see their saved games in `HISTORY` / `REPLAY`.
