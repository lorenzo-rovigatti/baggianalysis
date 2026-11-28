/*
 * Selection.h
 *
 * A selection is a list of particle (row) indices. Kernels and observables take selections to restrict a computation to
 * some of the particles without copying any data.
 */

#ifndef BAGGIANALYSIS_DATA_SELECTION_H_
#define BAGGIANALYSIS_DATA_SELECTION_H_

#include "Frame.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ba {

using Selection = std::vector<int64_t>;

/// All the particles of the frame
Selection select_all(const Frame &frame);

/// The particles whose type is one of the given names, in increasing order. Throws if a name is not in the type map
Selection select_types(const Frame &frame, const std::vector<std::string> &type_names);

/// Throw if the selection contains out-of-range indices or duplicates
void check_selection(const Selection &selection, std::size_t N);

/// A mask of size N whose elements are true for the selected particles. The selection is checked
std::vector<uint8_t> selection_mask(const Selection &selection, std::size_t N);

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_SELECTION_H_ */
