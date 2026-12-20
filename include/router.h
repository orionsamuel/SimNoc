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
 *  - Ports 1..N-1: network ports (connections to other routers)
 *
 * The router performs non-blocking reads on inputs, decides the next hop
 * based on the routing table, and forwards to outputs.
 */
SC_MODULE(Router) {
public:
    sc_core::sc_in<bool> clk;

    sc_core::sc_vector<sc_core::sc_fifo_in<Packet>>  in_ports;   ///< Input ports
    sc_core::sc_vector<sc_core::sc_fifo_out<Packet>> out_ports;  ///< Output ports

    int router_id;              ///< ID of this router
    int num_routers;            ///< Total number of routers in the network
    int num_ports;              ///< Number of ports of this router
    int buffer_size;            ///< Output buffer size

    // Local statistics
    long packets_received;      ///< Packets whose destination is this router
    long packets_forwarded;     ///< Packets forwarded to another router
    long packets_dropped;       ///< Packets dropped (buffer full)
    long total_latency;         ///< Sum of latency (cycles) of received packets
    int min_latency;            ///< Minimum latency observed
    int max_latency;            ///< Maximum latency observed

    // Output queues per port (to avoid blocking writes in the same cycle)
    std::vector<std::queue<Packet>> output_queues;

    // Routing table: next_hop_port[destination] = local output port
    std::vector<int> next_hop_port;

    Router(sc_core::sc_module_name name,
           int id,
           int num_r,
           int num_p,
           int buf_sz);

    ~Router();

    void process();

    /// Defines the output port to reach a given destination
    void set_route(int dest, int port);

    // Statistics getters
    long get_packets_received() const  { return packets_received; }
    long get_packets_forwarded() const { return packets_forwarded; }
    long get_packets_dropped() const   { return packets_dropped; }
    long get_total_latency() const     { return total_latency; }
    int get_min_latency() const { return min_latency; }
    int get_max_latency() const { return max_latency; }
};

#endif // ROUTER_H