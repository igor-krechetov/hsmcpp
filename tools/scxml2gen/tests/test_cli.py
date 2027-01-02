"""Command-line interface: SWR_HSM_162..166, 168, 170."""
import os
import subprocess
import sys

import pytest

from conftest import TEMPLATE_CPP, TEMPLATE_HPP, TOOL

BODY = '<state id="A"><transition event="GO" target="B"/></state><state id="B"/>'


def test_162_no_mode_rejected(tool):
    # lobster-trace: HSMCPP.SWR_HSM_162
    res = tool.run("-s", tool.scxml(BODY))
    assert res.returncode != 0
    assert "error" in res.output.lower()


def test_162_both_modes_rejected(tool):
    # lobster-trace: HSMCPP.SWR_HSM_162
    res = tool.run("-code", "-plantuml", "-s", tool.scxml(BODY), "-o", tool.out / "d.puml")
    assert res.returncode != 0
    assert "error" in res.output.lower()


def test_162_each_mode_alone_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_162
    src = tool.scxml(BODY)
    assert tool.code(src).returncode == 0
    assert tool.diagram(src).returncode == 0


def _code_args(tool, **skip):
    args = {"-s": tool.scxml(BODY), "-c": "Gen", "-thpp": TEMPLATE_HPP, "-tcpp": TEMPLATE_CPP,
            "-d": tool.out}
    for key in skip:
        del args["-" + key]
    return ["-code"] + [x for kv in args.items() for x in kv]


@pytest.mark.parametrize("missing", ["s", "c", "thpp", "tcpp"])
def test_163_required_argument_missing(tool, missing):
    # lobster-trace: HSMCPP.SWR_HSM_163
    res = tool.run(*_code_args(tool, **{missing: 1}))
    assert res.returncode != 0
    assert "error" in res.output.lower()


def test_163_no_output_location_rejected(tool):
    # lobster-trace: HSMCPP.SWR_HSM_163
    res = tool.run(*_code_args(tool, d=1))
    assert res.returncode != 0
    assert not list(tool.out.iterdir())


@pytest.mark.parametrize("opt", ["-dhpp", "-dcpp"])
def test_163_only_one_explicit_path_rejected(tool, opt):
    # lobster-trace: HSMCPP.SWR_HSM_163
    res = tool.run(*_code_args(tool, d=1), opt, tool.out / "x.out")
    assert res.returncode != 0
    assert not list(tool.out.iterdir())


def test_163_explicit_paths_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_163
    res = tool.run(*_code_args(tool, d=1), "-dhpp", tool.out / "a.h", "-dcpp", tool.out / "b.c")
    assert res.returncode == 0, res.output
    assert (tool.out / "a.h").exists() and (tool.out / "b.c").exists()


def test_164_default_suffix_and_file_names(tool):
    # lobster-trace: HSMCPP.SWR_HSM_164
    res = tool.code(tool.scxml(BODY), "My")
    assert res.returncode == 0, res.output
    assert "class MyBase:" in res.read("MyBase.hpp")
    assert (tool.out / "MyBase.cpp").exists()


def test_164_suffix_override(tool):
    # lobster-trace: HSMCPP.SWR_HSM_164
    res = tool.code(tool.scxml(BODY), "My", "-cs", "Impl")
    assert res.returncode == 0, res.output
    assert "class MyImpl:" in res.read("MyImpl.hpp")
    assert (tool.out / "MyImpl.cpp").exists()
    assert not (tool.out / "MyBase.hpp").exists()


def test_165_output_path_required(tool):
    # lobster-trace: HSMCPP.SWR_HSM_165
    res = tool.run("-plantuml", "-s", tool.scxml(BODY))
    assert res.returncode != 0
    assert "error" in res.output.lower()


def test_165_left_to_right_option(tool):
    # lobster-trace: HSMCPP.SWR_HSM_165
    src = tool.scxml(BODY)
    assert "left to right direction" not in tool.puml(BODY)
    assert tool.diagram(src, "-l2r").returncode == 0
    assert "left to right direction" in (tool.out / "d.puml").read_text()
    assert tool.diagram(src, "-left2right").returncode == 0
    assert "left to right direction" in (tool.out / "d.puml").read_text()


def test_166_success_exit_zero(tool):
    # lobster-trace: HSMCPP.SWR_HSM_166
    assert tool.code(tool.scxml(BODY)).returncode == 0
    assert tool.diagram(tool.scxml(BODY)).returncode == 0


@pytest.mark.parametrize("body", [
    '<state id="A"><transition event="GO" target="B"/></state><state id="1bad"/>',
    '<state id="A"><onentry><script>bad-name</script></onentry></state>',
])
def test_166_model_error_exit_nonzero(tool, body):
    # lobster-trace: HSMCPP.SWR_HSM_166
    assert tool.code(tool.scxml(body)).returncode != 0
    assert tool.diagram(tool.scxml(body)).returncode != 0


