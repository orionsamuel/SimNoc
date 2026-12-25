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
 *  - Ports 1..num_ports-1: network (wired) ports (connections to neighbor routers)
 *  - Optional wireless ports (for hybrid or wireless_only routers)
 *
 * Router types:
 *  - wired_only   : only wired network ports, no wireless interface
 *  - wireless_only: only wireless interface, no wired network ports
 *  - hybrid       : both wired and wireless interfaces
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

    sc_core::sc_vector<sc_core::sc_fifo_in<Packet>>  in_ports;   ///< Input ports (0=local, 1..N=wired network)
    sc_core::sc_vector<sc_core::sc_fifo_out<Packet>> out_ports;  ///< Output ports (wired network)

    // Wireless interface (only for wireless_only or hybrid routers)
    sc_core::sc_fifo_in<Packet>  wireless_in;   ///< Receive from wireless medium
    sc_core::sc_fifo_out<Packet> wireless_out;  ///< Transmit to wireless medium

    int router_id;              ///< ID of this router
    int num_routers;            ///< Total number of routers in the network
    int num_ports;              ///< Total wired ports (1 local + N wired network)
    int buffer_size;            ///< Output buffer size (per VC)

    // Router type configuration
    std::string router_type;    ///< wired_only, wireless_only, or hybrid
    bool has_wireless;          ///< Whether this router has wireless interface
    int wireless_ports;         ///< Number of wireless ports
    double wireless_range;      ///< Wireless communication range
    double wireless_bandwidth;  ///< Wireless bandwidth factor
    double clock_period_ns;     ///< Clock period in nanoseconds (for latency calculation)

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

    // Wireless-specific statistics
    long wireless_packets_sent;     ///< Packets sent via wireless
    long wireless_packets_received; ///< Packets received via wireless
    long wireless_packets_dropped;  ///< Packets dropped on wireless interface

    // Output queues: [port][vc] -> queue of packets
    // When enable_vc is false, num_vcs = 1 and this behaves as a single queue per port.
    std::vector<std::vector<std::queue<Packet>>> output_queues;

    // Wireless output queue (packets waiting to be transmitted via wireless)
    std::queue<Packet> wireless_output_queue;

    // Round-robin VC selector per port (for fair VC arbitration)
    std::vector<int> vc_rr_pointer;

    // Routing table: next_hop_port[destination] = local output port index
    // For wireless destinations, port == num_ports (wireless port index)
    std::vector<int> next_hop_port;

    Router(sc_core::sc_module_name name,
           int id,
           int num_r,
           int num_p,
           int buf_sz,
           bool enable_vc = false,
           int num_vcs = 1,
           std::string router_type = "hybrid",
           bool has_wireless = true,
           int wireless_ports = 1,
           double wireless_range = 3.0,
           double wireless_bandwidth = 1.0,
           double clock_period_ns = 10.0);

    ~Router();

    void process();

    /// Defines the output port to reach a given destination
    void set_route(int dest, int port);

    /// Select a virtual channel for a packet on a given output port
    int select_vc(int out_port, const Packet& pkt);

    /// Check if a destination is reachable via wireless
    bool is_wireless_destination(int dest) const;

    // Statistics getters
    long get_packets_received() const  { return packets_received; }
    long get_packets_forwarded() const { return packets_forwarded; }
    long get_packets_dropped() const   { return packets_dropped; }
    long get_total_latency() const     { return total_latency; }
    int get_min_latency() const { return min_latency; }
    int get_max_latency() const { return max_latency; }
    long get_wireless_packets_sent() const     { return wireless_packets_sent; }
    long get_wireless_packets_received() const { return wireless_packets_received; }
    long get_wireless_packets_dropped() const  { return wireless_packets_dropped; }
};

#endif // ROUTER_H