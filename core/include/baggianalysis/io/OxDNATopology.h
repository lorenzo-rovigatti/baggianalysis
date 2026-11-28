/*
 * OxDNATopology.h
 *
 * Readers for the topology files used with oxDNA trajectories.
 */

#ifndef BAGGIANALYSIS_IO_OXDNATOPOLOGY_H_
#define BAGGIANALYSIS_IO_OXDNATOPOLOGY_H_

#include "../data/Topology.h"

#include <optional>
#include <string>
#include <vector>

namespace ba {

/// What an oxDNA topology file says about a system
struct OxDNATopology {
	/// The number of particles, if the file specifies it
	std::optional<std::size_t> N;
	/// The type name of each particle (empty if the file does not specify types)
	std::vector<std::string> types;
	/// Each bond appears once, even if the file lists it for both particles
	Bonds bonds;
};

/**
 * @brief Read an oxDNA topology file.
 *
 * Supported formats:
 *   - "default": a first line "N [N_B]". The first N - N_B particles get type "0", the last N_B type "1"
 *   - "dna": the classic oxDNA DNA/RNA format. A first line "N N_strands", then one line per nucleotide
 *     "strand base n3 n5". The base is the type, and each nucleotide is bonded to its 3' neighbour
 *   - "detailed_polymer": a first line "N [N_chains]", then two lines per particle: "index [chain] type n_bonds" and
 *     the indices of its bonded neighbours
 *   - "tsp": the topology of telechelic star polymers. Only the number of particles is read
 *
 * Throws if the file cannot be read or is not valid.
 */
OxDNATopology read_oxdna_topology(const std::string &path, const std::string &format = "default");

} /* namespace ba */

#endif /* BAGGIANALYSIS_IO_OXDNATOPOLOGY_H_ */
