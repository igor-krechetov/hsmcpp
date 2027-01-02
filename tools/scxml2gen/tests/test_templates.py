"""Template engine: SWR_HSM_193..196."""
import re

import pytest

from conftest import TEMPLATE_CPP, TEMPLATE_HPP

BODY = ('<state id="A"><transition event="E1" target="B"/></state>'
        '<state id="B"><transition event="E2" target="A"/></state>')


def expand(tool, hpp_text, cpp_text="x\n", body=BODY):
    hpp = tool.write("t.hpp.tpl", hpp_text)
    cpp = tool.write("t.cpp.tpl", cpp_text)
    res = tool.run("-code", "-s", tool.scxml(body, 'initial="A"'), "-c", "Gen", "-thpp", hpp, "-tcpp", cpp,
                   "-dhpp", tool.out / "o.hpp", "-dcpp", tool.out / "o.cpp")
    assert res.returncode == 0, res.output
    return (tool.out / "o.hpp").read_text()


def test_193_custom_templates_are_expanded(tool):
    # lobster-trace: HSMCPP.SWR_HSM_193
    hpp = tool.write("my.hpp", "// custom header for @CLASS_NAME@\n")
    cpp = tool.write("my.cpp", "// custom source for @CLASS_NAME@\n")
    res = tool.run("-code", "-s", tool.scxml(BODY, 'initial="A"'), "-c", "Gen", "-thpp", hpp, "-tcpp", cpp,
                   "-d", tool.out)
    assert res.returncode == 0, res.output
    assert res.read("GenBase.hpp") == "// custom header for GenBase\n"
    assert res.read("GenBase.cpp") == "// custom source for GenBase\n"


def test_193_default_templates_are_shipped():
    # lobster-trace: HSMCPP.SWR_HSM_193
    assert TEMPLATE_HPP.is_file() and TEMPLATE_CPP.is_file()


def test_194_at_variable_and_percent_variable(tool):
    # lobster-trace: HSMCPP.SWR_HSM_194
    out = expand(tool, "class @CLASS_NAME@; // %CLASS_NAME%; @CLASS_NAME@ again\n")
    assert out == "class GenBase; // GENBASE; GenBase again\n"


def test_194_list_variable_alone_on_line_expands_per_element(tool):
    # lobster-trace: HSMCPP.SWR_HSM_194
    out = expand(tool, "void f() {\n        @REGISTER_STATES@\n}\n")
    lines = out.splitlines()
    assert len(lines) == 4
    assert lines[1].startswith("        registerState<GenBase>(GenStates::")
    assert lines[2].startswith("        registerState<GenBase>(GenStates::")


def test_194_upper_case_list_variable_per_element(tool):
    # lobster-trace: HSMCPP.SWR_HSM_194
    out = expand(tool, "  %REGISTER_STATES%\n")
    assert out.splitlines()[0].startswith("  REGISTERSTATE<GENBASE>(GENSTATES::")


def test_194_list_variable_inside_text_is_concatenated(tool):
    # lobster-trace: HSMCPP.SWR_HSM_194
    out = expand(tool, "x @REGISTER_STATES@ y\n")
    assert out.count("\n") == 1
    assert out.startswith("x registerState<GenBase>(GenStates::") and out.endswith(" y\n")


def test_195_block_repeated_per_element(tool):
    # lobster-trace: HSMCPP.SWR_HSM_195
    out = expand(tool, "~~~BLOCK:ENUM_EVENTS_ITEM~~~\n  ev @ENUM_EVENTS_ITEM@ #@BLOCK_ITEM_INDEX@\n~~~BLOCK_END~~~\n")
    rows = re.findall(r"  ev (\w+) #(\d+)", out)
    assert sorted(name for name, _ in rows) == ["E1", "E2"]
    assert [int(i) for _, i in rows] == [0, 1]


def test_195_block_is_not_emitted_when_variable_is_empty(tool):
    # lobster-trace: HSMCPP.SWR_HSM_195
    out = expand(tool, "a\n~~~BLOCK:ENUM_TIMERS_ITEM~~~\n  timer\n~~~BLOCK_END~~~\nb\n")
    assert out == "a\nb\n"


@pytest.mark.xfail(strict=True, reason="SWR_HSM_195: BLOCK_ITEM_INDEX is incremented per template line, not per element")
def test_195_block_index_counts_elements_for_multi_line_blocks(tool):
    # lobster-trace: HSMCPP.SWR_HSM_195
    out = expand(tool, "~~~BLOCK:ENUM_STATES_ITEM~~~\n// state @ENUM_STATES_ITEM@\nconst @BLOCK_ITEM_INDEX@\n"
                       "~~~BLOCK_END~~~\n")
    assert re.findall(r"const (\d+)", out) == ["0", "1"]


_VARIABLES = ["CLASS_NAME", "ENUM_STATES", "ENUM_EVENTS", "ENUM_TIMERS", "ENUM_STATES_ITEM", "ENUM_EVENTS_ITEM",
              "ENUM_TIMERS_ITEM", "INITIAL_STATE", "HPP_FILE", "HSM_STATE_ACTIONS", "HSM_STATE_ENTERING_ACTIONS",
              "HSM_STATE_EXITING_ACTIONS", "HSM_TRANSITION_ACTIONS", "HSM_TRANSITION_CONDITIONS", "REGISTER_STATES",
              "REGISTER_SUBSTATES", "REGISTER_TRANSITIONS", "REGISTER_TIMERS", "REGISTER_ACTIONS"]


@pytest.mark.parametrize("name", [v for v in _VARIABLES if not v.endswith("_ITEM")])
def test_196_variable_is_supported(tool, name):
    # lobster-trace: HSMCPP.SWR_HSM_196
    out = expand(tool, f"[@{name}@]\n")
    assert f"@{name}@" not in out


@pytest.mark.parametrize("name", [v for v in _VARIABLES if v.endswith("_ITEM")])
def test_196_item_variable_is_supported_in_block(tool, name):
    # lobster-trace: HSMCPP.SWR_HSM_196
    out = expand(tool, f"~~~BLOCK:{name}~~~\n[@{name}@]\n~~~BLOCK_END~~~\n",
                 body=BODY.replace("<state id=\"A\">", '<state id="A"><onentry><script>start_timer(T1, 5, true)</script></onentry>', 1))
    assert f"@{name}@" not in out
    assert re.search(r"^\[\w+\]$", out, re.M)


def test_196_variable_values(tool):
    # lobster-trace: HSMCPP.SWR_HSM_196
    out = expand(tool, "@CLASS_NAME@|@ENUM_STATES@|@ENUM_EVENTS@|@ENUM_TIMERS@|@INITIAL_STATE@|@HPP_FILE@\n")
    assert out == "GenBase|GenStates|GenEvents|GenTimers|A|o.hpp\n"


def test_196_list_variable_values(tool):
    # lobster-trace: HSMCPP.SWR_HSM_196
    out = expand(tool, "~~~BLOCK:ENUM_STATES_ITEM~~~\ns:@ENUM_STATES_ITEM@\n~~~BLOCK_END~~~\n"
                       "~~~BLOCK:ENUM_EVENTS_ITEM~~~\ne:@ENUM_EVENTS_ITEM@\n~~~BLOCK_END~~~\n"
                       "@REGISTER_TRANSITIONS@\n")
    assert {"s:A", "s:B", "e:E1", "e:E2"} <= set(out.splitlines())
    assert "registerTransition(GenStates::A, GenStates::B, GenEvents::E1);" in out
