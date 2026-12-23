#ifndef ROUTER_H
#define ROUTER_H

#include <systemc>
#include <vector>
#include <queue>
#include "packet.h"

/**
 * @brief SystemC module representing a NoC router.
 *
 * Each router has:
 *  - Port 0: local injection (from TrafficGenerator)
 *  - Ports 1..num_ports-1: network ports (connections to neighbor routers)
 *
 * The number of network ports is customizable per router based on the
 * topology (e.g., 2 neighbors in a line, 4 in a mesh interior, etc.).
 *
 * When virtual channels are enabled, each physical output port has
 * `num_virtual_channels` separate FIFO queues (one per VC). This helps
 * avoid head-of-line blocking and enables deadlock-free adaptive routing
 * in more advanced configurations.
 *
 * The router performs non-blocking reads on inputs, decides the next hop
 * based on the routing table, selects a virtual channel, and forwards to
 * outputs.
 */
SC_MODULE(Router) {
public:
    sc_core::sc_in<bool> clk;

    sc_core::sc_vector<sc_core::sc_fifo_in<Packet>>  in_ports;   ///< Input ports (0=local, 1..N=network)
    sc_core::sc_vector<sc_core::sc_fifo_out<Packet>> out_ports;  ///< Output ports

    int router_id;              ///< ID of this router
    int num_routers;            ///< Total number of routers in the network
    int num_ports;              ///< Total ports (1 local + N network)
    int buffer_size;            ///< Output buffer size (per VC)

    // Virtual Channel settings
    bool enable_vc;             ///< Whether virtual channels are enabled
    int num_vcs;                ///< Number of virtual channels per physical port

    // Local statistics
    long packets_received;      ///< Packets whose destination is this router
    long packets_forwarded;     ///< Packets forwarded to other routers
    long packets_dropped;       ///< Packets dropped (no route or buffer full)
    long total_latency;         ///< Sum of latency (ns) of received packets
    int min_latency;            ///< Minimum latency observed (ns)
    int max_latency;            ///< Maximum latency observed (ns)

    // Output queues: [port][vc] -> queue of packets
    // When enable_vc is false, num_vcs = 1 and this behaves as a single queue per port.
    std::vector<std::vector<std::queue<Packet>>> output_queues;

    // Round-robin VC selector per port (for fair VC arbitration)
    std::vector<int> vc_rr_pointer;

    // Routing table: next_hop_port[destination] = local output port index
    std::vector<int> next_hop_port;

    Router(sc_core::sc_module_name name,
           int id,
           int num_r,
           int num_p,
           int buf_sz,
           bool enable_vc = false,
           int num_vcs = 1);

    ~Router();

    void process();

    /// Defines the output port to reach a given destination
    void set_route(int dest, int port);

    /// Select a virtual channel for a packet on a given output port
    int select_vc(int out_port, const Packet& pkt);

    // Statistics getters
    long get_packets_received() const  { return packets_received; }
    long get_packets_forwarded() const { return packets_forwarded; }
    long get_packets_dropped() const   { return packets_dropped; }
    long get_total_latency() const     { return total_latency; }
    int get_min_latency() const { return min_latency; }
    int get_max_latency() const { return max_latency; }
};

#endif // ROUTER_H