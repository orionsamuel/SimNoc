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
9. [Traffic Models](#traffic-models)
10. [Output Report](#output-report)
11. [Examples](#examples)
12. [License](#license)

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

### Default (Release) build

```bash
cd /path/to/SimNoC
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

---

## Running the Simulator

Run the executable from the `build/` directory, passing a configuration file
relative to the project root:

```bash
# Default configuration (2 routers, direct topology)
./build/SimNoC ../configs/config.txt

# Ring topology with 4 routers
./build/SimNoC ../configs/config_ring4.txt

# Mesh 3x3 topology (9 routers)
./build/SimNoC ../configs/config_mesh3x3.txt

# Mesh 4x4 topology (16 routers)
./build/SimNoC ../configs/config_mesh4x4.txt

# Custom configuration
./build/SimNoC ../configs/my_config.txt
```

After the simulation finishes, a timestamped report is written to the
`Reports/` folder (e.g., `Reports/report_20261221_121503.txt`).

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

---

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