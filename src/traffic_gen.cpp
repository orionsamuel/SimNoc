#include "traffic_gen.h"
#include <iostream>

TrafficGenerator::TrafficGenerator(sc_core::sc_module_name name,
                                   int src_id,
                                   int num_r,
                                   int total_pkts,
                                   int interval)
    : sc_module(name)
    , out("out")
    , source_id(src_id)
    , num_routers(num_r)
    , total_packets_to_send(total_pkts)
    , packets_sent(0)
    , send_interval_cycles(interval > 0 ? interval : 1)
    , cycle_counter(0)
    , rng(12345 + src_id)  // different seed per router
{
    SC_METHOD(process);
    sensitive << clk.pos();
    dont_initialize();
}

void TrafficGenerator::process() {
    if (packets_sent >= total_packets_to_send) return;

    cycle_counter++;

    // Send only every 'send_interval_cycles' cycles
    if (cycle_counter < send_interval_cycles) return;
    cycle_counter = 0;

    // Traffic model: uniform random destination (different from source)
    if (num_routers <= 1) return;

    int dst;
    std::uniform_int_distribution<int> dist(0, num_routers - 2);
    dst = dist(rng);
    if (dst >= source_id) dst++;  // skip own origin

    static int next_packet_id = 0;
    int pkt_id = source_id * 100000 + next_packet_id++;

    // Store creation time as current simulation time (in ns),
    // so the router can compute latency later.
    long creation_cycle = static_cast<long>(sc_core::sc_time_stamp().to_default_time_units());

    Packet pkt(pkt_id, source_id, dst, creation_cycle);

    if (out.nb_write(pkt)) {
        packets_sent++;
#ifdef TRAFFIC_DEBUG
        std::cout << "[" << sc_core::sc_time_stamp()
                  << "] TrafficGen " << source_id
                  << " SENT packet id=" << pkt.id
                  << " to=" << pkt.dst << std::endl;
#endif
    }
    // If nb_write fails (FIFO full), we retry next cycle without incrementing
    // the counter (the packet is not lost, just delayed).
}