import copy
import gc

import numpy as np
import pytest

import baggianalysis as ba


def test_new_frame():
    frame = ba.Frame(4)
    assert frame.N == len(frame) == 4
    assert frame.positions.shape == (4, 3)
    assert frame.positions.dtype == np.float64
    np.testing.assert_array_equal(frame.ids, [0, 1, 2, 3])
    assert frame.ids.dtype == np.int64
    assert frame.types.dtype == np.int32
    assert frame.type_map.names == ["0"]
    assert frame.step is None
    assert frame.time == 0.0
    assert frame.topology is None
    assert not frame.box.is_set
    assert sorted(frame.properties) == ["ids", "positions", "types"]
    assert frame.velocities is None


def test_views_write_through():
    frame = ba.Frame(3)
    frame.positions[1] = [1, 2, 3]
    frame.positions[:, 2] += 10
    np.testing.assert_array_equal(frame.positions[1], [1, 2, 13])
    assert frame.positions.flags.writeable
    assert np.shares_memory(frame.positions, frame.properties["positions"])


def test_views_survive_the_frame():
    frame = ba.Frame(3)
    frame.positions[2] = [4, 5, 6]
    positions = frame.positions
    del frame
    gc.collect()
    np.testing.assert_array_equal(positions[2], [4, 5, 6])
    positions[0] = 1.0  # still writable, still valid memory
    assert positions[0, 0] == 1.0


def test_views_survive_property_removal():
    frame = ba.Frame(2)
    frame.velocities = [1, 2, 3]
    velocities = frame.velocities
    frame.velocities = None
    assert frame.velocities is None
    np.testing.assert_array_equal(velocities, [[1, 2, 3], [1, 2, 3]])


def test_assignment_writes_in_place():
    frame = ba.Frame(3)
    positions = frame.positions
    frame.positions = np.arange(9.0).reshape(3, 3)
    np.testing.assert_array_equal(positions, np.arange(9.0).reshape(3, 3))
    frame.positions = [0, 0, 1]  # broadcast to every particle
    np.testing.assert_array_equal(positions, [[0, 0, 1]] * 3)


def test_reserved_properties_have_a_fixed_layout():
    frame = ba.Frame(3)
    with pytest.raises(ValueError):
        frame.positions = np.zeros((2, 3))
    with pytest.raises(ValueError):
        frame.masses = np.zeros((3, 2))
    with pytest.raises(ValueError):
        frame.properties["orientations"] = np.zeros((3, 3, 2))

    frame.masses = 2  # integers are converted to the reserved dtype
    assert frame.masses.dtype == np.float64
    np.testing.assert_array_equal(frame.masses, [2, 2, 2])

    frame.orientations = np.eye(3)
    assert frame.orientations.shape == (3, 3, 3)
    frame.properties["charges"] = [-1, 0, 1]
    np.testing.assert_array_equal(frame.charges, [-1, 0, 1])


def test_mandatory_properties_cannot_be_removed():
    frame = ba.Frame(1)
    for name in ["positions", "ids", "types"]:
        with pytest.raises(ValueError):
            del frame.properties[name]


@pytest.mark.parametrize(
    "value, dtype",
    [
        (np.array([1, 2, 3], dtype=np.int32), np.int32),
        (np.array([1, 2, 3], dtype=np.int16), np.int64),
        ([1, 2, 3], np.int64),
        ([True, False, True], np.int64),
        (np.array([1, 2, 3], dtype=np.float32), np.float64),
        (0.5, np.float64),
    ],
)
def test_custom_property_dtypes(value, dtype):
    frame = ba.Frame(3)
    frame.properties["x"] = value
    assert frame.properties["x"].dtype == dtype
    assert frame.properties["x"].shape == (3,)


