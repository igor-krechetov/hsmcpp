"""SCXML input parsing and composition: SWR_HSM_087, 088, 116..118, 197..199, 210, 211."""
import pytest

import scxml2gen
from conftest import scxml_doc

XI = 'xmlns:xi="http://www.w3.org/2001/XInclude"'


def find(states, state_id):
    for state in states:
        if state["id"] == state_id:
            return state
        found = find(state.get("states", []), state_id)
        if found:
            return found
    return None


def test_87_parse_states_transitions_parallel_history(tool):
    # lobster-trace: HSMCPP.SWR_HSM_087
    path = tool.scxml('<state id="A"><transition event="GO" target="B"/></state>'
                      '<state id="B"><history id="H" type="deep"/><state id="B1"/></state>'
                      '<parallel id="P"><state id="P1"/><state id="P2"/></parallel>')
    hsm = scxml2gen.parseScxml(str(path))
    assert [s["id"] for s in hsm] == ["A", "B", "P"]
    assert hsm[0]["transitions"][0]["target"] == "B"
    assert find(hsm, "H")["type"] == scxml2gen.STATETYPE_HISTORY
    assert [s["id"] for s in find(hsm, "P")["states"]] == ["P1", "P2"]


def test_87_document_without_scxml_root_rejected(tool):
    # lobster-trace: HSMCPP.SWR_HSM_087
    path = tool.write("other.xml", '<?xml version="1.0"?><html/>')
    res = tool.code(path)
    assert res.returncode != 0
    assert "ERROR" in res.output


def test_87_namespace_is_optional(tool):
    # lobster-trace: HSMCPP.SWR_HSM_087
    path = tool.write("plain.scxml", '<scxml><state id="A"/></scxml>')
    assert [s["id"] for s in scxml2gen.parseScxml(str(path))] == ["A"]


def test_88_multiple_source_files_compose_one_machine(tool):
    # lobster-trace: HSMCPP.SWR_HSM_088
    tool.write("one.scxml", scxml_doc('<state id="X1"/>'))
    tool.write("two.scxml", scxml_doc('<state id="X2"/>'))
    hpp, cpp = tool.generate(f'<state id="A" src="one.scxml"/>'
                             f'<state id="B" {XI}><xi:include href="two.scxml"/></state>')
    for name in ("A", "A__X1", "B", "B__X2"):
        assert f"constexpr hsmcpp::StateID_t {name} =" in hpp
        assert f"GenStates::{name}" in cpp


def test_116_supported_constructs(tool):
    # lobster-trace: HSMCPP.SWR_HSM_116
    hpp, cpp = tool.generate(
        '<state id="S" initial="S1">'
        '<onentry><script>enterS</script></onentry><onexit><script>exitS</script></onexit>'
        '<state id="S1"><transition event="E" cond="guard is false" target="S2" type="internal"/></state>'
        '<state id="S2"><transition event="E2" target="S2" type="internal"/></state>'
        '<history id="H" type="shallow"/>'
        '<final id="Fin"/></state>'
        '<parallel id="P"><state id="P1"/></parallel>', attrs='initial="S"')
    assert "registerState<GenBase>(GenStates::S," in cpp
    assert "registerFinalState<GenBase>(GenStates::Fin," in cpp
    assert "registerHistory(GenStates::S, GenStates::H, hsmcpp::HistoryType::SHALLOW" in cpp
    assert "registerSelfTransition(GenStates::S2, GenEvents::E2, hsmcpp::TransitionType::INTERNAL_TRANSITION)" in cpp
    assert "registerSubstateEntryPoint(GenStates::S, GenStates::S1)" in cpp
    assert "GenStates::P1" in cpp


_BASE = '<state id="A"><transition event="GO" target="B"/></state><state id="B"/>'
_IGNORED = ('<datamodel><data id="x" expr="1"/></datamodel>'
            '<state id="A">'
            '<datamodel><data id="y"/></datamodel>'
            '<onentry><raise event="r"/><log expr="1"/><if cond="true"><assign location="x" expr="2"/>'
            '<elseif cond="false"/><else/></if><foreach array="a" item="i" index="n"/></onentry>'
            '<onexit><send event="e"/><cancel sendid="s"/></onexit>'
            '<invoke type="x" typeexpr="y"><param name="p"/><content/><finalize/></invoke>'
            '<transition event="GO" target="B"><send event="e"/></transition></state>'
            '<state id="B"><final id="Z"><donedata><content/></donedata></final></state>')
_BASE_WITH_FINAL = '<state id="A"><transition event="GO" target="B"/></state><state id="B"><final id="Z"/></state>'


