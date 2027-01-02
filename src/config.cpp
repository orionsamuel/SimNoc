#include "config.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

Config::Config()
    : topology("direct")
    , mesh_rows(0)
    , mesh_cols(0)
    , num_routers(2)
    , traffic_model("uniform_random")
    , traffic_graph_file("")    ///< Arquivo de grafo de comunicação customizado
    , num_packets_per_router(10)
    , send_interval_cycles(2)
    , buffer_size(4)
    , link_delay_cycles(1)
    , router_delay_cycles(1)
    , enable_virtual_channels(false)
    , num_virtual_channels(1)
    , router_type("hybrid")
    , wireless_enabled(true)
    , wireless_ports(1)
    , wireless_range(3.0)
    , wireless_bandwidth(1.0)
    , use_wireless_routing(false)
    , simulation_time(sc_core::sc_time(1000, sc_core::SC_US))
    , clock_period_ns(10.0)
{
}

bool load_config(const std::string& filename, Config& cfg) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[ERROR] Could not open configuration file: "
                  << filename << std::endl;
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        auto start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        auto end = line.find_last_not_of(" \t\r\n");
        line = line.substr(start, end - start + 1);

        if (line.empty() || line[0] == '#') continue;

        auto eq_pos = line.find('=');
        if (eq_pos == std::string::npos) {
            std::cerr << "[WARNING] Line ignored (no '='): " << line << std::endl;
            continue;
        }

        std::string key = line.substr(0, eq_pos);
        std::string val = line.substr(eq_pos + 1);

        auto kstart = key.find_first_not_of(" \t");
        auto kend = key.find_last_not_of(" \t");
        if (kstart != std::string::npos && kend != std::string::npos)
            key = key.substr(kstart, kend - kstart + 1);
        auto vstart = val.find_first_not_of(" \t");
        auto vend = val.find_last_not_of(" \t");
        if (vstart != std::string::npos && vend != std::string::npos)
            val = val.substr(vstart, vend - vstart + 1);

        if (key == "topology") {
            cfg.topology = val;
        } else if (key == "mesh_rows") {
            cfg.mesh_rows = std::stoi(val);
        } else if (key == "mesh_cols") {
            cfg.mesh_cols = std::stoi(val);
        } else if (key == "num_routers") {
            cfg.num_routers = std::stoi(val);
        } else if (key == "traffic_model") {
            cfg.traffic_model = val;
        } else if (key == "traffic_graph_file") {
            cfg.traffic_graph_file = val;
        } else if (key == "num_packets_per_router") {
            cfg.num_packets_per_router = std::stoi(val);
        } else if (key == "send_interval_cycles") {
            cfg.send_interval_cycles = std::stoi(val);
        } else if (key == "buffer_size") {
            cfg.buffer_size = std::stoi(val);
        } else if (key == "link_delay_cycles") {
            cfg.link_delay_cycles = std::stoi(val);
        } else if (key == "router_delay_cycles") {
            cfg.router_delay_cycles = std::stoi(val);
        } else if (key == "enable_virtual_channels") {
            cfg.enable_virtual_channels = (val == "1" || val == "true" || val == "yes" || val == "on");
        } else if (key == "num_virtual_channels") {
            cfg.num_virtual_channels = std::stoi(val);
        } else if (key == "router_type") {
            cfg.router_type = val;
        } else if (key == "wireless_enabled") {
            cfg.wireless_enabled = (val == "1" || val == "true" || val == "yes" || val == "on");
        } else if (key == "wireless_ports") {
            cfg.wireless_ports = std::stoi(val);
        } else if (key == "wireless_range") {
            cfg.wireless_range = std::stod(val);
        } else if (key == "wireless_bandwidth") {
            cfg.wireless_bandwidth = std::stod(val);
        } else if (key == "use_wireless_routing") {
            cfg.use_wireless_routing = (val == "1" || val == "true" || val == "yes" || val == "on");
        } else if (key == "simulation_time_us") {
            cfg.simulation_time = sc_core::sc_time(std::stod(val), sc_core::SC_US);
        } else if (key == "clock_period_ns") {
            cfg.clock_period_ns = std::stod(val);
        } else {
            std::cerr << "[WARNING] Unknown key ignored: " << key << std::endl;
        }
    }

    // Derive num_routers from topology if not explicitly set or if mesh
    if (cfg.topology == "mesh") {
        if (cfg.mesh_rows <= 0 || cfg.mesh_cols <= 0) {
            std::cerr << "[ERROR] Mesh topology requires mesh_rows and mesh_cols > 0." << std::endl;
            return false;
        }
        cfg.num_routers = cfg.mesh_rows * cfg.mesh_cols;
    } else if (cfg.topology == "direct" && cfg.num_routers != 2) {
        std::cerr << "[ERROR] Topology 'direct' requires exactly 2 routers." << std::endl;
        return false;
    }

    // Validate router_type
    if (cfg.router_type != "wired_only" && cfg.router_type != "wireless_only" && cfg.router_type != "hybrid") {
        std::cerr << "[ERROR] Invalid router_type '" << cfg.router_type
                  << "'. Must be: wired_only, wireless_only, or hybrid." << std::endl;
        return false;
    }

    // Derive wireless_enabled from router_type
    if (cfg.router_type == "wired_only") {
        cfg.wireless_enabled = false;
        cfg.wireless_ports = 0;
    } else if (cfg.router_type == "wireless_only") {
        cfg.wireless_enabled = true;
        cfg.wireless_ports = cfg.wireless_ports > 0 ? cfg.wireless_ports : 1;
    } else if (cfg.router_type == "hybrid") {
        cfg.wireless_enabled = true;
        cfg.wireless_ports = cfg.wireless_ports > 0 ? cfg.wireless_ports : 1;
    }

    // Validate num_packets_per_router: required unless traffic_model is graph
    // AND graph file has explicit counts for all sources
    if (cfg.traffic_model != "graph") {
        if (cfg.num_packets_per_router <= 0) {
            std::cerr << "[ERROR] num_packets_per_router must be > 0 for traffic_model='"
                      << cfg.traffic_model << "'.\n";
            return false;
        }
    }
    // For graph model, num_packets_per_router is optional (used as default count
    // when graph edges don't specify count). If not set, default to 1.
    if (cfg.num_packets_per_router <= 0) {
        cfg.num_packets_per_router = 1;
    }

    return true;
}