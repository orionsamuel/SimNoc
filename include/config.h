#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <systemc>

/**
 * @brief Structure containing all simulation parameters,
 *        loaded from a configuration file.
 */
struct Config {
    // Topology settings
    std::string topology;         ///< Topology: direct, ring, line, mesh
    int mesh_rows;                ///< Mesh rows (for mesh topology)
    int mesh_cols;                ///< Mesh columns (for mesh topology)
    int num_routers;              ///< Total number of routers (derived)

    // Traffic settings
    std::string traffic_model;    ///< Traffic model (see TrafficGenerator docs)
    std::string traffic_graph_file; ///< Arquivo de grafo de comunicação customizado (formato: src,dst[,count])
    int num_packets_per_router;   ///< How many packets each router generates
    int send_interval_cycles;     ///< Minimum interval (cycles) between sends

    // Buffer / link settings
    int buffer_size;              ///< FIFO depth for links and router queues
    int link_delay_cycles;        ///< Link delay (cycles) - reserved
    int router_delay_cycles;      ///< Router delay (cycles) - reserved

    // Virtual Channel settings
    bool enable_virtual_channels; ///< Whether to use virtual channels
    int num_virtual_channels;     ///< Number of virtual channels per physical port

    // Router communication type settings
    std::string router_type;      ///< Router type: wired_only, wireless_only, hybrid
    bool wireless_enabled;        ///< Whether this router has wireless interface
    int wireless_ports;           ///< Number of wireless ports per router (0 = none)
    double wireless_range;        ///< Wireless communication range (in hops or distance units)
    double wireless_bandwidth;    ///< Wireless link bandwidth (relative factor)
    bool use_wireless_routing;    ///< Use wireless routing even if wired routes exist

    // Simulation settings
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