def test_166_errors_do_not_depend_on_the_site_module(tool):
    # lobster-trace: HSMCPP.SWR_HSM_166
    # the exit builtin only exists when the site module is loaded (python -S, embedded interpreters)
    for body in ('<state id="1bad"/>', '<state id="A"><transition event="E" target="Nowhere"/></state>'):
        src = tool.scxml(body)
        proc = subprocess.run([sys.executable, "-S", str(TOOL), "-code", "-s", str(src), "-c", "Gen",
                               "-thpp", str(TEMPLATE_HPP), "-tcpp", str(TEMPLATE_CPP), "-d", str(tool.out)],
                              capture_output=True, text=True)
        assert proc.returncode == 3
        assert "Traceback" not in proc.stderr


def test_166_missing_input_exit_nonzero(tool):
    # lobster-trace: HSMCPP.SWR_HSM_166
    assert tool.code(tool.tmp / "nope.scxml").returncode != 0


def test_166_template_error_exit_nonzero(tool):
    # lobster-trace: HSMCPP.SWR_HSM_166
    tpl = tool.write("bad.tpl", "~~~BLOCK:NO_SUCH_VARIABLE~~~\nx\n~~~BLOCK_END~~~\n")
    res = tool.run("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", tpl, "-tcpp", tpl,
                   "-d", tool.out)
    assert res.returncode != 0


