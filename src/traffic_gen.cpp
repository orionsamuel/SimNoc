#include "traffic_gen.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <fstream>

TrafficGenerator::TrafficGenerator(sc_core::sc_module_name name,
                                   int src_id,
                                   int num_r,
                                   int total_pkts,
                                   int interval,
                                   const std::string& model,
                                   int hotspot,
                                   double hotspot_prob,
                                   const std::string& graph_file)
    : sc_module(name)
    , out("out")
    , source_id(src_id)
    , num_routers(num_r)
    , total_packets_to_send(total_pkts)
    , packets_sent(0)
    , send_interval_cycles(interval > 0 ? interval : 1)
    , cycle_counter(0)
    , traffic_model(model)
    , graph_file(graph_file)
    , hotspot_node(hotspot)
    , hotspot_probability(hotspot_prob)
    , rng(12345 + src_id)
    , current_edge_index(0)
{
    SC_METHOD(process);
    sensitive << clk.pos();
    dont_initialize();

    if (traffic_model == "graph" && !graph_file.empty()) {
        load_graph_edges(graph_file);
    }
}

void TrafficGenerator::load_graph_edges(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "[WARNING] Could not open graph file: " << filepath << std::endl;
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        auto start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        auto end = line.find_last_not_of(" \t\r\n");
        line = line.substr(start, end - start + 1);

        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string token;
        std::vector<std::string> parts;
        while (std::getline(iss, token, ',')) {
            parts.push_back(token);
        }

        if (parts.size() < 2) continue;

        int src = std::stoi(parts[0]);
        int dst = std::stoi(parts[1]);
        int count = (parts.size() >= 3) ? std::stoi(parts[2]) : 1;

        if (src == source_id) {
            GraphEdge edge;
            edge.dst = dst;
            edge.count = count;
            edge.sent = 0;
            graph_edges.push_back(edge);
        }
    }

    std::sort(graph_edges.begin(), graph_edges.end(),
              [](const GraphEdge& a, const GraphEdge& b) { return a.dst < b.dst; });

#ifdef TRAFFIC_DEBUG
    std::cout << "[INFO] TrafficGen " << source_id
              << " loaded " << graph_edges.size()
              << " graph edges from " << filepath << std::endl;
#endif
}

