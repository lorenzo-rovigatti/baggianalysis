import baggianalysis as ba


def test_version_is_a_string():
    assert isinstance(ba.__version__, str)
    assert ba.__version__


def test_core_module_is_compiled():
    from baggianalysis import _core

    assert _core.__file__.endswith((".so", ".pyd"))


def test_logging_modes(tmp_path):
    log_file = tmp_path / "ba_log.txt"

    ba.set_logging_mode(ba.LogMode.FILE, str(log_file))
    assert ba.logging_mode() == ba.LogMode.FILE
    assert log_file.exists()

    ba.set_logging_mode(ba.LogMode.SILENT)
    assert ba.logging_mode() == ba.LogMode.SILENT


def test_file_path_is_optional():
    ba.set_logging_mode(ba.LogMode.SILENT)
    ba.set_logging_mode(mode=ba.LogMode.STDERR)
    assert ba.logging_mode() == ba.LogMode.STDERR
    ba.set_logging_mode(ba.LogMode.SILENT)