def test_167_error_message_form_and_location(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    src = tool.scxml('<state id="1bad"/>')
    res = tool.code(src)
    assert res.returncode != 0
    assert "ERROR" in res.output
    assert "1bad" in res.output


def test_167_unreadable_input_reported_as_error(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    res = tool.code(tool.tmp / "nope.scxml")
    assert "ERROR" in res.output
    assert "nope.scxml" in res.output
    assert "Traceback" not in res.output


def test_167_malformed_xml_reported_as_error(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    src = tool.write("broken.scxml", "<scxml><state id='A'></scxml>")
    res = tool.code(src)
    assert res.returncode != 0
    assert "Traceback" not in res.output
    assert "ERROR" in res.output
    assert "broken.scxml" in res.output


def test_167_warning_message_form(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    res = tool.code(tool.scxml('<state id="A"><transition target="A"/></state>'))
    assert res.returncode == 0
    assert "WARNING" in res.output


def test_168_model_error_leaves_no_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    res = tool.code(tool.scxml('<state id="1bad"/>'))
    assert res.returncode != 0
    assert not list(tool.out.iterdir())


def test_168_model_error_keeps_existing_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    (tool.out / "GenBase.hpp").write_text("OLD HPP")
    (tool.out / "GenBase.cpp").write_text("OLD CPP")
    res = tool.code(tool.scxml('<state id="1bad"/>'))
    assert res.returncode != 0
    assert (tool.out / "GenBase.hpp").read_text() == "OLD HPP"
    assert (tool.out / "GenBase.cpp").read_text() == "OLD CPP"


def test_168_template_error_leaves_no_partial_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    bad = tool.write("bad.tpl", "head\n~~~BLOCK:NO_SUCH_VARIABLE~~~\nx\n~~~BLOCK_END~~~\n")
    (tool.out / "GenBase.cpp").write_text("OLD CPP")
    res = tool.run("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", TEMPLATE_HPP,
                   "-tcpp", bad, "-d", tool.out)
    assert res.returncode != 0
    assert (tool.out / "GenBase.cpp").read_text() == "OLD CPP"
    assert not (tool.out / "GenBase.hpp").exists()


_MANY = "".join(f'<state id="S{i}"><transition event="EV_{i}" target="S{(i + 1) % 12}">'
                f'<script>cb{i}</script></transition>'
                f'<onentry><script>enter{i}</script></onentry></state>' for i in range(12))


def test_170_same_seed_is_reproducible(tool):
    # lobster-trace: HSMCPP.SWR_HSM_170
    src = tool.scxml(_MANY, 'initial="S0"')
    tool.code(src, env={"PYTHONHASHSEED": "7"})
    first = tool.tree()
    tool.code(src, env={"PYTHONHASHSEED": "7"})
    assert tool.tree() == first


def test_170_output_independent_of_hash_seed(tool):
    # lobster-trace: HSMCPP.SWR_HSM_170
    src = tool.scxml(_MANY, 'initial="S0"')
    outputs = set()
    for seed in ("1", "2", "3"):
        res = tool.code(src, env={"PYTHONHASHSEED": seed})
        assert res.returncode == 0, res.output
        outputs.add((res.read("GenBase.hpp"), res.read("GenBase.cpp")))
    assert len(outputs) == 1


def test_167_unreadable_file_reported_as_error(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    src = tool.scxml(BODY, name="locked.scxml")
    src.chmod(0)
    try:
        try:
            if src.read_bytes() is not None:  # running as root: permissions do not apply
                pytest.skip("file is readable despite mode 000")
        except PermissionError:
            pass
        res = tool.code(src)
        assert res.returncode != 0
        assert "ERROR" in res.output and "locked.scxml" in res.output
        assert "Traceback" not in res.output
    finally:
        src.chmod(0o644)  # keep the build dir readable for CI artifact upload


def test_167_malformed_included_file_names_the_include(tool):
    # lobster-trace: HSMCPP.SWR_HSM_167
    tool.write("broken.scxml", "<scxml><state></scxml>")
    res = tool.code(tool.scxml('<state id="A" src="broken.scxml"/>'))
    assert res.returncode != 0
    assert "ERROR" in res.output and "broken.scxml" in res.output
    assert "Traceback" not in res.output


def test_168_write_failure_leaves_no_partial_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    (tool.out / "GenBase.hpp").write_text("OLD HPP")
    res = tool.run("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", TEMPLATE_HPP, "-tcpp", TEMPLATE_CPP,
                   "-dhpp", tool.out / "GenBase.hpp", "-dcpp", tool.out / "missing_dir" / "GenBase.cpp")
    assert res.returncode != 0
    assert "ERROR" in res.output and "Traceback" not in res.output
    assert sorted(p.name for p in tool.out.iterdir()) == ["GenBase.hpp"]
    assert (tool.out / "GenBase.hpp").read_text() == "OLD HPP"


def test_168_output_files_have_regular_permissions(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    assert tool.code(tool.scxml(BODY)).returncode == 0
    mask = os.umask(0)
    os.umask(mask)
    assert (tool.out / "GenBase.cpp").stat().st_mode & 0o777 == 0o666 & ~mask


def test_168_successful_run_leaves_no_temporary_files(tool):
    # lobster-trace: HSMCPP.SWR_HSM_168
    assert tool.code(tool.scxml(BODY)).returncode == 0
    assert sorted(p.name for p in tool.out.iterdir()) == ["GenBase.cpp", "GenBase.hpp"]


def _main(*argv):
    """Call scxml2gen.main() in-process; returns the exit status (0 when it returns normally)."""
    import scxml2gen
    try:
        scxml2gen.main([str(a) for a in argv])
    except SystemExit as e:
        return e.code if e.code is not None else 0
    return 0


def test_162_main_rejects_no_mode_and_both_modes(tool):
    # lobster-trace: HSMCPP.SWR_HSM_162
    src = tool.scxml(BODY)
    assert _main("-s", src) != 0
    assert _main("-code", "-plantuml", "-s", src) != 0


def test_162_main_plantuml_mode(tool):
    # lobster-trace: HSMCPP.SWR_HSM_162
    assert _main("-plantuml", "-s", tool.scxml(BODY), "-o", tool.out / "d.puml") == 0
    assert (tool.out / "d.puml").exists()


def test_163_main_code_mode_with_output_directory(tool):
    # lobster-trace: HSMCPP.SWR_HSM_163
    assert _main("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", TEMPLATE_HPP, "-tcpp", TEMPLATE_CPP,
                 "-d", tool.out) == 0
    assert (tool.out / "GenBase.hpp").exists() and (tool.out / "GenBase.cpp").exists()


def test_163_main_code_mode_with_explicit_paths(tool):
    # lobster-trace: HSMCPP.SWR_HSM_163
    assert _main("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", TEMPLATE_HPP, "-tcpp", TEMPLATE_CPP,
                 "-dhpp", tool.out / "a.hpp", "-dcpp", tool.out / "a.cpp") == 0
    assert (tool.out / "a.hpp").exists() and (tool.out / "a.cpp").exists()


@pytest.mark.parametrize("extra", [
    [],                                   # no output location
    ["-dhpp", "x.hpp"],                   # only one explicit path
    ["-dcpp", "x.cpp"],
])
def test_163_main_rejects_incomplete_output_location(tool, extra):
    # lobster-trace: HSMCPP.SWR_HSM_163
    assert _main("-code", "-s", tool.scxml(BODY), "-c", "Gen", "-thpp", TEMPLATE_HPP, "-tcpp", TEMPLATE_CPP, *extra) != 0


def test_163_main_rejects_missing_class_name_and_templates(tool):
    # lobster-trace: HSMCPP.SWR_HSM_163
    src = tool.scxml(BODY)
    assert _main("-code", "-s", src, "-thpp", TEMPLATE_HPP, "-tcpp", TEMPLATE_CPP, "-d", tool.out) != 0
    assert _main("-code", "-s", src, "-c", "Gen", "-tcpp", TEMPLATE_CPP, "-d", tool.out) != 0
    assert _main("-code", "-s", src, "-c", "Gen", "-thpp", TEMPLATE_HPP, "-d", tool.out) != 0