int TrafficGenerator::compute_destination() const {
    if (num_routers <= 1) return 0;

    // Graph-based traffic: return next destination from edge list
    if (traffic_model == "graph") {
        for (size_t i = 0; i < graph_edges.size(); ++i) {
            size_t idx = (current_edge_index + i) % graph_edges.size();
            if (graph_edges[idx].sent < graph_edges[idx].count) {
                return graph_edges[idx].dst;
            }
        }
        std::uniform_int_distribution<int> dist(0, num_routers - 2);
        int dst = dist(const_cast<std::mt19937&>(rng));
        if (dst >= source_id) dst++;
        return dst;
    }

    if (traffic_model == "uniform_random" || traffic_model == "uniform") {
        std::uniform_int_distribution<int> dist(0, num_routers - 2);
        int dst = dist(const_cast<std::mt19937&>(rng));
        if (dst >= source_id) dst++;
        return dst;
    }

    if (traffic_model == "bit_reversal") {
        int bits = 0;
        int tmp = num_routers - 1;
        while (tmp > 0) { bits++; tmp >>= 1; }
        int reversed = 0;
        for (int i = 0; i < bits; ++i) {
            if (source_id & (1 << i)) {
                reversed |= (1 << (bits - 1 - i));
            }
        }
        if (reversed >= num_routers) reversed = source_id % num_routers;
        if (reversed == source_id) reversed = (source_id + 1) % num_routers;
        return reversed;
    }

    if (traffic_model == "transpose1") {
        int dst = (source_id + num_routers / 2) % num_routers;
        if (dst == source_id) dst = (source_id + 1) % num_routers;
        return dst;
    }

    if (traffic_model == "transpose2") {
        int bits = 0;
        int tmp = num_routers - 1;
        while (tmp > 0) { bits++; tmp >>= 1; }
        int transposed = 0;
        for (int i = 0; i < bits; i += 2) {
            int b0 = (source_id >> i) & 1;
            int b1 = (source_id >> (i + 1)) & 1;
            transposed |= (b1 << i) | (b0 << (i + 1));
        }
        if (transposed >= num_routers) transposed = source_id % num_routers;
        if (transposed == source_id) transposed = (source_id + 1) % num_routers;
        return transposed;
    }

    if (traffic_model == "shuffle") {
        int mod = num_routers - 1;
        int dst = (source_id * 2) % mod;
        if (dst == source_id) dst = (dst + 1) % num_routers;
        return dst;
    }

    if (traffic_model == "butterfly") {
        int highest_bit = 1;
        while ((highest_bit << 1) <= (num_routers - 1)) highest_bit <<= 1;
        int dst = source_id ^ highest_bit;
        if (dst >= num_routers) dst = source_id % num_routers;
        if (dst == source_id) dst = (source_id + 1) % num_routers;
        return dst;
    }

    if (traffic_model == "local") {
        std::uniform_int_distribution<int> dist(0, 1);
        int dir = dist(const_cast<std::mt19937&>(rng));
        int dst = (dir == 0) ? (source_id - 1 + num_routers) % num_routers
                             : (source_id + 1) % num_routers;
        if (dst == source_id) dst = (source_id + 1) % num_routers;
        return dst;
    }

    if (traffic_model == "hotspot") {
        if (hotspot_node >= 0 && hotspot_node < num_routers) {
            std::uniform_real_distribution<double> prob(0.0, 1.0);
            if (prob(const_cast<std::mt19937&>(rng)) < hotspot_probability) {
                return hotspot_node;
            }
        }
        std::uniform_int_distribution<int> dist(0, num_routers - 2);
        int dst = dist(const_cast<std::mt19937&>(rng));
        if (dst >= source_id) dst++;
        return dst;
    }

    // table_based / hardcoded / dnn_layer : fall back to uniform_random
    {
        std::uniform_int_distribution<int> dist(0, num_routers - 2);
        int dst = dist(const_cast<std::mt19937&>(rng));
        if (dst >= source_id) dst++;
        return dst;
    }
}

void TrafficGenerator::process() {
    // For graph-based traffic, stop when all edges are exhausted.
    // For other models, use the total_packets_to_send limit.
    if (traffic_model == "graph") {
        bool all_done = true;
        for (const auto& edge : graph_edges) {
            if (edge.sent < edge.count) {
                all_done = false;
                break;
            }
        }
        if (all_done) return;
    } else {
        if (packets_sent >= total_packets_to_send) return;
    }

    cycle_counter++;

    // Send only every 'send_interval_cycles' cycles
    if (cycle_counter < send_interval_cycles) return;
    cycle_counter = 0;

    int dst = compute_destination();

    static int next_packet_id = 0;
    int pkt_id = source_id * 100000 + next_packet_id++;

    long creation_cycle = static_cast<long>(sc_core::sc_time_stamp().to_default_time_units());

    Packet pkt(pkt_id, source_id, dst, creation_cycle);

    if (out.nb_write(pkt)) {
        packets_sent++;
        // Track graph edge usage
        if (traffic_model == "graph" && !graph_edges.empty()) {
            for (auto& edge : graph_edges) {
                if (edge.dst == pkt.dst && edge.sent < edge.count) {
                    edge.sent++;
                    break;
                }
            }
        }
#ifdef TRAFFIC_DEBUG
        std::cout << "[" << sc_core::sc_time_stamp()
                  << "] TrafficGen " << source_id
                  << " SENT packet id=" << pkt.id
                  << " to=" << pkt.dst
                  << " model=" << traffic_model << std::endl;
#endif
    }
    // If nb_write fails (FIFO full), retry next cycle without incrementing
    // the counter (packet is not lost, just delayed).
}