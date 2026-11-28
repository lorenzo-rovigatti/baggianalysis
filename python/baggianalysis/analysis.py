"""Helpers to drive observables over trajectories."""

import abc

from . import _core

__all__ = ["Accumulator", "run"]


class Accumulator(abc.ABC):
    """The protocol of observables averaged over frames.

    An accumulator receives frames one at a time through :meth:`add` and returns the average with :meth:`result`.
    Subclass it to write observables in Python; any object with an ``add(frame)`` method works with :func:`run`.
    """

    @abc.abstractmethod
    def add(self, frame):
        """Add the contribution of a frame."""

    @abc.abstractmethod
    def result(self):
        """The average over the frames added so far."""

    def reset(self):
        """Forget all the frames added so far."""
        raise NotImplementedError


Accumulator.register(_core.RDF)
Accumulator.register(_core.StructureFactor)


def run(frames, observables):
    """Feed every frame to every observable, reading each frame once.

    Parameters
    ----------
    frames : iterable of Frame
        A :class:`Trajectory`, a view of one, or any other iterable of frames.
    observables : Accumulator or list of Accumulator
        Objects with an ``add(frame)`` method.

    Returns
    -------
    The observables, so that e.g. ``rdf, = ba.run(traj, [ba.RDF(0.1)])`` works.
    """
    if hasattr(observables, "add"):
        observables = [observables]
    for frame in frames:
        for observable in observables:
            observable.add(frame)
    return observables
