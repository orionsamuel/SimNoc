# SimNoC - Network-on-Chip Simulator

A lightweight, configurable **Network-on-Chip (NoC)** simulator written in **SystemC**
(IEEE 1666). Designed for academic research and teaching, SimNoC models
packet-level communication between routers with cycle-accurate clock support,
multiple topologies, configurable traffic patterns, and automatic report
generation.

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
traffic generator, and network ports connected to neighboring routers.
Packets traverse the network hop-by-hop, and the simulator collects
statistics such as latency, packet loss, and throughput.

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
│   └── config_ring4.txt      # Example: 4 routers, ring topology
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

If you prefer to run CMake manually:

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

# Custom configuration
./build/SimNoC ../configs/my_config.txt
```

After the simulation finishes, a timestamped report is written to the
`Reports/` folder (e.g., `Reports/report_20261220_093845.txt`).

---

## Configuration File

The simulator is driven entirely by a plain-text configuration file using
`key = value` syntax. Lines starting with `#` are comments.

### Configuration Parameters

| Key | Type | Description | Example |
|-----|------|-------------|---------|
| `num_routers` | int | Total number of routers in the network | `4` |
| `topology` | string | Network topology: `direct`, `ring`, or `line` | `ring` |
| `traffic_model` | string | Traffic pattern model (currently: `uniform`) | `uniform` |
| `num_packets_per_router` | int | How many packets each router generates | `20` |
| `send_interval_cycles` | int | Minimum clock cycles between packet injections | `3` |
| `buffer_size` | int | FIFO depth for links and router output queues | `4` |
| `link_delay_cycles` | int | Link delay in cycles (reserved for future use) | `1` |
| `router_delay_cycles` | int | Router delay in cycles (reserved for future use) | `1` |
| `simulation_time_us` | float | Total simulation time in microseconds | `10000` |
| `clock_period_ns` | float | Clock period in nanoseconds | `10` |

### Example (`configs/config.txt`)

```ini
# SimNoC Configuration File
# Lines starting with '#' are comments

num_routers=2
topology=direct
traffic_model=uniform
num_packets_per_router=10
send_interval_cycles=2
buffer_size=4
link_delay_cycles=1
router_delay_cycles=1
simulation_time_us=5000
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
  ports 1..N-1 = network links to neighbors)
- `out_ports` — vector of `sc_fifo_out<Packet>`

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
a packet with a destination chosen according to the traffic model (uniform
random, excluding the source itself) and attempts a non-blocking write to the
injection FIFO.

---

## Supported Topologies

SimNoC supports three topologies, selected via the `topology` key.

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

---

## Traffic Models

### `uniform` — Uniform Random Traffic (default)

Each router generates packets with destinations chosen uniformly at random
from all other routers (a router never sends to itself).

- **Source**: Fixed (the router the generator is attached to).
- **Destination**: Uniform random in `[0, num_routers-1] \ {source}`.
- **Inter-arrival**: Controlled by `send_interval_cycles`.

### Planned Extensions

Future versions may include:
- `bit_reversal` — bit-reversal permutation traffic
- `transpose` — matrix transpose traffic
- `hot_spot` — one router receives a disproportionate share of traffic
- `tornado` — structured diagonal traffic pattern

---

## Output Report

At the end of each simulation, a report is written to a timestamped file in
the `Reports/` folder (e.g., `Reports/report_20261220_093845.txt`).

### Example Report

```
========================================
         FINAL NoC SIMULATION REPORT
========================================
Configuration used:
  - Routers:               4
  - Topology:              ring
  - Traffic model:         uniform
  - Packets per router:    20
  - Send interval:         3 cycles
  - Buffer (FIFO size):    4
  - Clock period:          10 ns

Results:
  - Packets sent:          80
  - Packets received:      80
  - Packets forwarded:     109
  - Packets lost:          0
  - Packet loss percentage: 0.00 %
  - Average latency:       23.62 ns
  - Minimum latency:       20 ns
  - Maximum latency:       30 ns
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
traffic_model=uniform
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
traffic_model=uniform
num_packets_per_router=20
send_interval_cycles=3
buffer_size=4
simulation_time_us=10000
clock_period_ns=10
```

**Expected result:** All 80 packets delivered, 0% loss, average latency
~23.62 ns (varies with random seed).

```bash
./build/SimNoC ../configs/config_ring4.txt
```

---

## License

This project is provided for academic use. Feel free to modify and extend
for research and teaching purposes.
```