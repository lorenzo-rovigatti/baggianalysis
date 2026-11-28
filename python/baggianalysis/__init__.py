"""baggianalysis: a C++/Python library to analyse particle-based simulations.

This is the v2 rewrite, under development. See docs/design/v2.md.
"""

from ._core import (
    Attributes,
    Box,
    Builder,
    Frame,
    LogMode,
    PropertyTable,
    Topology,
    TypeMap,
    logging_mode,
    set_logging_mode,
)

try:
    from ._version import version as __version__
except ImportError:
    __version__ = "unknown"

__all__ = [
    "Attributes",
    "Box",
    "Builder",
    "Frame",
    "LogMode",
    "PropertyTable",
    "Topology",
    "TypeMap",
    "logging_mode",
    "set_logging_mode",
    "__version__",
]
