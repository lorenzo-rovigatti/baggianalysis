import numpy as np
import pytest

import baggianalysis as ba


def test_unset_box():
    box = ba.Box()
    assert not box.is_set
    assert box.volume == 0.0
    assert repr(box) == "Box()"


def test_orthorhombic_box():
    box = ba.Box.orthorhombic([2, 3, 4], origin=(-1, 0, 0))
    assert box.is_set
    assert box.is_orthorhombic
    np.testing.assert_array_equal(box.lengths, [2, 3, 4])
    np.testing.assert_array_equal(box.origin, [-1, 0, 0])
    np.testing.assert_array_equal(box.matrix, np.diag([2.0, 3.0, 4.0]))
    assert box.volume == pytest.approx(24.0)


def test_box_from_matrix():
    box = ba.Box(np.diag([2.0, 3.0, 4.0]))
    assert box == ba.Box.orthorhombic([2, 3, 4])
    assert box != ba.Box.orthorhombic([2, 3, 4], origin=[1, 0, 0])


@pytest.mark.parametrize(
    "matrix",
    [
        [[1, 0.5, 0], [0, 1, 0], [0, 0, 1]],  # not orthorhombic
        np.diag([1.0, 0.0, 1.0]),  # zero-length edge
        np.eye(2),  # wrong shape
    ],
)
def test_invalid_boxes(matrix):
    with pytest.raises(ValueError):
        ba.Box(matrix)


def test_vectors_must_have_three_components():
    with pytest.raises(TypeError):
        ba.Box.orthorhombic([1, 2])
    with pytest.raises(TypeError):
        ba.Box.orthorhombic("abc")


def test_minimum_image_matches_numpy():
    rng = np.random.default_rng(42)
    lengths = np.array([5.0, 7.0, 11.0])
    box = ba.Box.orthorhombic(lengths)
    deltas = rng.uniform(-30, 30, size=(100, 3))

    expected = deltas - np.round(deltas / lengths) * lengths
    np.testing.assert_allclose(box.minimum_image(deltas), expected)
    np.testing.assert_allclose(box.minimum_image(deltas[0]), expected[0])
    assert box.minimum_image(deltas.reshape(10, 10, 3)).shape == (10, 10, 3)


def test_wrap_respects_the_origin():
    rng = np.random.default_rng(1)
    lengths = np.array([5.0, 7.0, 11.0])
    origin = -lengths / 2
    box = ba.Box.orthorhombic(lengths, origin=origin)
    positions = rng.uniform(-30, 30, size=(100, 3))

    wrapped = box.wrap(positions)
    assert np.all(wrapped >= origin)
    assert np.all(wrapped < origin + lengths)
    # wrapping moves particles by whole box lengths
    shifts = (wrapped - positions) / lengths
    np.testing.assert_allclose(shifts, np.round(shifts), atol=1e-12)


def test_minimum_image_rejects_bad_shapes():
    box = ba.Box.orthorhombic([1, 1, 1])
    with pytest.raises(ValueError):
        box.minimum_image(np.zeros((4, 2)))
