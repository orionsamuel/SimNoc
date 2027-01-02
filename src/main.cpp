#include <systemc>
#include <vector>
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <climits>
#include <fstream>
#include <filesystem>
#include <unordered_map>

#include "config.h"
#include "router.h"
#include "traffic_gen.h"

using namespace sc_core;
namespace fs = std::filesystem;

// ----------------------------------------------------------------------
// Writes the final simulation report to a file in the Reports/ folder
// ----------------------------------------------------------------------
static void write_report(const Config& cfg,
                         const std::vector<std::unique_ptr<Router>>& routers,
                         const std::vector<std::unique_ptr<TrafficGenerator>>& gens,
                         const fs::path& reports_dir) {
    fs::create_directories(reports_dir);

    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::ostringstream fname;
    fname << reports_dir.string() << "/report_"
          << std::put_time(std::localtime(&time_t_now), "%Y%m%d_%H%M%S")
          << ".txt";

    std::ofstream out(fname.str());
    if (!out.is_open()) {
        std::cerr << "[ERROR] Could not create report file: " << fname.str() << std::endl;
        return;
    }

    long total_sent = 0;
    long total_received = 0;
    long total_forwarded = 0;
    long total_dropped = 0;
    long total_latency = 0;
    int min_latency = INT_MAX;
    int max_latency = 0;
    long total_wireless_sent = 0;
    long total_wireless_received = 0;
    long total_wireless_dropped = 0;

    for (size_t i = 0; i < routers.size(); ++i) {
        total_received += routers[i]->get_packets_received();
        total_forwarded += routers[i]->get_packets_forwarded();
        total_dropped += routers[i]->get_packets_dropped();
        total_latency += routers[i]->get_total_latency();
        total_wireless_sent += routers[i]->get_wireless_packets_sent();
        total_wireless_received += routers[i]->get_wireless_packets_received();
        total_wireless_dropped += routers[i]->get_wireless_packets_dropped();

        int mn = routers[i]->get_min_latency();
        int mx = routers[i]->get_max_latency();
        if (mn < min_latency && mn != INT_MAX) min_latency = mn;
        if (mx > max_latency) max_latency = mx;
    }

    for (size_t i = 0; i < gens.size(); ++i) {
        total_sent += gens[i]->get_packets_sent();
    }

    long lost = total_sent - total_received;
    double loss_pct = (total_sent > 0) ? (static_cast<double>(lost) / total_sent) * 100.0 : 0.0;
    double avg_latency = (total_received > 0)
                             ? static_cast<double>(total_latency) / total_received
                             : 0.0;

    out << "========================================\n";
    out << "         FINAL NoC SIMULATION REPORT    \n";
    out << "========================================\n";
    out << "Configuration used:\n";
    out << "  - Routers:               " << cfg.num_routers << "\n";
    out << "  - Topology:              " << cfg.topology << "\n";
    out << "  - Traffic model:         " << cfg.traffic_model << "\n";
    out << "  - Packets per router:    " << cfg.num_packets_per_router << "\n";
    out << "  - Send interval:         " << cfg.send_interval_cycles << " cycles\n";
    out << "  - Buffer (FIFO size):    " << cfg.buffer_size << "\n";
    out << "  - Virtual channels:      " << (cfg.enable_virtual_channels ? "enabled (" + std::to_string(cfg.num_virtual_channels) + " VCs)" : "disabled") << "\n";
    out << "  - Router type:           " << cfg.router_type << "\n";
    out << "  - Wireless enabled:      " << (cfg.wireless_enabled ? "yes" : "no") << "\n";
    if (cfg.wireless_enabled) {
        out << "  - Wireless ports:        " << cfg.wireless_ports << "\n";
        out << "  - Wireless range:        " << cfg.wireless_range << "\n";
        out << "  - Wireless bandwidth:    " << cfg.wireless_bandwidth << "\n";
    }
    out << "  - Clock period:          " << cfg.clock_period_ns << " ns\n";
    out << "\n";
    out << "Results:\n";
    out << "  - Packets sent:          " << total_sent << "\n";
    out << "  - Packets received:      " << total_received << "\n";
    out << "  - Packets forwarded:     " << total_forwarded << "\n";
    out << "  - Packets lost:          " << lost << "\n";
    out << "  - Packet loss percentage: " << std::fixed << std::setprecision(2)
              << loss_pct << " %\n";
    out << "  - Average latency:       " << std::fixed << std::setprecision(2)
              << avg_latency << " ns\n";
    if (min_latency != INT_MAX) {
        out << "  - Minimum latency:       " << std::fixed << std::setprecision(2)
              << min_latency << " ns\n";
    }
    out << "  - Maximum latency:       " << std::fixed << std::setprecision(2)
              << max_latency << " ns\n";
    if (cfg.wireless_enabled) {
        out << "\n";
        out << "Wireless Statistics:\n";
        out << "  - Packets sent via wireless:     " << total_wireless_sent << "\n";
        out << "  - Packets received via wireless: " << total_wireless_received << "\n";
        out << "  - Packets dropped on wireless:   " << total_wireless_dropped << "\n";
    }
    out << "========================================\n";

    out.close();
    std::cout << "[INFO] Report written to: " << fname.str() << std::endl;
}

