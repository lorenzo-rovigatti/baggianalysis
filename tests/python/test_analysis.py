import numpy as np
import pytest

import baggianalysis as ba


def random_frame(N, L, seed=0, types=None):
    rng = np.random.default_rng(seed)
    frame = ba.Frame(N, ba.TypeMap(types) if types else None)
    frame.box = ba.Box.orthorhombic([L, L, L])
    frame.positions = rng.uniform(0, L, size=(N, 3))
    if types:
        frame.types = rng.integers(0, len(types), size=N)
    return frame


def brute_force_pairs(frame, cutoff):
    L = frame.box.lengths
    d = frame.positions[None, :, :] - frame.positions[:, None, :]
    d -= np.round(d / L) * L
    r = np.linalg.norm(d, axis=-1)
    i, j = np.nonzero(np.triu(r < cutoff, k=1))
    return i, j, r[i, j]


def test_selections():
    frame = random_frame(20, 5.0, types=["A", "B"])
    np.testing.assert_array_equal(frame.select(), np.arange(20))
    np.testing.assert_array_equal(frame.select(types=["B"]), np.flatnonzero(frame.types == 1))
    with pytest.raises(KeyError):
        frame.select(types=["C"])

    frame.topology = ba.Topology(20, bonds=[[0, 1], [1, 2], [5, 6]])
    subset = frame.subset([6, 5, 0])
    np.testing.assert_array_equal(subset.positions, frame.positions[[6, 5, 0]])
    np.testing.assert_array_equal(subset.topology.bonds, [[1, 0]])
    mask = np.zeros(20, dtype=bool)
    mask[[0, 1]] = True
    assert frame.subset(mask).topology.bonds.tolist() == [[0, 1]]
    with pytest.raises(ValueError):
        frame.subset([1, 1])


def test_neighbour_list_matches_brute_force():
    frame = random_frame(400, 8.0, seed=1)
    nl = ba.neighbour_list(frame, 1.3)
    i, j, r = brute_force_pairs(frame, 1.3)
    assert len(nl) == len(i)
    expected = sorted(zip(i.tolist(), j.tolist()))
    assert [tuple(p) for p in nl.pairs.tolist()] == expected
    np.testing.assert_allclose(nl.distances, np.linalg.norm(nl.vectors, axis=1))

    selected = ba.neighbour_list(frame, 3.0, selection=frame.positions[:, 0] < 2)
    assert np.all(frame.positions[selected.pairs.ravel(), 0] < 2)


def test_pair_histogram_matches_numpy():
    frame = random_frame(300, 6.0, seed=2)
    histogram = ba.pair_distance_histogram(frame, 3.0, 15)
    _, _, r = brute_force_pairs(frame, 3.0)
    expected, edges = np.histogram(r, bins=15, range=(0, 3))
    np.testing.assert_array_equal(histogram.counts, expected)
    np.testing.assert_allclose(histogram.edges, edges)
    assert histogram.n_pairs == 300 * 299 / 2

    partial = ba.pair_distance_histogram(frame, 3.0, 15, a=[0, 1, 2], b=[2, 3])
    assert partial.n_pairs == 3 * 2 - 1


def test_wave_vectors_and_density_modes():
    frame = random_frame(50, 6.0, seed=3)
    wv = ba.WaveVectors(frame.box, 3.0, max_vectors_per_shell=10)
    assert wv.vectors.shape == (wv.n_vectors, 3)
    assert wv.shell_offsets[-1] == wv.n_vectors
    assert np.all(wv.shell_sizes <= 10)
    assert np.all(np.diff(wv.shell_q) > 0)

    modes = ba.density_modes(frame, wv.vectors)
    expected = np.exp(1j * frame.positions @ wv.vectors.T).sum(axis=0)
    np.testing.assert_allclose(modes, expected)

    weights = np.arange(50.0)
    np.testing.assert_allclose(ba.density_modes(frame, wv.vectors, weights=weights), (weights[:, None] * np.exp(1j * frame.positions @ wv.vectors.T)).sum(axis=0))
    np.testing.assert_allclose(ba.density_modes(frame, wv.vectors, selection=[3]), np.exp(1j * frame.positions[3] @ wv.vectors.T))

    averages = wv.average_over_shells(np.ones(wv.n_vectors))
    np.testing.assert_array_equal(averages, np.ones(wv.n_shells))


