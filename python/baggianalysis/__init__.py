"""baggianalysis: a C++/Python library to analyse particle-based simulations.

This is the v2 rewrite, under development. See docs/design/v2.md.
"""

from ._core import (
    Attributes,
    Box,
    Builder,
    Frame,
    LogMode,
    NeighbourList,
    OxDNAReader,
    PairHistogram,
    PropertyTable,
    RDF,
    RDFResult,
    Reader,
    StructureFactor,
    StructureFactorResult,
    Topology,
    TypeMap,
    WaveVectors,
    density_modes,
    logging_mode,
    neighbour_list,
    pair_distance_histogram,
    set_logging_mode,
)
from .analysis import Accumulator, run
from .trajectory import Trajectory, TrajectoryView, open

try:
    from ._version import version as __version__
except ImportError:
    __version__ = "unknown"

__all__ = [
    # data
    "Attributes",
    "Box",
    "Builder",
    "Frame",
    "PropertyTable",
    "Topology",
    "TypeMap",
    # reading
    "OxDNAReader",
    "Reader",
    "Trajectory",
    "TrajectoryView",
    "open",
    # kernels
    "NeighbourList",
    "PairHistogram",
    "WaveVectors",
    "density_modes",
    "neighbour_list",
    "pair_distance_histogram",
    # observables
    "Accumulator",
    "RDF",
    "RDFResult",
    "StructureFactor",
    "StructureFactorResult",
    "run",
    # logging
    "LogMode",
    "logging_mode",
    "set_logging_mode",
    "__version__",
]
