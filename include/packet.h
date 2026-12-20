#ifndef PACKET_H
#define PACKET_H

#include <systemc>
#include <ostream>

/**
 * @brief Structure representing a packet traversing the NoC.
 */
struct Packet {
    int id;               ///< Unique packet identifier
    int src;              ///< Source router ID
    int dst;              ///< Destination router ID
    long creation_cycle;  ///< Simulation cycle when the packet was generated
    int hop_count;        ///< Number of hops already performed

    Packet()
        : id(-1), src(-1), dst(-1), creation_cycle(0), hop_count(0) {}

    Packet(int id, int src, int dst, long cycle)
        : id(id), src(src), dst(dst), creation_cycle(cycle), hop_count(0) {}

    bool operator==(const Packet& other) const {
        return id == other.id;
    }
};

inline std::ostream& operator<<(std::ostream& os, const Packet& pkt) {
    os << "Packet{id=" << pkt.id
       << ", src=" << pkt.src
       << ", dst=" << pkt.dst
       << ", hop=" << pkt.hop_count
       << "}";
    return os;
}

#endif // PACKET_H