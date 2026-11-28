import numpy as np
import pytest

import baggianalysis as ba


def write_frame(f, step, positions, box=10.0):
    print(f"t = {step}", file=f)
    print(f"b = {box} {box} {box}", file=f)
    print("E = -1 -1.5 0.5", file=f)
    for p in positions:
        print(" ".join(str(x) for x in p) + " 1 0 0 0 0 1 0 0 0 0 0 0", file=f)


@pytest.fixture
def trajectory_file(tmp_path):
    path = tmp_path / "trajectory.dat"
    with open(path, "w") as f:
        for step in range(10):
            write_frame(f, step * 100, [[step, 0, 0], [0, step, 0], [0, 0, step]])
    return path


def test_open_and_index(trajectory_file):
    traj = ba.open(trajectory_file, dt=0.01)
    assert len(traj) == 10
    np.testing.assert_array_equal(traj.steps(), np.arange(10) * 100)
    np.testing.assert_allclose(traj.times(), np.arange(10) * 1.0)

    frame = traj[3]
    assert frame.step == 300
    np.testing.assert_array_equal(frame.positions[0], [3, 0, 0])
    assert traj[-1].step == 900
    with pytest.raises(IndexError):
        traj[10]
    with pytest.raises(IndexError):
        traj[-11]


def test_views(trajectory_file):
    traj = ba.open(trajectory_file)
    view = traj[2::3]
    assert isinstance(view, ba.TrajectoryView)
    np.testing.assert_array_equal(view.indices, [2, 5, 8])
    np.testing.assert_array_equal(view.steps(), [200, 500, 800])
    assert [f.step for f in view] == [200, 500, 800]
    assert view[-1].step == 800

    # views of views, boolean masks and integer arrays
    np.testing.assert_array_equal(view[1:].indices, [5, 8])
    np.testing.assert_array_equal(traj[traj.times() >= 700].indices, [7, 8, 9])
    np.testing.assert_array_equal(traj[[0, -1]].indices, [0, 9])
    with pytest.raises(IndexError):
        traj[np.ones(3, dtype=bool)]
    with pytest.raises(TypeError):
        traj[1.5]


def test_frames_are_read_again_unless_loaded(trajectory_file):
    traj = ba.open(trajectory_file)
    first = traj[0]
    first.positions[:] = 99
    assert traj[0].positions[0, 0] == 0  # a new frame, read from disk
    assert traj[0] is not traj[0]

    traj.load()
    assert traj.is_loaded
    assert traj[0] is traj[0]
    traj[0].positions[:] = 99
    assert traj[0].positions[0, 0] == 99  # the cached frame was modified
    traj.unload()
    assert not traj.is_loaded
    assert traj[0].positions[0, 0] == 0


def test_transforms(trajectory_file):
    traj = ba.open(trajectory_file)

    def shift(frame):  # modifies in place, returns None
        frame.positions += 1

    traj.add_transform(shift)
    traj.add_transform(lambda frame: frame.subset([0]))
    frame = traj[4]
    assert frame.N == 1
    np.testing.assert_array_equal(frame.positions[0], [5, 1, 1])


def test_glob_and_natural_sorting(tmp_path):
    for step in [10, 2, 1]:
        with open(tmp_path / f"conf_{step}.dat", "w") as f:
            write_frame(f, step, [[0, 0, 0]])
    traj = ba.open(str(tmp_path / "conf_*.dat"))
    np.testing.assert_array_equal(traj.steps(), [1, 2, 10])
    assert [f.rsplit("/", 1)[-1] for f in traj.reader.files] == ["conf_1.dat", "conf_2.dat", "conf_10.dat"]

    with pytest.raises(FileNotFoundError):
        ba.open(str(tmp_path / "nothing_*.dat"))
    with pytest.raises(ValueError):
        ba.open(str(tmp_path / "conf_1.dat"), format="xyz")


def test_topology(tmp_path, trajectory_file):
    topology = tmp_path / "topology.top"
    topology.write_text("3 1\n1 A -1 1\n1 T 0 2\n1 G 1 -1\n")
    traj = ba.open(trajectory_file, topology=topology, topology_format="dna")
    frame = traj[0]
    assert traj.type_map.names == ["A", "T", "G"]
    np.testing.assert_array_equal(frame.types, [0, 1, 2])
    np.testing.assert_array_equal(traj.topology.bonds, [[0, 1], [1, 2]])
    assert frame.topology.n_molecules == 1
    np.testing.assert_array_equal(frame.select(types=["T", "G"]), [1, 2])


def test_oxdna_frame_contents(trajectory_file):
    frame = ba.open(trajectory_file)[1]
    assert frame.box == ba.Box.orthorhombic([10, 10, 10])
    assert frame.attributes["energy_kinetic"] == 0.5
    np.testing.assert_allclose(frame.orientations[0], [[1, 0, 0], [0, 1, 0], [0, 0, 1]])
    np.testing.assert_array_equal(frame.velocities, 0)


class ListReader(ba.Reader):
    """A reader implemented in Python, which serves frames from a list."""

    def __init__(self, n_frames):
        super().__init__()
        self._types = ba.TypeMap(["X"])
        self._n = n_frames

    def n_frames(self):
        return self._n

    def read_frame(self, i):
        frame = ba.Frame(2, self._types)
        frame.positions[1] = [i, 0, 0]
        frame.step = i
        frame.time = 0.5 * i
        frame.box = ba.Box.orthorhombic([5, 5, 5])
        return frame

    def type_map(self):
        return self._types


def test_python_readers():
    traj = ba.Trajectory(ListReader(4))
    assert len(traj) == 4
    np.testing.assert_array_equal(traj.times(), [0, 0.5, 1, 1.5])
    np.testing.assert_array_equal(traj.steps(), [0, 1, 2, 3])
    assert traj[2].positions[1, 0] == 2
    assert traj.type_map.names == ["X"]
    assert traj.topology is None

    rdf, = ba.run(traj, [ba.RDF(0.5)])
    assert rdf.n_frames == 4