def test_117_ignored_constructs_do_not_change_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_117
    expected = tool.generate(_BASE_WITH_FINAL)
    res = tool.code(tool.scxml(_IGNORED, name="ign.scxml"), "Gen")
    assert res.returncode == 0, res.output
    assert (res.read("GenBase.hpp"), res.read("GenBase.cpp")) == expected


def test_118_script_invoke_and_src_have_callback_meaning(tool, tmp_path):
    # lobster-trace: HSMCPP.SWR_HSM_118
    tool.write("sub.scxml", scxml_doc('<state id="S1"/>'))
    hpp, cpp = tool.generate(
        '<state id="A" src="sub.scxml"><invoke srcexpr="changed"/>'
        '<onentry><script>entering</script></onentry><onexit><script>exiting</script></onexit>'
        '<transition event="E" target="A"><script>moving</script></transition></state>')
    assert "virtual void changed(const hsmcpp::VariantVector_t& args) = 0;" in hpp
    assert "virtual bool entering(const hsmcpp::VariantVector_t& args) = 0;" in hpp
    assert "virtual bool exiting() = 0;" in hpp
    assert "virtual void moving(const hsmcpp::VariantVector_t& args) = 0;" in hpp
    assert "A__S1" in cpp


def _compose(tool, sub_body, sub_attrs=""):
    tool.write("sub.scxml", scxml_doc(sub_body, sub_attrs))
    return tool.generate('<state id="Host" src="sub.scxml"/>', attrs='initial="Host"')


_SUB = ('<state id="S1"><transition event="NEXT" target="S2"/></state>'
        '<state id="S2"><transition event="BACK" target="S1"/></state>')


def test_197_src_children_are_prefixed(tool):
    # lobster-trace: HSMCPP.SWR_HSM_197
    hpp, cpp = _compose(tool, _SUB)
    assert "registerSubstateEntryPoint(GenStates::Host, GenStates::Host__S1)" in cpp  # first state is the default
    assert "registerSubstate(GenStates::Host, GenStates::Host__S2)" in cpp
    assert "registerTransition(GenStates::Host__S1, GenStates::Host__S2, GenEvents::NEXT)" in cpp
    assert "registerTransition(GenStates::Host__S2, GenStates::Host__S1, GenEvents::BACK)" in cpp


def test_197_initial_of_referenced_file_is_initial_of_state(tool):
    # lobster-trace: HSMCPP.SWR_HSM_197
    _, cpp = _compose(tool, _SUB, 'initial="S2"')
    assert "registerSubstateEntryPoint(GenStates::Host, GenStates::Host__S2)" in cpp
    assert "registerSubstateEntryPoint(GenStates::Host, GenStates::Host__S1)" not in cpp


def test_198_xinclude_only_child_is_prefixed(tool):
    # lobster-trace: HSMCPP.SWR_HSM_198
    tool.write("sub.scxml", scxml_doc(_SUB))
    res = tool.code(tool.scxml(f'<state id="Host" {XI}><xi:include href="sub.scxml"/></state>', 'initial="Host"'))
    assert res.returncode == 0, res.output
    cpp = res.read("GenBase.cpp")
    assert "registerSubstateEntryPoint(GenStates::Host, GenStates::Host__S1)" in cpp
    assert "WARNING" not in res.output


def test_198_xinclude_next_to_other_states_not_prefixed_with_warning(tool):
    # lobster-trace: HSMCPP.SWR_HSM_198
    tool.write("sub.scxml", scxml_doc(_SUB))
    res = tool.code(tool.scxml(f'<state id="Host" {XI}><state id="Own"/><xi:include href="sub.scxml"/></state>',
                               'initial="Host"'))
    assert res.returncode == 0, res.output
    cpp = res.read("GenBase.cpp")
    assert "registerSubstateEntryPoint(GenStates::Host, GenStates::S1)" in cpp  # initial state of the included file
    assert "Host__S1" not in cpp
    assert "WARNING" in res.output


def test_198_xinclude_directly_under_root_inserted_without_prefix(tool):
    # lobster-trace: HSMCPP.SWR_HSM_198
    tool.write("sub.scxml", scxml_doc(_SUB))
    res = tool.code(tool.scxml(f'<state id="Own"/><xi:include href="sub.scxml"/>', XI + ' initial="Own"'))
    assert res.returncode == 0, res.output
    assert "Traceback" not in res.output
    hpp = res.read("GenBase.hpp")
    assert "S1" in hpp and "Own" in hpp and "__" not in hpp


