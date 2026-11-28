import gc

import numpy as np
import pytest

import baggianalysis as ba


def test_empty_topology():
    topology = ba.Topology(3)
    assert topology.n_particles == 3
    assert topology.bonds.shape == (0, 2)
    assert topology.dihedrals.shape == (0, 4)
    assert topology.n_molecules == 3
    np.testing.assert_array_equal(topology.molecule_ids, [0, 1, 2])


def test_links_and_types():
    topology = ba.Topology(
        4,
        bonds=[[0, 1], [1, 2]],
        bond_types=["A", "B"],
        angles=[[0, 1, 2]],
        impropers=np.array([[0, 1, 2, 3]]),
    )
    np.testing.assert_array_equal(topology.bonds, [[0, 1], [1, 2]])
    np.testing.assert_array_equal(topology.bond_types, [0, 1])
    assert topology.bond_type_names == ["A", "B"]
    assert topology.angle_type_names == ["1"]  # the default link type
    np.testing.assert_array_equal(topology.impropers, [[0, 1, 2, 3]])
    assert topology.dihedrals.shape == (0, 4)


def test_arrays_are_read_only_and_keep_the_topology_alive():
    topology = ba.Topology(2, bonds=[[0, 1]])
    bonds = topology.bonds
    assert not bonds.flags.writeable
    with pytest.raises(ValueError):
        bonds[0, 0] = 1
    del topology
    gc.collect()
    np.testing.assert_array_equal(bonds, [[0, 1]])


@pytest.mark.parametrize(
    "kwargs",
    [
        dict(bonds=[[0, 3]]),  # index out of range
        dict(bonds=[[0, 1, 2]]),  # wrong arity
        dict(bonds=[[0, 1]], bond_types=["A", "B"]),  # wrong number of types
        dict(bond_types=["A"]),  # types without links
    ],
)
def test_invalid_topologies(kwargs):
    with pytest.raises(ValueError):
        ba.Topology(3, **kwargs)


def test_molecules():
    topology = ba.Topology(6, bonds=[[4, 2], [2, 5], [1, 3], [3, 3], [1, 3]])
    assert topology.n_molecules == 3
    np.testing.assert_array_equal(topology.molecule_ids, [0, 1, 2, 1, 2, 2])


def test_builder_from_scratch():
    builder = ba.Builder(ba.Box.orthorhombic([10, 10, 10]))
    a = builder.add_particle("A", [1, 0, 0])
    b = builder.add_particle("B", (2, 0, 0), id=10)
    c = builder.add_particle("A", np.array([3.0, 0, 0]))
    builder.add_bond(a, b)
    builder.add_angle(a, b, c, type="bent")
    builder.step = 5
    builder.attributes["comment"] = "built by hand"
    assert len(builder) == builder.N == 3
    assert builder.type_names == ["A", "B"]

    with pytest.raises(ValueError):
        builder.add_particle("A", [0, 0, 0], id=10)
    with pytest.raises(IndexError):
        builder.add_bond(a, 3)

    frame = builder.build()
    assert frame.N == 3
    np.testing.assert_array_equal(frame.ids, [0, 10, 11])
    assert [frame.type_map.name(t) for t in frame.types] == ["A", "B", "A"]
    np.testing.assert_array_equal(frame.positions[:, 0], [1, 2, 3])
    assert frame.box == ba.Box.orthorhombic([10, 10, 10])
    assert frame.step == 5
    assert frame.attributes["comment"] == "built by hand"
    np.testing.assert_array_equal(frame.topology.bonds, [[0, 1]])
    assert frame.topology.angle_type_names == ["bent"]
    assert frame.topology.n_molecules == 2


def test_builder_round_trip_with_removal():
    builder = ba.Builder()
    for i in range(5):
        builder.add_particle("B" if i % 2 else "A", [i, 0, 0])
    builder.add_bond(0, 1)
    builder.add_bond(1, 2)
    builder.add_bond(3, 4, type="other")
    builder.add_angle(0, 1, 2)
    frame = builder.build()
    frame.charges = [0, 0, 0, -1, 0]

    edit = ba.Builder.from_frame(frame)
    edit.remove_particles([2, 0])
    edited = edit.build()

    assert edited.N == 3
    np.testing.assert_array_equal(edited.ids, [1, 3, 4])
    np.testing.assert_array_equal(edited.positions[:, 0], [1, 3, 4])
    np.testing.assert_array_equal(edited.charges, [0, -1, 0])
    np.testing.assert_array_equal(edited.topology.bonds, [[1, 2]])
    assert edited.topology.bond_type_names[edited.topology.bond_types[0]] == "other"
    assert edited.topology.angles.shape == (0, 3)

    # the original frame is unchanged
    assert frame.N == 5
    assert frame.topology.bonds.shape == (3, 2)


def test_builder_removal_with_a_mask():
    frame = ba.Frame(4)
    frame.properties["keep"] = [1, 0, 1, 0]
    builder = ba.Builder.from_frame(frame)
    builder.remove_particles(frame.properties["keep"] == 0)
    np.testing.assert_array_equal(builder.build().ids, [0, 2])

    with pytest.raises(ValueError):
        builder.remove_particles([True, False, True])  # wrong mask length


def test_builder_does_not_change_the_frame_type_map():
    frame = ba.Frame(1, ba.TypeMap(["A"]))
    builder = ba.Builder.from_frame(frame)
    builder.add_particle("C", [0, 0, 0])
    assert "C" not in frame.type_map
    assert builder.build().type_map.names == ["A", "C"]
