#ifndef TRAFFIC_GEN_H
#define TRAFFIC_GEN_H

#include <systemc>
#include <random>
#include "packet.h"

/**
 * @brief SystemC traffic generator module.
 *
 * Injects packets into the associated router, following the configured
 * traffic model (currently: uniform random destination).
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

    std::mt19937 rng;                 ///< Random number generator

    TrafficGenerator(sc_core::sc_module_name name,
                     int src_id,
                     int num_r,
                     int total_pkts,
                     int interval);

    void process();

    int get_packets_sent() const { return packets_sent; }
};

#endif // TRAFFIC_GEN_H