def test_199_paths_resolve_relative_to_containing_file(tool):
    # lobster-trace: HSMCPP.SWR_HSM_199
    # the tool runs in tool.tmp, the model lives two levels below it
    tool.write("deep/inner/leaf.scxml", scxml_doc('<state id="Leaf"/>'))
    tool.write("deep/mid.scxml", scxml_doc('<state id="Mid" src="inner/leaf.scxml"/>'))
    tool.write("deep/top.scxml", scxml_doc(f'<state id="Top" src="mid.scxml"/>'
                                           f'<state id="Other" {XI}><xi:include href="inner/leaf.scxml"/></state>'))
    res = tool.code(tool.tmp / "deep" / "top.scxml")
    assert res.returncode == 0, res.output
    hpp = res.read("GenBase.hpp")
    for name in ("Top__Mid__Leaf", "Other__Leaf"):
        assert f"constexpr hsmcpp::StateID_t {name} =" in hpp


@pytest.mark.parametrize("script,action,args", [
    ("start_timer(T1, 1000, true)", "start_timer", ["T1", " 1000", " true"]),
    ("stop_timer(T1)", "stop_timer", ["T1"]),
    ("restart_timer(T1)", "restart_timer", ["T1"]),
    ("transition(EV1, a1, a2)", "transition", ["EV1", " a1", " a2"]),
])
def test_210_declarative_action_forms(script, action, args):
    # lobster-trace: HSMCPP.SWR_HSM_210
    assert scxml2gen.isStateActionDefinition(script) == (True, action, args)


@pytest.mark.parametrize("script", ["start_timer", "doSomething", "start_timer(T1", "stop_timer T1", "transition_x(a)"])
def test_210_other_script_text_is_callback(script):
    # lobster-trace: HSMCPP.SWR_HSM_210
    assert scxml2gen.isStateActionDefinition(script)[0] is False


def test_210_actions_registered_and_callbacks_declared(tool):
    # lobster-trace: HSMCPP.SWR_HSM_210
    hpp, cpp = tool.generate('<state id="A"><onentry><script>start_timer(T1, 50, false)</script>'
                             '<script>plainCallback</script></onentry>'
                             '<onexit><script>stop_timer(T1)</script></onexit></state>')
    assert "virtual bool plainCallback(" in hpp
    assert "virtual bool start_timer" not in hpp
    assert "StateAction::START_TIMER" in cpp and "StateAction::STOP_TIMER" in cpp


def test_211_final_event_is_completion_event(tool):
    # lobster-trace: HSMCPP.SWR_HSM_211
    _, cpp = tool.generate('<state id="A"/><final id="Done" event="FINISHED"/>')
    assert "registerFinalState<GenBase>(GenStates::Done, GenEvents::FINISHED" in cpp


def test_211_final_without_event_has_no_completion_event(tool):
    # lobster-trace: HSMCPP.SWR_HSM_211
    _, cpp = tool.generate('<state id="A"/><final id="Done"/>')
    assert "registerFinalState<GenBase>(GenStates::Done, hsmcpp::INVALID_HSM_EVENT_ID" in cpp


def _deps(tool, path):
    res = tool.run("-code", "-print_deps", "-s", path)
    assert res.returncode == 0, res.output
    return [line for line in res.stdout.splitlines() if line]


def test_207_print_deps_lists_transitive_includes(tool):
    # lobster-trace: HSMCPP.SWR_HSM_207
    tool.write("a/leaf.scxml", scxml_doc('<state id="Leaf"/>'))
    tool.write("a/mid.scxml", scxml_doc('<state id="Mid" src="leaf.scxml"/>'))
    top = tool.scxml(f'<state id="T" src="a/mid.scxml"/><state id="X" {XI}><xi:include href="a/leaf.scxml"/></state>')
    assert _deps(tool, top) == [str(tool.tmp / "a/mid.scxml"), str(tool.tmp / "a/leaf.scxml")]
    assert not list(tool.out.iterdir())  # nothing is generated


def test_207_print_deps_handles_cycles_missing_files_and_invoke_src(tool):
    # lobster-trace: HSMCPP.SWR_HSM_207
    tool.write("b.scxml", scxml_doc('<state id="B" src="model.scxml"/>'))
    top = tool.scxml('<state id="A" src="b.scxml"><invoke src="not_an_include.scxml"/></state>'
                     '<state id="M" src="missing.scxml"/>')
    assert _deps(tool, top) == [str(tool.tmp / "b.scxml")]


def test_207_print_deps_without_includes_prints_nothing(tool):
    # lobster-trace: HSMCPP.SWR_HSM_207
    assert _deps(tool, tool.scxml('<state id="A"/>')) == []
