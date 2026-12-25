# SimNoC - Network-on-Chip Simulator

A lightweight, configurable **Network-on-Chip (NoC)** simulator written in **SystemC**
(IEEE 1666). Designed for academic research and teaching, SimNoC models
packet-level communication between routers with cycle-accurate clock support,
multiple topologies, configurable traffic patterns (Noxim-compatible), and
automatic report generation.

---

## Table of Contents

1. [Overview](#overview)
2. [Project Structure](#project-structure)
3. [Prerequisites](#prerequisites)
4. [Building](#building)
5. [Running the Simulator](#running-the-simulator)
6. [Configuration File](#configuration-file)
7. [Classes and Modules](#classes-and-modules)
8. [Supported Topologies](#supported-topologies)
9. [Routing Algorithms](#routing-algorithms)
10. [Traffic Models](#traffic-models)
11. [Output Report](#output-report)
12. [Examples](#examples)
13. [License](#license)

---

## Overview

SimNoC simulates a Network-on-Chip where multiple routers are interconnected
via links (FIFOs). Each router has a local injection port connected to a
traffic generator, and **customizable network ports** connected to neighboring
routers (the number of network ports depends on the topology and the router's
position within it). Packets traverse the network hop-by-hop, and the simulator
collects statistics such as latency, packet loss, and throughput.

The simulator is **configuration-driven**: all parameters (number of routers,
topology, traffic model, simulation time, etc.) are read from a plain-text
configuration file, so no recompilation is needed to run different scenarios.

---

## Project Structure

```
SimNoC/
├── build.sh                  # Build script (CMake wrapper)
├── CMakeLists.txt            # CMake build definition
├── configs/                  # Configuration files
│   ├── config.txt            # Example: 2 routers, direct topology
│   ├── config_ring4.txt      # Example: 4 routers, ring topology
│   ├── config_mesh3x3.txt    # Example: 9 routers, 3x3 mesh
│   └── config_mesh4x4.txt    # Example: 16 routers, 4x4 mesh
├── include/                  # Header files
│   ├── config.h              # Configuration structure and parser
│   ├── packet.h              # Packet structure definition
│   ├── router.h              # Router SystemC module
│   └── traffic_gen.h         # Traffic generator SystemC module
├── src/                      # Source files
│   ├── config.cpp            # Configuration parser implementation
│   ├── main.cpp              # Top-level sc_main: builds network, runs simulation
│   ├── router.cpp            # Router module implementation
│   └── traffic_gen.cpp       # Traffic generator module implementation
├── Reports/                  # Generated simulation reports (created at runtime)
└── README.md                 # This file
```

---

## Prerequisites

- **SystemC** 2.3.3 or later (IEEE 1666)
- **CMake** 3.20 or later
- A C++17-compatible compiler (GCC, Clang, or Xcode on macOS)

---

## Building

SimNoC includes a `build.sh` script that wraps CMake for a one-command build.
The script automatically detects the project directory (no hardcoded paths),
so it works regardless of where you clone or move the project.

### Default (Release) build

```bash
cd /path/to/SimNoC   # Replace with your actual project directory
./build.sh
```

This creates a `build/` directory, configures with CMake, and compiles the
`SimNoC` executable.

### Clean build

```bash
./build.sh clean
```

Removes the `build/` directory and rebuilds from scratch.

### Debug build

```bash
./build.sh debug
```

Builds with debug symbols (`-g`) and no optimizations (`-O0`).

### Manual build (alternative)

```bash
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)       # Linux
# or
make -j$(sysctl -n hw.ncpu)  # macOS
```

The resulting executable is `build/SimNoC`.

> **Important:** If you moved or renamed the SimNoC project directory (e.g., from `NoC` to `SimNoC`), CMake may complain that the `CMakeCache.txt` points to a different directory. The `build.sh` script detects this automatically and removes the stale build directory. If you build manually, simply delete the `build/` folder and recreate it:
>
> ```bash
> rm -rf build
> mkdir -p build && cd build
> cmake -DCMAKE_BUILD_TYPE=Release ..
> ```

---

## Running the Simulator

Run the executable from the project root directory. All paths are relative:

```bash
# From the SimNoC project root:
./build/SimNoC configs/config.txt

# From the build directory:
cd build
./SimNoC ../configs/config.txt
```

After the simulation finishes, a timestamped report is written to the
`Reports/` folder at the project root.

---

## Configuration File

The simulator is driven entirely by a plain-text configuration file using
`key = value` syntax. Lines starting with `#` are comments.

### Configuration Parameters

| Key | Type | Description | Example |
|-----|------|-------------|---------|
| `topology` | string | Network topology: `direct`, `ring`, `line`, or `mesh` | `mesh` |
| `mesh_rows` | int | Mesh rows (for mesh topology only) | `3` |
| `mesh_cols` | int | Mesh columns (for mesh topology only) | `3` |
| `num_routers` | int | Total number of routers (for direct/ring/line; derived for mesh) | `4` |
| `traffic_model` | string | Traffic pattern model (see Traffic Models section) | `uniform_random` |
| `num_packets_per_router` | int | How many packets each router generates | `20` |
| `send_interval_cycles` | int | Minimum clock cycles between packet injections | `3` |
| `buffer_size` | int | FIFO depth for links and router output queues | `4` |
| `link_delay_cycles` | int | Link delay in cycles (reserved for future use) | `1` |
| `router_delay_cycles` | int | Router delay in cycles (reserved for future use) | `1` |
| `enable_virtual_channels` | bool | Enable virtual channels: `true` or `false` | `false` |
| `num_virtual_channels` | int | Number of virtual channels per physical port (when enabled) | `1` |
| `router_type` | string | Router communication type: `wired_only`, `wireless_only`, or `hybrid` | `hybrid` |
| `wireless_enabled` | bool | Whether routers have wireless interface: `true` or `false` | `true` |
| `wireless_ports` | int | Number of wireless ports per router | `1` |
| `wireless_range` | float | Wireless communication range (in hops) | `3.0` |
| `wireless_bandwidth` | float | Wireless link bandwidth factor | `1.0` |
| `simulation_time_us` | float | Total simulation time in microseconds | `10000` |
| `clock_period_ns` | float | Clock period in nanoseconds | `10` |

### Topology-Specific Notes

- **`direct`**: Requires exactly 2 routers (`num_routers=2`). Each router has 1
  network port connecting to the other.
- **`ring`**: Requires `num_routers >= 2`. Each router has 2 network ports
  (left and right neighbors in the ring).
- **`line`**: Requires `num_routers >= 2`. End routers have 1 network port;
  interior routers have 2.
- **`mesh`**: Requires `mesh_rows` and `mesh_cols`. The number of routers is
  derived as `mesh_rows * mesh_cols`. Corner routers have 2 network ports,
  edge routers have 3, interior routers have 4.

### Example (`configs/config.txt`)

```ini
# SimNoC Configuration File
# Lines starting with '#' are comments

num_routers=2
topology=direct
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
link_delay_cycles=1
router_delay_cycles=1
simulation_time_us=5000
clock_period_ns=10
```

### Example Mesh Configuration (`configs/config_mesh3x3.txt`)

```ini
# SimNoC Configuration - Mesh 3x3 (9 routers)
topology=mesh
mesh_rows=3
mesh_cols=3
traffic_model=uniform_random
num_packets_per_router=15
send_interval_cycles=2
buffer_size=4
simulation_time_us=20000
clock_period_ns=10

---

## Classes and Modules

### `Packet` (`include/packet.h`)

Represents a single data packet traveling through the NoC.

| Field | Type | Description |
|-------|------|-------------|
| `id` | int | Unique packet identifier |
| `src` | int | Source router ID |
| `dst` | int | Destination router ID |
| `creation_cycle` | long | Simulation time (ns) when the packet was generated |
| `hop_count` | int | Number of router hops already traversed |

### `Config` (`include/config.h`)

Holds all simulation parameters loaded from the configuration file.

Function `load_config(filename, cfg)` parses the key=value file and populates
a `Config` struct.

### `Router` (`include/router.h`)

SystemC module (`SC_MODULE`) representing a NoC router.

**Ports:**
- `clk` — clock input
- `in_ports` — vector of `sc_fifo_in<Packet>` (port 0 = local injection;
  ports 1..N = network links to neighbors)
- `out_ports` — vector of `sc_fifo_out<Packet>`

**Customizable Port Count:**
Each router has exactly 1 local injection port (port 0) plus a variable number
of network ports determined by the topology and the router's position:
- Corner routers in a mesh: 2 network ports
- Edge routers in a mesh: 3 network ports
- Interior routers in a mesh: 4 network ports
- Ring routers: 2 network ports
- Line end routers: 1 network port; interior: 2 network ports
- Direct routers: 1 network port each

**Behavior (on each positive clock edge):**
1. Non-blocking reads packets from all input ports.
2. If a packet's destination matches this router's ID, it is **received**
   and its latency is recorded.
3. Otherwise, the router consults its routing table (`next_hop_port`) and
   enqueues the packet for forwarding to the appropriate output port.
4. Attempts non-blocking writes from internal output queues to the output FIFOs.

**Statistics tracked:**
- `packets_received` — packets delivered to this router
- `packets_forwarded` — packets forwarded to other routers
- `packets_dropped` — packets dropped (no route or buffer full)
- `total_latency`, `min_latency`, `max_latency` — delivery latency measurements

### `TrafficGenerator` (`include/traffic_gen.h`)

SystemC module that injects packets into a router's local port (port 0).

**Behavior (on each positive clock edge):**
If packets remain to be sent and the send interval has elapsed, it generates
a packet with a destination chosen according to the traffic model and attempts
a non-blocking write to the injection FIFO.

---

## Supported Topologies

SimNoC supports four topologies, selected via the `topology` key. Each router
has a **customizable number of network ports** based on its position in the
topology.

### 1. `direct` — Direct 2-Router Link

Exactly 2 routers connected by two unidirectional links (one in each
direction).

```
   Router 0                    Router 1
  +-----------+              +-----------+
  |           |   link 0->1  |           |
  |   Port 0  |------------->|   Port 1  |
  | (inject)  |   FIFO       |           |
  |           |              |           |
  |   Port 1  |<-------------|   Port 0  |
  |           |   link 1->0  | (inject)  |
  +-----------+              +-----------+
```

- **Port 0**: Local injection from TrafficGenerator.
- **Port 1**: Network link to the other router.
- **Routing**: Router 0 → Router 1 via port 1; Router 1 → Router 0 via port 1.
- **Constraint**: `num_routers` must be exactly 2.
- **Network ports per router**: 1

### 2. `ring` — Bidirectional Ring

N routers arranged in a circle. Each router connects to its two neighbors.

```
        Router 0
      +-----------+
      |           |
   Port 1     Port 2
      |           |
  +---v---+   +---v---+
  | Router|   | Router|
  |   3   |   |   1   |
  +---^---+   +---^---+
      |           |
   Port 2     Port 1
      |           |
      +-----------+
        Router 2
```

- **Port 0**: Local injection.
- **Port 1**: Link toward lower-index neighbor (left / counter-clockwise).
- **Port 2**: Link toward higher-index neighbor (right / clockwise).
- **Routing**: Minimal-distance routing. Each router computes clockwise vs.
  counter-clockwise distance to each destination and chooses the shorter path.
- **Network ports per router**: 2 (all routers)

### 3. `line` — Linear Chain

N routers arranged in a line. End routers have only one neighbor.

```
   Router 0 --- Router 1 --- Router 2 --- ... --- Router N-1
  +---------+  +---------+  +---------+         +---------+
  |         |  |         |  |         |         |         |
  | Port 0  |  | Port 0  |  | Port 0  |         | Port 0  |
  |(inject) |  |(inject) |  |(inject) |         |(inject) |
  |         |  |         |  |         |         |         |
  +--|------+  +--|------+  +--|------+         +--|------+
     | Port 1     | Port 1     | Port 1            | Port 1
     | (left)     | (left)     | (left)            | (left)
     +--|------+  +--|------+  +--|------+         +--|------+
        | Port 2     | Port 2     | Port 2         | Port 2
        | (right)    | (right)    | (right)       (none)
        +----------->+----------->+----------------+
```

- **Port 0**: Local injection.
- **Port 1**: Link toward lower-index neighbor (left). Absent on Router 0.
- **Port 2**: Link toward higher-index neighbor (right). Absent on Router N-1.
- **Routing**: If destination index > source index, forward right (port 2);
  otherwise forward left (port 1).
- **Network ports per router**: 1 (end routers), 2 (interior routers)

### 4. `mesh` — 2D Mesh

N routers arranged in a 2D grid of `mesh_rows × mesh_cols`. Each router
connects to its North, East, South, and West neighbors (those that exist).

```
   Router(0,0) --- Router(0,1) --- Router(0,2)
       | N/S         | N/S         | N/S
   W/E |           W/E |           W/E | W/E
       v             v             v
   Router(1,0) --- Router(1,1) --- Router(1,2)
       | N/S         | N/S         | N/S
   W/E |           W/E |           W/E | W/E
       v             v             v
   Router(2,0) --- Router(2,1) --- Router(2,2)
```

- **Port 0**: Local injection.
- **Port 1**: North link (toward row-1). Absent on row 0.
- **Port 2**: East link (toward col+1). Absent on last column.
- **Port 3**: South link (toward row+1). Absent on last row.
- **Port 4**: West link (toward col-1). Absent on col 0.
- **Routing**: XY routing — first adjust column (X: East/West), then row
  (Y: North/South).
- **Network ports per router**: 2 (corners), 3 (edges), 4 (interior)

### Configuration Examples

**Mesh 3x3 (9 routers):**
```ini
topology=mesh
mesh_rows=3
mesh_cols=3
num_packets_per_router=15
```

**Mesh 4x4 (16 routers):**
```ini
topology=mesh
mesh_rows=4
mesh_cols=4
num_packets_per_router=10
```

**Mesh 16x16 (256 routers):**
```ini
topology=mesh
mesh_rows=16
mesh_cols=16
num_packets_per_router=5
```

**Mesh 4x4 with 4 Virtual Channels:**
```ini
topology=mesh
mesh_rows=4
mesh_cols=4
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
enable_virtual_channels=true
num_virtual_channels=4
simulation_time_us=30000
clock_period_ns=10
```

---

## Virtual Channels

SimNoC supports **virtual channels (VCs)** per physical output port. When enabled, each
physical port has multiple independent FIFO queues (one per VC), which helps avoid
head-of-line blocking and enables more advanced routing strategies.

### Configuration

| Key | Type | Description | Example |
|-----|------|-------------|---------|
| `enable_virtual_channels` | bool | Enable virtual channels: `true` or `false` | `false` |
| `num_virtual_channels` | int | Number of VCs per physical port (when enabled) | `4` |

### How It Works

- **Disabled (`enable_virtual_channels=false`)**: Each physical port has a single
  FIFO queue. This is the default behavior and matches the original SimNoC design.
- **Enabled (`enable_virtual_channels=true`)**: Each physical port has
  `num_virtual_channels` separate queues. Packets are distributed across VCs using
  a hash-based selection (`packet_id % num_vcs`). Output arbitration uses round-robin
  across VCs for fairness.

### Benefits

- **Reduces head-of-line blocking**: A packet blocked at the head of one VC does not
  block packets in other VCs on the same physical port.
- **Enables adaptive routing**: VCs are a prerequisite for many deadlock-free adaptive
  routing algorithms (e.g., turn-model based routing).
- **Improved throughput**: Under congestion, VCs can help utilize link bandwidth more
  effectively by allowing multiple flows to coexist on the same physical link.

### Example Usage

```bash
# Run mesh 4x4 with 4 virtual channels
./build/SimNoC ../configs/config_mesh4x4_vc.txt
```

---

## Routing Algorithms

SimNoC implements a **deterministic routing algorithm per topology**. Each router
maintains a routing table (`next_hop_port`) that maps every destination router ID
to a local output port index. The table is populated at network construction time
based on the chosen topology.

### Algorithm 1: Direct — Direct Link Routing

**Topology:** `direct` (exactly 2 routers)

This is the simplest routing algorithm. Each router has only 1 network port
(port 1) connected directly to the other router.

| Source | Destination | Output Port |
|--------|-------------|-------------|
| Router 0 | Router 1 | Port 1 |
| Router 1 | Router 0 | Port 1 |

**Properties:**
- **Deterministic**: Yes — only one possible path.
- **Deadlock-free**: Yes — no cyclic dependencies.
- **Minimal**: Yes — single hop between any pair.

### Algorithm 2: Ring — Minimal-Distance Ring Routing

**Topology:** `ring`

Each router computes two distances to every destination:

- **Clockwise distance**: `(dest - src + N) % N`
- **Counter-clockwise distance**: `(src - dest + N) % N`

The router chooses the direction with the smaller distance. On ties, clockwise
is preferred.

| Port | Direction | Neighbor |
|------|-----------|----------|
| Port 1 | Counter-clockwise (left) | Router `(src - 1 + N) % N` |
| Port 2 | Clockwise (right) | Router `(src + 1) % N` |

**Routing decision (pseudocode):**
```
if dist_clockwise <= dist_counter_clockwise:
    forward via Port 2 (clockwise)
else:
    forward via Port 1 (counter-clockwise)
```

**Properties:**
- **Deterministic**: Yes — shortest path is always chosen.
- **Deadlock-free**: Yes — minimal routing on a bidirectional ring.
- **Minimal**: Yes — always takes the shortest arc.

### Algorithm 3: Line — Linear Index-Based Routing

**Topology:** `line`

Routing is based purely on the numerical index of routers:

| Condition | Output Port | Direction |
|-----------|-------------|-----------|
| `dst > src` | Port 2 | Right (toward higher indices) |
| `dst < src` | Port 1 | Left (toward lower indices) |

**Properties:**
- **Deterministic**: Yes — direction depends only on source/destination indices.
- **Deadlock-free**: Yes — packets always move monotonically toward the destination.
- **Minimal**: Yes — no backtracking; each hop reduces `|dst - src|`.

### Algorithm 4: Mesh — XY Routing (Dimension-Order Routing)

**Topology:** `mesh`

XY routing is a **dimension-order routing** algorithm. Packets first traverse
the X dimension (column), then the Y dimension (row):

| Condition | Output Port | Direction |
|-----------|-------------|-----------|
| `dst_col > src_col` | Port 2 | East |
| `dst_col < src_col` | Port 4 | West |
| `dst_col == src_col` and `dst_row > src_row` | Port 3 | South |
| `dst_col == src_col` and `dst_row < src_row` | Port 1 | North |

**Port mapping per router:**
- Port 1: North (row - 1)
- Port 2: East (col + 1)
- Port 3: South (row + 1)
- Port 4: West (col - 1)

**Routing decision (pseudocode):**
```
if dst.col != src.col:
    if dst.col > src.col: forward East (Port 2)
    else:                 forward West (Port 4)
else:
    if dst.row > src.row: forward South (Port 3)
    else:                 forward North (Port 1)
```

**Properties:**
- **Deterministic**: Yes — the path is fully determined by source and destination coordinates.
- **Deadlock-free**: Yes — XY routing on a 2D mesh is proven deadlock-free because packets never traverse a channel in the reverse dimension order (X before Y, never Y before X).
- **Minimal**: Yes — each hop reduces the Manhattan distance to the destination.
- **Not adaptive**: The path is fixed regardless of network congestion.

---

### Comparison Table

| Topology | Algorithm | Deterministic | Adaptive | Minimal | Deadlock-Free |
|----------|-----------|---------------|----------|---------|---------------|
| `direct` | Direct | Yes | No | Yes | Yes |
| `ring` | Minimal-distance | Yes | No | Yes | Yes |
| `line` | Index-based | Yes | No | Yes | Yes |
| `mesh` | XY (Dimension-Order) | Yes | No | Yes | Yes |

### Notes

- All routing algorithms in SimNoC are **static** — routing tables are computed once at network initialization and do not change during simulation.
- Since all algorithms are minimal and deterministic, they are inherently **deadlock-free** for their respective topologies.
- Future work could add **adaptive routing** (e.g., west-first, north-last, or turn-model based routing for meshes) and **fault-tolerant routing** (bypassing failed links/routers).

---

## Router Types (Communication Type)

SimNoC supports three types of routers, selected via the `router_type` key. Each type determines whether the router has a wired network interface, a wireless interface, or both:

| Router Type | Wired Ports | Wireless Ports | Description |
|-------------|-------------|----------------|-------------|
| `wired_only` | Yes (based on topology) | No | Traditional wired-only router. Communicates exclusively via wired links (mesh, ring, line, direct). |
| `wireless_only` | No | Yes | Wireless-only router. Communicates exclusively via the shared wireless medium. No wired network ports. |
| `hybrid` | Yes (based on topology) | Yes | Hybrid router with both wired and wireless interfaces. Can route packets via wired links or wireless broadcast medium. |

### How It Works

- **`wired_only`**: The router has only wired output ports (1..N based on topology). Packets are forwarded exclusively through wired links. The wireless interface is disabled.
- **`wireless_only`**: The router has no wired network ports. All communication goes through the shared wireless medium (`wireless_air`). Packets are broadcast to all other wireless routers.
- **`hybrid`**: The router has both wired and wireless interfaces. It can route packets via wired links (using the topology's routing algorithm) or via wireless broadcast (for destinations beyond wired reach or for broadcast/multicast).

### Wireless Medium

All routers with wireless capability share a single broadcast medium (`wireless_air`). When a router transmits via wireless, the packet is placed in this shared FIFO and can be received by any other wireless-enabled router whose destination matches.

### Configuration Examples

**Wired Only (2 routers, direct topology):**
```ini
topology=direct
num_routers=2
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
router_type=wired_only
wireless_enabled=false
wireless_ports=0
simulation_time_us=5000
clock_period_ns=10
```

**Wireless Only (4 routers, ring topology):**
```ini
topology=ring
num_routers=4
traffic_model=uniform_random
num_packets_per_router=20
send_interval_cycles=3
buffer_size=4
router_type=wireless_only
wireless_enabled=true
wireless_ports=1
wireless_range=3.0
wireless_bandwidth=1.0
simulation_time_us=10000
clock_period_ns=10
```

**Hybrid (4x4 mesh with wireless):**
```ini
topology=mesh
mesh_rows=4
mesh_cols=4
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
router_type=hybrid
wireless_enabled=true
wireless_ports=1
wireless_range=3.0
wireless_bandwidth=1.0
simulation_time_us=30000
clock_period_ns=10
```


## Traffic Models

SimNoC supports the same traffic models as **Noxim**, the well-known NoC
simulator from the University of Catania. Each model determines how the
TrafficGenerator selects the destination for each packet it creates.

| Model | Description | Destination Selection |
|-------|-------------|----------------------|
| `uniform_random` | Uniform random traffic (default) | Uniformly random among all routers except self |
| `bit_reversal` | Bit-reversal permutation | Bit-reversed binary representation of source ID |
| `transpose1` | Transpose 1 | `(source + num_routers/2) % num_routers` |
| `transpose2` | Transpose 2 | Bit-transpose (swap adjacent bit pairs) |
| `shuffle` | Shuffle | `(source * 2) % (num_routers - 1)` |
| `butterfly` | Butterfly | `source XOR highest_bit(num_routers-1)` |
| `local` | Local traffic | Neighbor (source ± 1), wrapping around |
| `hotspot` | Hot spot | Sends to hotspot node with probability P; otherwise uniform |
| `table_based` | Table-based (reserved) | Falls back to uniform_random |
| `hardcoded` | Hardcoded (reserved) | Falls back to uniform_random |

### Hotspot Model Parameters

When using `traffic_model=hotspot`, you can configure:
- `hotspot_node`: ID of the hotspot router (default: `num_routers / 2`)
- `hotspot_probability`: Probability (0.0–1.0) of sending to the hotspot
  (default: `0.5`)

These can be set in the TrafficGenerator constructor call in `src/main.cpp`.

### Example: All Traffic Models

```ini
# Uniform random (default)
traffic_model=uniform_random

# Bit reversal
traffic_model=bit_reversal

# Transpose 1
traffic_model=transpose1

# Hot spot at router 5 with 30% probability
traffic_model=hotspot
```

---

## Output Report

At the end of each simulation, a report is written to a timestamped file in
the `Reports/` folder (e.g., `Reports/report_20261221_121503.txt`).

### Example Report

```
========================================
         FINAL NoC SIMULATION REPORT
========================================
Configuration used:
  - Routers:               16
  - Topology:              mesh
  - Traffic model:         uniform_random
  - Packets per router:    10
  - Send interval:         2 cycles
  - Buffer (FIFO size):    4
  - Clock period:          10 ns

Results:
  - Packets sent:          160
  - Packets received:      160
  - Packets forwarded:     465
  - Packets lost:          0
  - Packet loss percentage: 0.00 %
  - Average latency:       41.94 ns
  - Minimum latency:       20 ns
  - Maximum latency:       90 ns
========================================
```

### Report Metrics

| Metric | Meaning |
|--------|---------|
| Packets sent | Total packets injected by all traffic generators |
| Packets received | Total packets delivered to their destination routers |
| Packets forwarded | Total router-to-router forwarding operations |
| Packets lost | Sent − received (dropped due to missing route or full buffer) |
| Packet loss % | Percentage of sent packets that were never received |
| Average latency | Mean delivery time across all received packets (ns) |
| Minimum latency | Best (fastest) delivery time observed (ns) |
| Maximum latency | Worst (slowest) delivery time observed (ns) |

---

## Examples

### Example 1: Two routers, direct link

**Configuration (`configs/config.txt`):**
```ini
num_routers=2
topology=direct
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
simulation_time_us=5000
clock_period_ns=10
```

**Expected result:** All 20 packets delivered, 0% loss, latency ~20 ns.

```bash
./build/SimNoC ../configs/config.txt
```

### Example 2: Four routers, ring topology

**Configuration (`configs/config_ring4.txt`):**
```ini
num_routers=4
topology=ring
traffic_model=uniform_random
num_packets_per_router=20
send_interval_cycles=3
buffer_size=4
simulation_time_us=10000
clock_period_ns=10
```

**Expected result:** All 80 packets delivered, 0% loss, average latency
~23.62 ns.

```bash
./build/SimNoC ../configs/config_ring4.txt
```

### Example 3: Nine routers, 3x3 mesh

**Configuration (`configs/config_mesh3x3.txt`):**
```ini
topology=mesh
mesh_rows=3
mesh_cols=3
traffic_model=uniform_random
num_packets_per_router=15
send_interval_cycles=2
buffer_size=4
simulation_time_us=20000
clock_period_ns=10
```

**Expected result:** All 135 packets delivered, 0% loss, average latency
varies based on mesh size and routing.

```bash
./build/SimNoC ../configs/config_mesh3x3.txt
```

### Example 4: Sixteen routers, 4x4 mesh

**Configuration (`configs/config_mesh4x4.txt`):**
```ini
topology=mesh
mesh_rows=4
mesh_cols=4
traffic_model=uniform_random
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
simulation_time_us=30000
clock_period_ns=10
```

**Expected result:** All 160 packets delivered, 0% loss, average latency ~41.94 ns.

```bash
./build/SimNoC ../configs/config_mesh4x4.txt
```

---

## License

This project is provided for academic use. Feel free to modify and extend
for research and teaching purposes.
```