def test_structure_factor_from_its_building_blocks():
    frames = [random_frame(200, 7.0, seed=s) for s in range(3)]
    sq = ba.StructureFactor(q_max=4.0, max_vectors_per_shell=15)
    ba.run(frames, sq)
    result = sq.result()

    wv = ba.WaveVectors(frames[0].box, 4.0, max_vectors_per_shell=15)
    by_hand = np.mean([wv.average_over_shells(np.abs(ba.density_modes(f, wv.vectors)) ** 2 / f.N) for f in frames], axis=0)
    np.testing.assert_allclose(result.q, wv.shell_q)
    np.testing.assert_allclose(result.S, by_hand)
    np.testing.assert_array_equal(result.n_frames, 3)
    assert sq.n_frames == 3
    np.testing.assert_array_equal(sq.wave_vectors.vectors, wv.vectors)


def test_structure_factor_types_and_weights():
    frame = random_frame(100, 6.0, seed=4, types=["A", "B"])
    frame.properties["b"] = (frame.types == 0).astype(float)

    by_type = ba.StructureFactor(3.0, types=["A"])
    by_type.add(frame)
    weighted = ba.StructureFactor(3.0, weights="b")
    weighted.add(frame)
    n_a = np.count_nonzero(frame.types == 0)
    np.testing.assert_allclose(weighted.result().S, by_type.result().S * n_a / frame.N)


def test_rdf_of_an_ideal_gas():
    rdf = ba.RDF(0.25)
    ba.run((random_frame(2000, 10.0, seed=s) for s in range(5)), rdf)
    result = rdf.result()
    assert rdf.r_max == pytest.approx(5.0)
    np.testing.assert_allclose(result.r[:2], [0.125, 0.375])
    np.testing.assert_allclose(result.g[4:], 1.0, atol=0.08)


def test_partial_rdf():
    frame = random_frame(500, 8.0, seed=5, types=["A", "B"])
    rdf = ba.RDF(0.5, r_max=4.0, types_a=["A"], types_b=["B"])
    rdf.add(frame)
    a = frame.select(types=["A"])
    b = frame.select(types=["B"])
    histogram = ba.pair_distance_histogram(frame, 4.0, 8, a=a, b=b)
    edges = histogram.edges
    shells = 4 / 3 * np.pi * (edges[1:] ** 3 - edges[:-1] ** 3)
    expected = histogram.counts * frame.box.volume / histogram.n_pairs / shells
    np.testing.assert_allclose(rdf.result().g, expected)


def test_results_can_be_saved(tmp_path):
    rdf = ba.RDF(0.5)
    rdf.add(random_frame(100, 6.0))
    rdf.result().save(tmp_path / "rdf.dat")
    data = np.loadtxt(tmp_path / "rdf.dat")
    np.testing.assert_allclose(data[:, 0], rdf.result().r)
    np.testing.assert_allclose(data[:, 1], rdf.result().g)


def test_python_accumulators_work_with_run():
    class MeanX(ba.Accumulator):
        def __init__(self):
            self.values = []

        def add(self, frame):
            self.values.append(frame.positions[:, 0].mean())

        def result(self):
            return np.mean(self.values)

    frames = [random_frame(10, 2.0, seed=s) for s in range(4)]
    mean_x, rdf = ba.run(frames, [MeanX(), ba.RDF(0.1)])
    assert mean_x.result() == pytest.approx(np.mean([f.positions[:, 0].mean() for f in frames]))
    assert rdf.n_frames == 4
    assert isinstance(rdf, ba.Accumulator)
