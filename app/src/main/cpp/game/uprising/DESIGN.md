# Podnik: Uprising

Survival is one rebel against the army. Uprising is the war that rebel starts.

Co-op for 2-4 players, in runs of about 15 minutes. Free the map sector by sector, then storm the
army's HQ. Hacking a sector's computer takes 20 seconds, leaves the hacker helpless, and turns its
soldiers to your side.

**Status:** a proposal. Nothing here is final until it's in the decision log.

## How it fits together

```
        your phone (client)                        the host's phone
  +---------------------------+            +---------------------------+
  | input  -> prediction      |  inputs    | simulation, fixed ticks   |
  | view   <- interpolation   | ---------> | players, soldiers, hacks  |
  |                           | <--------- |                           |
  +------------+--------------+  snapshots +------------+--------------+
               |                                        |
            net/   connection, acks, packets, UDP socket
```

Three rules keep this manageable:

1. `net/` knows nothing about the game. It moves bytes.
2. The simulation knows nothing about drawing or sockets, so it can run in a test.
3. Drawing never changes the simulation. (Survival mixes these, so `game_loop.c` can't be reused
   directly. Its art, guns and algorithms can.)

## Decision log

Write your answer under **Decision**, with a short reason.

### D1. Who runs the real game?
- **Host's phone** (recommended): free, works without internet. The host has no lag and could cheat,
  which hardly matters in co-op. If the host leaves, the run ends.
- **Every phone, in lockstep:** very little data, but everyone waits for the slowest phone, and all
  maths must match exactly on every phone.

**Decision:**

### D2. How often does the game tick, and how often do we send?
- **30 ticks, 20 snapshots a second** (recommended): easy on batteries. Needs interpolation.
- **60 and 60:** feels sharper, three times the packets.

**Decision:**

### D3. What does your own phone predict before the host answers?
- **Only your movement** (recommended): moving feels instant. Hits show after one round trip.
- **Movement and shots:** shooting feels better too, but sometimes a hit is taken back.
- **Nothing:** simplest. Everything lags by one round trip.

**Decision:**

### D4. How do all phones get the same map?
- **Send a seed** (recommended): 4 bytes. The generator needs its own random numbers, because
  `rand()` can differ between devices.
- **Send the tiles:** always right, but 9 sectors of 64x64 need splitting over several packets.

**Decision:**

### D5. What happens when a player's connection drops?
- **They go down where they stand, and can rejoin for 60 seconds** (recommended)
- **They're out of the run**

**Decision:**

## Building it

| Step | You write | Provided |
|---|---|---|
| 1. Packets | `net/` exercises 1-5 | Tests, bad network simulator, demo |
| 2. Connection | Join, time out, resend important messages | Tests |
| 3. Moving together | Snapshots, interpolation, prediction | Window, joystick, map |
| 4. One room | Your choice | Hack, waves, revive, soldiers switching sides |
| 5. On phones | Finding games on the Wi-Fi | Android permissions and build |

After step 4, play it with a friend. If you don't both want another go, change the design before
adding more. Steps 2 and 3 depend on D1-D5, so their exercises come after those decisions.

## Exercises

From the repo root:

```bash
cmake -S app/src/main/cpp/game/uprising -B build/uprising
cmake --build build/uprising
./build/uprising/net_tests 1
```

| # | File | You learn |
|---|---|---|
| 1 | `net/Bytes.cpp` | Byte order, never trusting a length |
| 2 | `net/UdpSocket.cpp` | The socket system calls |
| 3 | `net/Packet.cpp` | Numbers that wrap around, checking headers |
| 4 | `net/Acks.cpp` | Packing 33 acks into 6 bytes |
| 5 | `net/Acks.cpp` | Round-trip time and spotting losses |

Then run `net_demo` in two terminals (see `tools/NetDemo.cpp`) and add loss and lag.
