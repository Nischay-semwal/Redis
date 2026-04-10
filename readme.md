# Mini Redis

A Redis-compatible in-memory key-value store built from scratch in C++ with zero external frameworks. Speaks the real Redis protocol (RESP) — works out of the box with `redis-cli` and `redis-benchmark`.

---

## Features

- **TCP server** — raw POSIX sockets, accepts multiple clients
- **RESP protocol parser** — fully compatible with the official Redis wire protocol
- **LRU eviction** — least recently used keys evicted when capacity is reached
- **TTL expiry** — per-key expiry with `EXPIRE` and `TTL` commands
- **Persistence** — write-ahead log (WAL) survives server restarts

---

## Benchmark

Tested with `redis-benchmark -t set,get -n 10000 -c 1 -q` on the same machine.

| Command | Mini Redis | Real Redis | Ratio |
|---------|-----------|------------|-------|
| SET | 9,832 req/s | 25,839 req/s | 38% |
| GET | 14,064 req/s | 26,595 req/s | 53% |

**Multi-connection (50 parallel clients):**

| Command | Mini Redis | Real Redis | Ratio |
|---------|-----------|------------|-------|
| SET | 128,205 req/s | 212,765 req/s | 60% |
| GET | 129,870 req/s | 200,000 req/s | 65% |

### Why is real Redis faster?

- Redis uses a single-threaded **epoll event loop** — handles thousands of connections without blocking. This server accepts one client at a time (blocking I/O).
- Redis has a custom memory allocator (`jemalloc`) tuned for small, frequent allocations. This server uses standard STL containers.
- Redis has been optimized by a team of engineers over 15 years. This was built in a few weeks as a learning project.

---

## Supported Commands

| Command | Example | Description |
|---------|---------|-------------|
| `PING` | `PING` | Returns PONG |
| `SET` | `SET name A` | Store a key-value pair |
| `GET` | `GET name` | Retrieve value by key |
| `DEL` | `DEL name` | Delete a key |
| `EXISTS` | `EXISTS name` | Returns 1 if key exists, 0 if not |
| `EXPIRE` | `EXPIRE name 60` | Set key to expire in N seconds |
| `TTL` | `TTL name` | Get remaining time to live in seconds |

---

## How It Works

### Architecture

```
Client (redis-cli)
      |
      | TCP connection on port 6379
      |
 [ Network Layer ]      — POSIX sockets, accept loop
      |
 [ RESP Parser ]        — parses raw bytes into command arrays
      |
 [ Command Router ]     — dispatches SET/GET/DEL/EXPIRE/TTL
      |
 [ LRU Store ]          — unordered_map + doubly linked list
      |
 [ WAL Logger ]         — appends writes to wal.log for persistence
```

### LRU Eviction

Uses the classic O(1) LRU cache implementation — a doubly linked list tracking access order combined with a hash map storing iterators for O(1) node access. Most recently used keys move to the front. On capacity overflow, the tail (least recently used) is evicted.

### Persistence (WAL)

Every write command (SET, DEL, EXPIRE) is appended to `wal.log` before returning. On startup the server replays the log line by line to restore state. This is the same Write-Ahead Log pattern used by PostgreSQL and Redis AOF mode.

### TTL Expiry

Expiry deadlines are stored as `std::chrono::steady_clock::time_point` values. On every GET the server checks if the current time has passed the deadline — if so the key is lazily deleted and nil is returned.

---

## Build & Run

**Requirements:** GCC/Clang with C++17, CMake, `redis-tools` (for testing)

```bash
# Clone and build
git clone https://github.com/yourusername/mini-redis
cd mini-redis
mkdir build && cd build
cmake ..
make

# Run the server
./mini-redis
```

**Test with redis-cli** (in a second terminal):

```bash
redis-cli PING
redis-cli SET name Rahul
redis-cli GET name
redis-cli EXPIRE name 10
redis-cli TTL name
redis-cli DEL name
```

**Run benchmark:**

```bash
redis-benchmark -p 6379 -t set,get -n 10000 -q -c 1
```

---

## Tech Stack

- **Language:** C++17
- **Networking:** POSIX sockets (`socket`, `bind`, `listen`, `accept`, `recv`, `send`)
- **Concurrency:** `std::thread`, `std::mutex` (STL)
- **Data structures:** `std::unordered_map`, `std::list`, `std::chrono`
- **Build:** CMake + GCC/Clang
- **Testing:** `redis-cli`, `redis-benchmark`

