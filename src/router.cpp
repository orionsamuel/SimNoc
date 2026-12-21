#include "router.h"
#include <iostream>
#include <climits>

Router::Router(sc_core::sc_module_name name,
               int id,
               int num_r,
               int num_p,
               int buf_sz)
    : sc_module(name)
    , in_ports("in_ports", num_p)
    , out_ports("out_ports", num_p)
    , router_id(id)
    , num_routers(num_r)
    , num_ports(num_p)
    , buffer_size(buf_sz)
    , packets_received(0)
    , packets_forwarded(0)
    , packets_dropped(0)
    , total_latency(0)
    , min_latency(INT_MAX)
    , max_latency(0)
    , output_queues(num_p)
    , next_hop_port(num_r, -1)  // -1 = route not defined
{
    SC_METHOD(process);
    sensitive << clk.pos();
    dont_initialize();
}

Router::~Router() = default;

void Router::set_route(int dest, int port) {
    if (dest >= 0 && dest < num_routers) {
        next_hop_port[dest] = port;
    }
}

void Router::process() {
    // ------------------------------------------------------------------
    // 1. Non-blocking read from all input ports
    // ------------------------------------------------------------------
    for (int i = 0; i < num_ports; ++i) {
        Packet pkt;
        if (in_ports[i].nb_read(pkt)) {
            pkt.hop_count++;

            if (pkt.dst == router_id) {
                // ------------------------------------------------------
                // Packet reached its final destination
                // ------------------------------------------------------
                packets_received++;

                // Calculate latency in nanoseconds based on simulation time
                double now_ns = sc_core::sc_time_stamp().to_default_time_units();
                double creation_ns = pkt.creation_cycle;  // stored as normalized time
                long latency_ns = static_cast<long>(now_ns - creation_ns);

                total_latency += latency_ns;
                if (latency_ns < min_latency) min_latency = static_cast<int>(latency_ns);
                if (latency_ns > max_latency) max_latency = static_cast<int>(latency_ns);

#ifdef ROUTER_DEBUG
                std::cout << "[" << sc_core::sc_time_stamp()
                          << "] Router " << router_id
                          << " RECEIVED packet id=" << pkt.id
                          << " from=" << pkt.src
                          << " hops=" << pkt.hop_count
                          << " latency_ns=" << latency_ns << std::endl;
#endif
            } else {
                // ------------------------------------------------------
                // Packet needs to be forwarded to another router
                // ------------------------------------------------------
                int out_port = next_hop_port[pkt.dst];

                if (out_port >= 0 && out_port < num_ports && out_port != 0) {
                    // Place in the corresponding output queue
                    output_queues[out_port].push(pkt);
                    packets_forwarded++;
                } else {
                    // No route defined or invalid port -> drop
                    packets_dropped++;
#ifdef ROUTER_DEBUG
                    std::cout << "[" << sc_core::sc_time_stamp()
                              << "] Router " << router_id
                              << " DROPPED packet id=" << pkt.id
                              << " (no route to " << pkt.dst << ")" << std::endl;
#endif
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // 2. Try to write to output ports from internal queues
    // ------------------------------------------------------------------
    for (int i = 0; i < num_ports; ++i) {
        if (output_queues[i].empty()) continue;

        Packet& pkt = output_queues[i].front();

        // nb_write returns false if the FIFO is full
        if (out_ports[i].nb_write(pkt)) {
            output_queues[i].pop();
        } else {
            // Output FIFO full. If internal queue grows too much, drop.
            if (static_cast<int>(output_queues[i].size()) > buffer_size * 2) {
                output_queues[i].pop();
                packets_dropped++;
#ifdef ROUTER_DEBUG
                std::cout << "[" << sc_core::sc_time_stamp()
                          << "] Router " << router_id
                          << " DROPPED packet id=" << pkt.id
                          << " (output buffer full on port " << i << ")" << std::endl;
#endif
            }
        }
    }
}