// ----------------------------------------------------------------------
// sc_main
// ----------------------------------------------------------------------
int sc_main(int argc, char* argv[]) {
    sc_core::sc_set_default_time_unit(1, sc_core::SC_NS);

    std::string config_file = "configs/config.txt";
    if (argc > 1) {
        config_file = argv[1];
    }

    Config cfg;
    if (!load_config(config_file, cfg)) {
        std::cerr << "Failed to load configuration. Exiting." << std::endl;
        return 1;
    }

    sc_clock clk("clk", cfg.clock_period_ns, SC_NS);

    std::cout << "Starting SimNoC simulation..." << std::endl;
    std::cout << "  Routers: " << cfg.num_routers
              << " | Topology: " << cfg.topology
              << " | Packets/router: " << cfg.num_packets_per_router << std::endl;

    // ------------------------------------------------------------------
    // Create routers with custom port counts based on topology
    // ------------------------------------------------------------------
    std::vector<std::unique_ptr<Router>> routers;
    routers.reserve(cfg.num_routers);

    auto network_ports_for = [&](int id) -> int {
        if (cfg.topology == "direct") return 1;
        if (cfg.topology == "ring") return 2;
        if (cfg.topology == "line") {
            if (id == 0 || id == cfg.num_routers - 1) return 1;
            return 2;
        }
        if (cfg.topology == "mesh") {
            int row = id / cfg.mesh_cols;
            int col = id % cfg.mesh_cols;
            int np = 0;
            if (row > 0) np++;
            if (col < cfg.mesh_cols - 1) np++;
            if (row < cfg.mesh_rows - 1) np++;
            if (col > 0) np++;
            return np;
        }
        return 1;
    };

    for (int i = 0; i < cfg.num_routers; ++i) {
        int net_ports = network_ports_for(i);
        int total_ports = 1 + net_ports;

        bool has_wireless = cfg.wireless_enabled;
        int wports = cfg.wireless_ports;

        if (cfg.router_type == "wired_only") {
            has_wireless = false;
            wports = 0;
        }

        auto r = std::unique_ptr<Router>(new Router(("router_" + std::to_string(i)).c_str(),
                                                    i, cfg.num_routers, total_ports, cfg.buffer_size,
                                                    cfg.enable_virtual_channels, cfg.num_virtual_channels,
                                                    cfg.router_type,
                                                    has_wireless,
                                                    wports,
                                                    cfg.wireless_range,
                                                    cfg.wireless_bandwidth,
                                                    cfg.clock_period_ns));
        r->clk(clk);
        routers.push_back(std::move(r));
    }

    // ------------------------------------------------------------------
    // Create individual wireless TX FIFOs (one per router with wireless)
    // SystemC sc_fifo allows only ONE writer per FIFO
    // ------------------------------------------------------------------
    std::vector<std::unique_ptr<sc_fifo<Packet>>> wireless_tx_fifos;
    wireless_tx_fifos.reserve(cfg.num_routers);

    for (int i = 0; i < cfg.num_routers; ++i) {
        if (routers[i]->has_wireless) {
            wireless_tx_fifos.push_back(std::make_unique<sc_fifo<Packet>>(
                ("wireless_tx_" + std::to_string(i)).c_str(), cfg.buffer_size * 4));
            routers[i]->wireless_out(*wireless_tx_fifos.back());
        } else {
            wireless_tx_fifos.push_back(nullptr);
        }
    }

    // Connect wireless_in to TX FIFOs (simplified self-broadcast model)
    for (int i = 0; i < cfg.num_routers; ++i) {
        if (routers[i]->has_wireless && wireless_tx_fifos[i] != nullptr) {
            routers[i]->wireless_in(*wireless_tx_fifos[i]);
        }
    }

    // Configure wireless routes
    for (int i = 0; i < cfg.num_routers; ++i) {
        if (routers[i]->has_wireless) {
            for (int d = 0; d < cfg.num_routers; ++d) {
                if (d == i) continue;
                if (routers[i]->is_wireless_destination(d)) {
                    // If use_wireless_routing is true, override any wired route
                    // Otherwise, only set wireless route if no wired route exists
                    if (cfg.use_wireless_routing || routers[i]->next_hop_port[d] == -1) {
                        routers[i]->set_route(d, cfg.num_routers);
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // Configure routing tables and connect physical links (FIFOs)
    // ------------------------------------------------------------------
    static std::vector<std::unique_ptr<sc_fifo<Packet>>> all_links;

    if (cfg.topology == "direct") {
        routers[0]->set_route(1, 1);
        routers[1]->set_route(0, 1);

        all_links.push_back(std::make_unique<sc_fifo<Packet>>("link_0_1", cfg.buffer_size));
        all_links.push_back(std::make_unique<sc_fifo<Packet>>("link_1_0", cfg.buffer_size));

        routers[0]->out_ports[1](*all_links[0]);
        routers[1]->in_ports[1](*all_links[0]);
        routers[1]->out_ports[1](*all_links[1]);
        routers[0]->in_ports[1](*all_links[1]);

    } else if (cfg.topology == "ring") {
        int N = cfg.num_routers;
        all_links.reserve(N * 2);

        for (int i = 0; i < N; ++i) {
            int right = (i + 1) % N;
            int left  = (i - 1 + N) % N;

            for (int d = 0; d < N; ++d) {
                if (d == i) continue;
                int dist_right = (d - i + N) % N;
                int dist_left  = (i - d + N) % N;
                routers[i]->set_route(d, (dist_right <= dist_left) ? 2 : 1);
            }

            auto link_r = std::make_unique<sc_fifo<Packet>>(
                ("ring_link_" + std::to_string(i) + "_to_" + std::to_string(right)).c_str(),
                cfg.buffer_size);
            routers[i]->out_ports[2](*link_r);
            routers[right]->in_ports[1](*link_r);
            all_links.push_back(std::move(link_r));

            auto link_l = std::make_unique<sc_fifo<Packet>>(
                ("ring_link_" + std::to_string(i) + "_to_" + std::to_string(left)).c_str(),
                cfg.buffer_size);
            routers[i]->out_ports[1](*link_l);
            routers[left]->in_ports[2](*link_l);
            all_links.push_back(std::move(link_l));
        }

    } else if (cfg.topology == "line") {
        int N = cfg.num_routers;

        for (int i = 0; i < N; ++i) {
            for (int d = 0; d < N; ++d) {
                if (d == i) continue;
                routers[i]->set_route(d, (d > i) ? 2 : 1);
            }
        }

        for (int i = 0; i < N - 1; ++i) {
            int j = i + 1;

            auto link_ij = std::make_unique<sc_fifo<Packet>>(
                ("link_line_" + std::to_string(i) + "_to_" + std::to_string(j)).c_str(),
                cfg.buffer_size);
            routers[i]->out_ports[2](*link_ij);
            routers[j]->in_ports[1](*link_ij);
            all_links.push_back(std::move(link_ij));

            auto link_ji = std::make_unique<sc_fifo<Packet>>(
                ("link_line_" + std::to_string(j) + "_to_" + std::to_string(i)).c_str(),
                cfg.buffer_size);
            routers[j]->out_ports[1](*link_ji);
            routers[i]->in_ports[2](*link_ji);
            all_links.push_back(std::move(link_ji));
        }

    } else if (cfg.topology == "mesh") {
        int R = cfg.mesh_rows;
        int C = cfg.mesh_cols;
        int N = R * C;

        auto get_port_for_dir = [&](int id, const std::string& dir) -> int {
            int row = id / C;
            int col = id % C;
            int port = 1;
            if (dir == "North") return (row > 0) ? port : -1;
            if (row > 0) port++;
            if (dir == "East") return (col < C - 1) ? port : -1;
            if (col < C - 1) port++;
            if (dir == "South") return (row < R - 1) ? port : -1;
            if (row < R - 1) port++;
            if (dir == "West") return (col > 0) ? port : -1;
            return -1;
        };

        for (int i = 0; i < N; ++i) {
            int row_i = i / C;
            int col_i = i % C;

            for (int d = 0; d < N; ++d) {
                if (d == i) continue;
                int row_d = d / C;
                int col_d = d % C;

                int out_port = -1;

                if (col_d != col_i) {
                    if (col_d > col_i) {
                        out_port = get_port_for_dir(i, "East");
                    } else {
                        out_port = get_port_for_dir(i, "West");
                    }
                } else if (row_d != row_i) {
                    if (row_d > row_i) {
                        out_port = get_port_for_dir(i, "South");
                    } else {
                        out_port = get_port_for_dir(i, "North");
                    }
                }

                if (out_port >= 0) {
                    routers[i]->set_route(d, out_port);
                }
            }
        }

        for (int i = 0; i < N; ++i) {
            int row = i / C;
            int col = i % C;

            if (row > 0) {
                int north_id = (row - 1) * C + col;
                int i_port = get_port_for_dir(i, "North");
                int n_port = get_port_for_dir(north_id, "South");

                auto link = std::make_unique<sc_fifo<Packet>>(
                    ("mesh_link_" + std::to_string(i) + "_N_to_" + std::to_string(north_id)).c_str(),
                    cfg.buffer_size);
                routers[i]->out_ports[i_port](*link);
                routers[north_id]->in_ports[n_port](*link);
                all_links.push_back(std::move(link));
            }

            if (col < C - 1) {
                int east_id = row * C + (col + 1);
                int i_port = get_port_for_dir(i, "East");
                int e_port = get_port_for_dir(east_id, "West");

                auto link = std::make_unique<sc_fifo<Packet>>(
                    ("mesh_link_" + std::to_string(i) + "_E_to_" + std::to_string(east_id)).c_str(),
                    cfg.buffer_size);
                routers[i]->out_ports[i_port](*link);
                routers[east_id]->in_ports[e_port](*link);
                all_links.push_back(std::move(link));
            }

            if (row < R - 1) {
                int south_id = (row + 1) * C + col;
                int i_port = get_port_for_dir(i, "South");
                int s_port = get_port_for_dir(south_id, "North");

                auto link = std::make_unique<sc_fifo<Packet>>(
                    ("mesh_link_" + std::to_string(i) + "_S_to_" + std::to_string(south_id)).c_str(),
                    cfg.buffer_size);
                routers[i]->out_ports[i_port](*link);
                routers[south_id]->in_ports[s_port](*link);
                all_links.push_back(std::move(link));
            }

            if (col > 0) {
                int west_id = row * C + (col - 1);
                int i_port = get_port_for_dir(i, "West");
                int w_port = get_port_for_dir(west_id, "East");

                auto link = std::make_unique<sc_fifo<Packet>>(
                    ("mesh_link_" + std::to_string(i) + "_W_to_" + std::to_string(west_id)).c_str(),
                    cfg.buffer_size);
                routers[i]->out_ports[i_port](*link);
                routers[west_id]->in_ports[w_port](*link);
                all_links.push_back(std::move(link));
            }
        }
    }

    // ------------------------------------------------------------------
    // Bind unused output ports to dummy FIFOs (sink)
    // ------------------------------------------------------------------
    static std::vector<std::unique_ptr<sc_fifo<Packet>>> dummy_out_fifos;
    for (int i = 0; i < cfg.num_routers; ++i) {
        for (int p = 0; p < routers[i]->num_ports; ++p) {
            bool used = false;
            for (int d = 0; d < cfg.num_routers; ++d) {
                if (routers[i]->next_hop_port[d] == p) {
                    used = true;
                    break;
                }
            }
            if (!used) {
                dummy_out_fifos.push_back(std::make_unique<sc_fifo<Packet>>(
                    ("dummy_out_r" + std::to_string(i) + "_p" + std::to_string(p)).c_str(),
                    cfg.buffer_size));
                routers[i]->out_ports[p](*dummy_out_fifos.back());
            }
        }
    }

    // Bind wireless ports without wireless to dummy FIFO
    static std::unique_ptr<sc_fifo<Packet>> wireless_dummy;
    if (!cfg.wireless_enabled) {
        wireless_dummy = std::make_unique<sc_fifo<Packet>>("wireless_dummy", cfg.buffer_size);
    }
    for (int i = 0; i < cfg.num_routers; ++i) {
        if (!routers[i]->has_wireless) {
            routers[i]->wireless_out(*wireless_dummy);
            routers[i]->wireless_in(*wireless_dummy);
        }
    }

    // ------------------------------------------------------------------
    // Create traffic generators (one per router) and injection FIFOs
    // ------------------------------------------------------------------
    std::vector<std::unique_ptr<TrafficGenerator>> gens;
    gens.reserve(cfg.num_routers);

    std::vector<std::unique_ptr<sc_fifo<Packet>>> injection_fifos;
    injection_fifos.reserve(cfg.num_routers);

    for (int i = 0; i < cfg.num_routers; ++i) {
        injection_fifos.push_back(std::make_unique<sc_fifo<Packet>>(
            ("inj_fifo_" + std::to_string(i)).c_str(), cfg.buffer_size));

        int hotspot = -1;
        double hotspot_prob = 0.0;
        if (cfg.traffic_model == "hotspot") {
            hotspot = cfg.num_routers / 2;
            hotspot_prob = 0.5;
        }

        auto gen = std::unique_ptr<TrafficGenerator>(new TrafficGenerator(("traffic_gen_" + std::to_string(i)).c_str(),
                                                    i,
                                                    cfg.num_routers,
                                                    cfg.num_packets_per_router,
                                                    cfg.send_interval_cycles,
                                                    cfg.traffic_model,
                                                    hotspot,
                                                    hotspot_prob,
                                                    cfg.traffic_graph_file));
        gen->clk(clk);
        gen->out(*injection_fifos[i]);
        routers[i]->in_ports[0](*injection_fifos[i]);

        gens.push_back(std::move(gen));
    }

    // ------------------------------------------------------------------
    // Determine project root directory for Reports/
    // ------------------------------------------------------------------
    fs::path exe_path;
    if (argc > 0 && argv[0] != nullptr) {
        exe_path = fs::path(argv[0]);
        if (exe_path.is_relative()) {
            exe_path = fs::current_path() / exe_path;
        }
        try {
            exe_path = fs::canonical(exe_path);
        } catch (...) {
        }
    }
    fs::path project_root = exe_path.parent_path().parent_path();
    fs::path reports_dir = project_root / "Reports";

    // ------------------------------------------------------------------
    // Run simulation
    // ------------------------------------------------------------------
    sc_start(cfg.simulation_time);

    // ------------------------------------------------------------------
    // Final report
    // ------------------------------------------------------------------
    write_report(cfg, routers, gens, reports_dir);

    return 0;
}
