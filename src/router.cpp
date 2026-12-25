#include "router.h"
#include <iostream>
#include <climits>

Router::Router(sc_core::sc_module_name name,
               int id,
               int num_r,
               int num_p,
               int buf_sz,
               bool enable_vc,
               int num_vcs,
               std::string router_type,
               bool has_wireless,
               int wireless_ports,
               double wireless_range,
               double wireless_bandwidth,
               double clock_period_ns)
    : sc_module(name)
    , in_ports("in_ports", num_p)
    , out_ports("out_ports", num_p)
    , wireless_in("wireless_in")
    , wireless_out("wireless_out")
    , router_id(id)
    , num_routers(num_r)
    , num_ports(num_p)
    , buffer_size(buf_sz)
    , router_type(router_type)
    , has_wireless(has_wireless)
    , wireless_ports(wireless_ports)
    , wireless_range(wireless_range)
    , wireless_bandwidth(wireless_bandwidth)
    , clock_period_ns(clock_period_ns)
    , enable_vc(enable_vc)
    , num_vcs(enable_vc ? num_vcs : 1)
    , packets_received(0)
    , packets_forwarded(0)
    , packets_dropped(0)
    , total_latency(0)
    , min_latency(INT_MAX)
    , max_latency(0)
    , wireless_packets_sent(0)
    , wireless_packets_received(0)
    , wireless_packets_dropped(0)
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

bool Router::is_wireless_destination(int dest) const {
    if (!has_wireless) return false;
    if (dest < 0 || dest >= num_routers) return false;
    if (dest == router_id) return false;  // local, not wireless
    // Wireless can reach destinations within wireless_range (simple model)
    // In mesh topology, range is measured in hops; in other topologies,
    // any other router is considered within range if wireless_range >= 1.
    return wireless_range >= 1.0;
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
                double latency_ns = now_ns - creation_ns;

                // Add minimum per-hop delay (1 clock cycle) to avoid zero latency
                latency_ns += clock_period_ns;

                total_latency += latency_ns;
                if (latency_ns < min_latency) min_latency = latency_ns;
                if (latency_ns > max_latency) max_latency = latency_ns;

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
                } else if (out_port == num_ports && has_wireless) {
                    // Route via wireless
                    wireless_output_queue.push(pkt);
                    packets_forwarded++;
                    wireless_packets_sent++;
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

    // Read from wireless medium (broadcast/shared medium)
    if (has_wireless) {
        Packet wpkt;
        if (wireless_in.nb_read(wpkt)) {
            wpkt.hop_count++;

            if (wpkt.dst == router_id || wpkt.dst == -1) {
                // Packet addressed to this router or broadcast
                packets_received++;
                wireless_packets_received++;

                double now_ns = sc_core::sc_time_stamp().to_default_time_units();
                double creation_ns = wpkt.creation_cycle;
                double latency_ns = now_ns - creation_ns;

                // Add minimum per-hop delay (1 clock cycle) to avoid zero latency
                latency_ns += clock_period_ns;

                total_latency += latency_ns;
                if (latency_ns < min_latency) min_latency = latency_ns;
                if (latency_ns > max_latency) max_latency = latency_ns;

#ifdef ROUTER_DEBUG
                std::cout << "[" << sc_core::sc_time_stamp()
                          << "] Router " << router_id
                          << " RECEIVED (wireless) packet id=" << wpkt.id
                          << " from=" << wpkt.src
                          << " hops=" << wpkt.hop_count
                          << " latency_ns=" << latency_ns << std::endl;
#endif
            } else {
                // Not for this router: could re-forward via wired if hybrid
                if (router_type == "hybrid" && next_hop_port[wpkt.dst] >= 0) {
                    int out_port = next_hop_port[wpkt.dst];
                    if (out_port >= 0 && out_port < num_ports && out_port != 0) {
                        int vc = select_vc(out_port, wpkt);
                        output_queues[out_port][vc].push(wpkt);
                        packets_forwarded++;
                    } else {
                        wireless_packets_dropped++;
                    }
                } else {
                    wireless_packets_dropped++;
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // 2. Try to write to wired output ports from internal VC queues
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

    // ------------------------------------------------------------------
    // 3. Try to write to wireless medium (single write per cycle)
    // ------------------------------------------------------------------
    if (has_wireless && !wireless_output_queue.empty()) {
        Packet& wpkt = wireless_output_queue.front();
        if (wireless_out.nb_write(wpkt)) {
            wireless_output_queue.pop();
        } else {
            // Wireless medium busy/full
            if (static_cast<int>(wireless_output_queue.size()) > buffer_size * 2) {
                wireless_output_queue.pop();
                wireless_packets_dropped++;
                packets_dropped++;
#ifdef ROUTER_DEBUG
                std::cout << "[" << sc_core::sc_time_stamp()
                          << "] Router " << router_id
                          << " DROPPED wireless packet id=" << wpkt.id
                          << " (wireless medium full)" << std::endl;
#endif
            }
        }
    }
}