def test_custom_properties():
    frame = ba.Frame(3)
    frame.properties["q"] = np.zeros((3, 4))
    assert "q" in frame.properties
    assert frame.properties["q"].shape == (3, 4)

    q = frame.properties["q"]
    frame.properties["q"] = 1.0  # broadcastable: written in place
    np.testing.assert_array_equal(q, np.ones((3, 4)))

    frame.properties["q"] = np.zeros(3)  # different shape: replaced
    assert frame.properties["q"].shape == (3,)
    assert q.shape == (3, 4)  # the old view is still valid

    with pytest.raises(ValueError):
        frame.properties["wrong"] = np.zeros(4)
    with pytest.raises(TypeError):
        frame.properties["text"] = ["a", "b", "c"]
    with pytest.raises(KeyError):
        frame.properties["missing"]

    del frame.properties["q"]
    assert "q" not in frame.properties
    with pytest.raises(KeyError):
        del frame.properties["q"]


def test_property_table_is_dict_like():
    frame = ba.Frame(2)
    frame.properties["a"] = [1, 2]
    assert len(frame.properties) == 4
    assert frame.properties.keys() == ["a", "ids", "positions", "types"]
    items = dict(frame.properties.items())
    np.testing.assert_array_equal(items["a"], [1, 2])


def test_property_table_keeps_the_frame_alive():
    properties = ba.Frame(2).properties
    gc.collect()
    properties["x"] = [3, 4]
    np.testing.assert_array_equal(properties["x"], [3, 4])


def test_per_frame_data():
    frame = ba.Frame(2)
    frame.box = ba.Box.orthorhombic([1, 2, 3])
    frame.time = 0.25
    frame.step = 10**15 + 1  # large steps are stored exactly
    assert frame.box == ba.Box.orthorhombic([1, 2, 3])
    assert frame.time == 0.25
    assert frame.step == 10**15 + 1
    frame.step = None
    assert frame.step is None


def test_attributes_are_modified_in_place():
    frame = ba.Frame(1)
    frame.attributes["energy"] = -1.5
    frame.attributes["n_bonds"] = 3
    frame.attributes["comment"] = "hello"
    assert dict(frame.attributes) == {"energy": -1.5, "n_bonds": 3, "comment": "hello"}
    assert isinstance(frame.attributes["n_bonds"], int)
    del frame.attributes["comment"]
    assert "comment" not in frame.attributes


def test_type_map():
    type_map = ba.TypeMap(["A", "B"])
    frame = ba.Frame(2, type_map)
    frame.types[1] = frame.type_id("B")
    assert frame.type_map is type_map or frame.type_map == type_map
    assert [frame.type_map.name(t) for t in frame.types] == ["A", "B"]
    with pytest.raises(KeyError):
        frame.type_id("C")
    with pytest.raises(ValueError):
        frame.type_map = ba.TypeMap(["A"])

    type_map.add("C")  # maps are shared and append-only
    assert frame.type_id("C") == 2


def test_type_map_api():
    type_map = ba.TypeMap(["A", "B"])
    assert len(type_map) == 2
    assert "A" in type_map
    assert type_map.id("B") == 1
    assert type_map.add("B") == 1
    assert type_map.add("C") == 2
    assert type_map.names == ["A", "B", "C"]
    assert repr(type_map) == "TypeMap(['A', 'B', 'C'])"
    with pytest.raises(ValueError):
        ba.TypeMap(["A", "A"])
    with pytest.raises(KeyError):
        type_map.id("D")


def test_copies_are_deep():
    frame = ba.Frame(2)
    frame.velocities = [1, 0, 0]
    frame.attributes["energy"] = 1.0
    frame.topology = ba.Topology(2, bonds=[[0, 1]])

    for duplicate in [frame.copy(), copy.copy(frame), copy.deepcopy(frame)]:
        duplicate.positions[0] = 5.0
        duplicate.velocities[0] = 5.0
        duplicate.attributes["energy"] = 2.0
        np.testing.assert_array_equal(frame.positions[0], [0, 0, 0])
        np.testing.assert_array_equal(frame.velocities[0], [1, 0, 0])
        assert frame.attributes["energy"] == 1.0
        np.testing.assert_array_equal(duplicate.topology.bonds, [[0, 1]])


def test_topology_must_match_the_frame():
    frame = ba.Frame(2)
    with pytest.raises(ValueError):
        frame.topology = ba.Topology(3)
    frame.topology = ba.Topology(2)
    frame.topology = None
    assert frame.topology is None
