#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <systemc>

/**
 * @brief Structure containing all simulator parameters,
 *        loaded from a configuration file.
 */
struct Config {
    int num_routers;              ///< Total number of routers
    std::string topology;         ///< Topology: "direct", "ring", "line"
    std::string traffic_model;    ///< Traffic model: "uniform"
    int num_packets_per_router;   ///< How many packets each router must generate
    int send_interval_cycles;     ///< Minimum interval (cycles) between sends
    int buffer_size;              ///< Depth of link and router FIFOs
    int link_delay_cycles;        ///< Link delay (cycles) - reserved
    int router_delay_cycles;      ///< Router delay (cycles) - reserved
    sc_core::sc_time simulation_time;  ///< Total simulation time
    double clock_period_ns;       ///< Clock period in nanoseconds

    Config();
};

/**
 * @brief Loads configuration from a key=value text file.
 *        Lines starting with '#' are treated as comments.
 * @return true on success, false otherwise.
 */
bool load_config(const std::string& filename, Config& cfg);

#endif // CONFIG_H