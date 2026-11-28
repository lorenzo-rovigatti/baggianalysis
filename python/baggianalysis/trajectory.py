"""Trajectories: random access, slicing and iteration over the frames of a reader."""

import glob as _glob
import os
import re

import numpy as np

from . import _core

__all__ = ["Trajectory", "TrajectoryView", "open"]


class _FrameSequence:
    """Shared implementation of Trajectory and TrajectoryView, which only differ in how they map indices to frames."""

    def _frame(self, i):
        raise NotImplementedError

    def __len__(self):
        raise NotImplementedError

    def _indices(self):
        raise NotImplementedError

    def __getitem__(self, key):
        """``traj[i]`` returns a frame; slices, integer arrays and boolean masks return a :class:`TrajectoryView`."""
        n = len(self)
        if isinstance(key, (int, np.integer)):
            i = int(key)
            if i < 0:
                i += n
            if not 0 <= i < n:
                raise IndexError(f"frame index {key} is out of range (the trajectory contains {n} frames)")
            return self._frame(i)

        if isinstance(key, slice):
            selected = np.arange(n)[key]
        else:
            key = np.asarray(key)
            if key.dtype == bool:
                if key.shape != (n,):
                    raise IndexError(f"a boolean mask must have shape ({n},), not {key.shape}")
                selected = np.flatnonzero(key)
            elif np.issubdtype(key.dtype, np.integer) and key.ndim == 1:
                selected = np.where(key < 0, key + n, key)
                if np.any((selected < 0) | (selected >= n)):
                    raise IndexError(f"frame indices out of range (the trajectory contains {n} frames)")
            else:
                raise TypeError("frames can be selected with an integer, a slice, an array of integers or a boolean mask")

        return TrajectoryView(self._root(), np.asarray(self._indices())[selected])

    def __iter__(self):
        for i in range(len(self)):
            yield self._frame(i)

    def times(self):
        """The time of each frame, as a float64 array (read from the file headers when possible)."""
        return self._root()._core.times()[self._indices()]

    def steps(self):
        """The step of each frame, as an int64 array, or None if any frame has no step."""
        steps = self._root()._core.steps()
        return None if steps is None else steps[self._indices()]

    @property
    def topology(self):
        """The topology shared by all frames, or None."""
        return self._root()._core.topology

    @property
    def type_map(self):
        """The type map shared by all frames."""
        return self._root()._core.type_map


class Trajectory(_FrameSequence):
    """A sequence of frames read on demand from a :class:`Reader`.

    Frames can be accessed by index (``traj[10]``, ``traj[-1]``), and slices, integer arrays and boolean masks
    return views (``traj[100::10]``, ``traj[traj.times() > 1e4]``). Iterating over a trajectory or a view yields its
    frames in order.

    Each access reads the frame from disk and returns a new object, unless the trajectory has been loaded in memory
    with :meth:`load`: then the cached frames themselves are returned, so changes made to them persist.
    """

    def __init__(self, reader):
        self._core = _core.CoreTrajectory(reader)

    def _root(self):
        return self

    def _frame(self, i):
        return self._core.frame(i)

    def __len__(self):
        return len(self._core)

    def _indices(self):
        return np.arange(len(self))

    def add_transform(self, transform):
        """Apply ``transform`` to every frame when it is read, after the transforms added before.

        ``transform`` takes a :class:`Frame` and either modifies it in place (returning None) or returns a new frame.
        Adding a transform clears the frames loaded in memory, if any.
        """

        def apply(frame):
            result = transform(frame)
            return frame if result is None else result

        self._core.add_transform(apply)

    def load(self):
        """Read all frames (applying the transforms) and keep them in memory."""
        self._core.load()

    def unload(self):
        """Free the frames kept in memory."""
        self._core.unload()

    @property
    def is_loaded(self):
        return self._core.is_loaded

    @property
    def reader(self):
        return self._core.reader

    def __repr__(self):
        return f"<Trajectory with {len(self)} frames>"


class TrajectoryView(_FrameSequence):
    """A subset of the frames of a :class:`Trajectory`, as returned by slicing it. Views can be sliced too."""

    def __init__(self, trajectory, indices):
        self._trajectory = trajectory
        self._selected = np.asarray(indices, dtype=np.int64)

    def _root(self):
        return self._trajectory

    def _frame(self, i):
        return self._trajectory._frame(int(self._selected[i]))

    def __len__(self):
        return len(self._selected)

    def _indices(self):
        return self._selected

    @property
    def indices(self):
        """The indices of the frames in the underlying trajectory."""
        return self._selected.copy()

    def __repr__(self):
        return f"<TrajectoryView of {len(self)} frames>"


def _natural_key(path):
    return [int(part) if part.isdigit() else part for part in re.split(r"(\d+)", path)]


def _expand(paths):
    if isinstance(paths, (str, os.PathLike)):
        path = os.fspath(paths)
        if _glob.has_magic(path):
            files = sorted(_glob.glob(path), key=_natural_key)
            if not files:
                raise FileNotFoundError(f"no file matches '{path}'")
            return files
        return [path]
    return [os.fspath(p) for p in paths]


def open(paths, format="oxdna", topology=None, topology_format="default", dt=1.0):
    """Open a trajectory.

    Parameters
    ----------
    paths : str or list of str
        A file, a glob pattern (e.g. ``"confs/conf_*.dat"``, sorted so that ``conf_2`` comes before ``conf_10``) or
        a list of files. Each file can contain one or more frames.
    format : str
        The file format. Only "oxdna" is supported for now.
    topology : str, optional
        A topology file.
    topology_format : str
        The format of the topology file. For oxDNA: "default", "dna", "detailed_polymer" or "tsp".
    dt : float
        The time between two consecutive steps: frames get ``time = step * dt``.

    Returns
    -------
    Trajectory
    """
    files = _expand(paths)
    if format == "oxdna":
        reader = _core.OxDNAReader(files, topology=os.fspath(topology) if topology is not None else "", topology_format=topology_format, dt=dt)
    else:
        raise ValueError(f"unknown format '{format}' (supported formats: oxdna)")
    return Trajectory(reader)
