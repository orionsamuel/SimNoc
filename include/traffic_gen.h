#ifndef TRAFFIC_GEN_H
#define TRAFFIC_GEN_H

#include <systemc>
#include <random>
#include <string>
#include "packet.h"

/**
 * @brief SystemC traffic generator module.
 *
 * Injects packets into a router's local port (port 0), following one of the
 * Noxim-compatible traffic models.
 *
 * Supported traffic models (Noxim-compatible):
 *   - uniform_random : destination chosen uniformly at random (excluding self)
 *   - bit_reversal   : destination = bit-reversal of source ID
 *   - transpose1     : destination = (source + num_routers/2) % num_routers
 *   - transpose2     : destination = bit-transpose of source ID
 *   - shuffle        : destination = (source * 2) % (num_routers - 1), adjusted
 *   - butterfly      : destination = source XOR (highest bit of num_routers-1)
 *   - local          : destination = neighbor (source +/- 1), wrapping
 *   - hotspot        : destination = hotspot node with given probability
 *   - table_based    : destination from a configurable table (reserved)
 *   - hardcoded      : fixed destination (reserved)
 */
SC_MODULE(TrafficGenerator) {
public:
    sc_core::sc_in<bool> clk;
    sc_core::sc_fifo_out<Packet> out;  ///< Connected to router's local injection port

    int source_id;                    ///< ID of the router it is attached to
    int num_routers;                  ///< Total number of routers in the network
    int total_packets_to_send;        ///< How many packets to generate in total
    int packets_sent;                 ///< How many have been sent successfully
    int send_interval_cycles;         ///< Minimum interval (cycles) between sends
    int cycle_counter;                ///< Cycle counter for interval control

    std::string traffic_model;        ///< Traffic model name
    int hotspot_node;                 ///< Hotspot node ID (for hotspot model)
    double hotspot_probability;       ///< Probability of sending to hotspot (0..1)

    std::mt19937 rng;                 ///< Random number generator

    TrafficGenerator(sc_core::sc_module_name name,
                     int src_id,
                     int num_r,
                     int total_pkts,
                     int interval,
                     const std::string& model,
                     int hotspot = -1,
                     double hotspot_prob = 0.0);

    void process();

    /// Computes destination based on the configured traffic model
    int compute_destination() const;

    int get_packets_sent() const { return packets_sent; }
};

#endif // TRAFFIC_GEN_H