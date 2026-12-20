#include "config.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

Config::Config()
    : num_routers(2)
    , topology("direct")
    , traffic_model("uniform")
    , num_packets_per_router(10)
    , send_interval_cycles(2)
    , buffer_size(4)
    , link_delay_cycles(1)
    , router_delay_cycles(1)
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
        // Trim leading/trailing whitespace
        auto start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;  // empty line
        auto end = line.find_last_not_of(" \t\r\n");
        line = line.substr(start, end - start + 1);

        if (line.empty() || line[0] == '#') continue;  // comment or empty

        auto eq_pos = line.find('=');
        if (eq_pos == std::string::npos) {
            std::cerr << "[WARNING] Line ignored (no '='): " << line << std::endl;
            continue;
        }

        std::string key = line.substr(0, eq_pos);
        std::string val = line.substr(eq_pos + 1);

        // Trim key and value
        auto kstart = key.find_first_not_of(" \t");
        auto kend = key.find_last_not_of(" \t");
        if (kstart != std::string::npos && kend != std::string::npos)
            key = key.substr(kstart, kend - kstart + 1);
        auto vstart = val.find_first_not_of(" \t");
        auto vend = val.find_last_not_of(" \t");
        if (vstart != std::string::npos && vend != std::string::npos)
            val = val.substr(vstart, vend - vstart + 1);

        if (key == "num_routers") {
            cfg.num_routers = std::stoi(val);
        } else if (key == "topology") {
            cfg.topology = val;
        } else if (key == "traffic_model") {
            cfg.traffic_model = val;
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
        } else if (key == "simulation_time_us") {
            cfg.simulation_time = sc_core::sc_time(std::stod(val), sc_core::SC_US);
        } else if (key == "clock_period_ns") {
            cfg.clock_period_ns = std::stod(val);
        } else {
            std::cerr << "[WARNING] Unknown key ignored: " << key << std::endl;
        }
    }

    return true;
}