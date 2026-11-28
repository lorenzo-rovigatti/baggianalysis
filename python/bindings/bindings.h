/*
 * bindings.h
 *
 * Declarations of the functions that add each area of the core library to the Python module.
 * Each function is defined in its own bind_*.cpp file.
 */

#ifndef BAGGIANALYSIS_PYTHON_BINDINGS_H_
#define BAGGIANALYSIS_PYTHON_BINDINGS_H_

#include <nanobind/nanobind.h>

namespace nb = nanobind;

namespace ba::python {

void bind_analysis(nb::module_ &m);
void bind_box(nb::module_ &m);
void bind_frame(nb::module_ &m);
void bind_io(nb::module_ &m);
void bind_logger(nb::module_ &m);
void bind_topology(nb::module_ &m);

} /* namespace ba::python */

#endif /* BAGGIANALYSIS_PYTHON_BINDINGS_H_ */
