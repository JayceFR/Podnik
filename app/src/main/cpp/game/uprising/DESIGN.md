# Podnik: Uprising

Survival is one rebel against the army. Uprising is the war that rebel starts.

Co-op for 2-4 players, in runs of about 15 minutes. Free the map sector by sector, then storm the
army's HQ. Hacking a sector's computer takes 20 seconds, leaves the hacker helpless, and turns its
soldiers to your side.

**Status:** up to 4 players can walk around the same map. Next: one room that's fun.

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

New questions go here before the code that depends on them.

### D1. Who runs the real game?
- **Host's phone** (recommended): free, works without internet. The host has no lag and could cheat,
  which hardly matters in co-op. If the host leaves, the run ends.
- **Every phone, in lockstep:** very little data, but everyone waits for the slowest phone, and all
  maths must match exactly on every phone.

**Decision:** Host's phone.

### D2. How often does the game tick, and how often do we send?
- **30 ticks, 20 snapshots a second** (recommended): easy on batteries. Needs interpolation.
- **60 and 60:** feels sharper, three times the packets.

**Decision:** 30 ticks, 20 snapshots a second. 30 doesn't divide by 20, so sends alternate between 1 and
2 ticks apart. Each snapshot carries its tick number, so interpolation stays even.

### D3. What does your own phone predict before the host answers?
- **Only your movement** (recommended): moving feels instant. Hits show after one round trip.
- **Movement and shots:** shooting feels better too, but sometimes a hit is taken back.
- **Nothing:** simplest. Everything lags by one round trip.

**Decision:** Only your movement.

### D4. How do all phones get the same map?
- **Send a seed** (recommended): 4 bytes. The generator needs its own random numbers, because
  `rand()` can differ between devices.
- **Send the tiles:** always right, but 9 sectors of 64x64 need splitting over several packets.

**Decision:** Send a seed.

### D5. What happens when a player's connection drops?
- **They go down where they stand, and can rejoin for 60 seconds** (recommended)
- **They're out of the run**

**Decision:** They go down where they stand, and can rejoin for 60 seconds. If they were hacking, the hack
stops. A drop is noticed after 5 seconds without a packet.

### D6. What does the camera show?
- **Your own part of the map:** everyone can go their own way.
- **Everyone on one screen:** always together, but nobody can defend another sector.

**Decision:** Your own part of the map.

## Building it

| Step | What | Status |
|---|---|---|
| 1. Packets | Bytes, socket, header, acks | Done |
| 2. Connection | Join, drop, rejoin, messages that must arrive | Done |
| 3. Moving together | Fixed ticks, shared map, snapshots, interpolation, prediction | Done |
| 4. One room | Hack, waves, revive, soldiers switching sides | Next |
| 5. On phones | Menu, touch joystick, finding games on the Wi-Fi | Built, not tried on a phone yet |

After step 4, play it with a friend. If you don't both want another go, change the design before
adding more.

## The game

| Folder | Job |
|---|---|
| `sim/` | The rules: map and movement. Whole numbers only, so every phone gets the same result |
| `game/` | `HostGame` runs the rules, `ClientGame` hides the lag, `Protocol` is what they send |
| `view/` | Menus, joystick and drawing, with survival's art |

## The networking layer

From the top down. The game only uses the first one.

| File | Job |
|---|---|
| `net/Connection` | `Host` and `Client`: joining, leaving, sending |
| `net/Finder` | Finding games on the same Wi-Fi |
| `net/Players` | Who is in which slot, and who may come back |
| `net/Reliable` | Messages that arrive once and in order |
| `net/Acks` | What arrived, what got lost, the ping |
| `net/Packet` | Header and sequence numbers |
| `net/Bytes`, `net/UdpSocket` | Numbers to bytes, bytes to the network |

There's no encryption, which is fine on home Wi-Fi. Look at this again before playing over the
internet.

```bash
cmake -S app/src/main/cpp/game/uprising -B build/uprising
cmake --build build/uprising
ctest --test-dir build/uprising --output-on-failure
./build/uprising/uprising host 4000      # and in another terminal:
./build/uprising/uprising join 127.0.0.1:4000 10 50
```

On Android the app targets SDK 36. From 37 on, Android blocks the local network until the player
allows it, so ask for `ACCESS_LOCAL_NETWORK` in the app before raising it.
