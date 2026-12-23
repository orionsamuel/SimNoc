#include "router.h"
#include <iostream>
#include <climits>

Router::Router(sc_core::sc_module_name name,
               int id,
               int num_r,
               int num_p,
               int buf_sz,
               bool enable_vc,
               int num_vcs)
    : sc_module(name)
    , in_ports("in_ports", num_p)
    , out_ports("out_ports", num_p)
    , router_id(id)
    , num_routers(num_r)
    , num_ports(num_p)
    , buffer_size(buf_sz)
    , enable_vc(enable_vc)
    , num_vcs(enable_vc ? num_vcs : 1)
    , packets_received(0)
    , packets_forwarded(0)
    , packets_dropped(0)
    , total_latency(0)
    , min_latency(INT_MAX)
    , max_latency(0)
    , output_queues(num_p, std::vector<std::queue<Packet>>(num_vcs > 0 ? num_vcs : 1))
    , vc_rr_pointer(num_p, 0)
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

int Router::select_vc(int out_port, const Packet& pkt) {
    // When VCs are disabled, always use VC 0.
    if (!enable_vc || num_vcs <= 1) {
        return 0;
    }

    // Simple VC selection: hash-based on packet id for distribution,
    // but bounded by num_vcs. This spreads packets across VCs to avoid
    // head-of-line blocking on a single VC.
    int vc = pkt.id % num_vcs;
    return vc;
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
                    // Select a virtual channel and place the packet there
                    int vc = select_vc(out_port, pkt);
                    output_queues[out_port][vc].push(pkt);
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
    // 2. Try to write to output ports from internal VC queues
    // ------------------------------------------------------------------
    for (int i = 0; i < num_ports; ++i) {
        bool wrote_any = false;

        // Round-robin across VCs for fairness
        int start_vc = vc_rr_pointer[i];
        for (int vc_offset = 0; vc_offset < num_vcs; ++vc_offset) {
            int vc = (start_vc + vc_offset) % num_vcs;

            if (output_queues[i][vc].empty()) continue;

            Packet& pkt = output_queues[i][vc].front();

            // nb_write returns false if the FIFO is full
            if (out_ports[i].nb_write(pkt)) {
                output_queues[i][vc].pop();
                vc_rr_pointer[i] = (vc + 1) % num_vcs;
                wrote_any = true;
                break;  // Only one write per port per cycle
            }
        }

        // If we couldn't write from any VC, check for potential drops
        if (!wrote_any) {
            // Check if any VC queue is growing too much (potential drop)
            for (int vc = 0; vc < num_vcs; ++vc) {
                if (!output_queues[i][vc].empty() &&
                    static_cast<int>(output_queues[i][vc].size()) > buffer_size * 2) {
                    int dropped_id = output_queues[i][vc].front().id;
                    output_queues[i][vc].pop();
                    packets_dropped++;
#ifdef ROUTER_DEBUG
                    std::cout << "[" << sc_core::sc_time_stamp()
                              << "] Router " << router_id
                              << " DROPPED packet id=" << dropped_id
                              << " (VC buffer full on port " << i << ", VC " << vc << ")"
                              << std::endl;
#endif
                }
            }
        }
    }
}