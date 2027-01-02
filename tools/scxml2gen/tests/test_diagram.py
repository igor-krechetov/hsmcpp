"""PlantUML diagram: SWR_HSM_092, 200, 202."""
import re
import shutil
import subprocess

import pytest

RICH = ('<state id="A" initial="A1"><state id="A1"><transition event="GO" target="B" cond="ok is false">'
        '<script>moving</script></transition></state><state id="A2"/></state>'
        '<state id="B"><transition event="BACK" target="A"/><transition event="END" target="Fin"/></state>'
        '<final id="Fin"/>')


def test_92_diagram_is_wrapped_and_lists_states(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml(RICH, )
    assert text.startswith("@startuml") and text.rstrip().endswith("@enduml")
    for name in ("A", "B", "A1", "A2"):
        assert re.search(rf"^\s*state {name}$", text, re.M), name


def test_92_hierarchy_drawn_as_nested_state(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml(RICH)
    block = re.search(r"state A \{(.*?)\n\}", text, re.S).group(1)
    assert "state A1" in block and "state A2" in block
    assert "state B" not in block


def test_92_transitions_drawn(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml(RICH)
    assert "A1 --> B: GO" in text
    assert "B --> A: BACK" in text


def test_92_final_state_drawn_as_end_pseudostate(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml(RICH)
    assert "B --> [*]: END" in text
    assert "state Fin" not in text


def test_92_history_transitions_drawn(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml('<state id="P"><history id="H" type="deep"/><state id="C"/></state>'
                     '<state id="X"><transition event="BACK" target="H"/></state>')
    assert "X --> [H*]: BACK" in text


def test_92_history_default_transition_drawn(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml('<state id="P"><history id="H" type="shallow"><transition target="C"/></history>'
                     '<state id="C"/></state>')
    assert "[H] --> C" in text


def test_92_actions_and_callbacks_listed_in_state(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    text = tool.puml('<state id="A"><invoke srcexpr="chg"/><onentry><script>enter</script></onentry>'
                     '<onexit><script>leave</script></onexit></state>')
    for fragment in ("A : chg", "A : <on entry>", "A : - enter", "A : <on exit>", "A : - leave"):
        assert fragment in text


@pytest.mark.skipif(shutil.which("plantuml") is None, reason="plantuml is not installed")
def test_92_plantuml_renders_without_errors(tool):
    # lobster-trace: HSMCPP.SWR_HSM_092
    tool.puml(RICH + '<parallel id="P"><state id="P1"/><state id="P2"/></parallel>')
    proc = subprocess.run(["plantuml", "-checkonly", str(tool.out / "d.puml")], capture_output=True, text=True)
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert "error" not in (proc.stdout + proc.stderr).lower()


def test_200_transition_label(tool):
    # lobster-trace: HSMCPP.SWR_HSM_200
    text = tool.puml(RICH)
    assert "A1 --> B: GO\\n[ok is false]\\n<moving>" in text


def test_200_event_only_label(tool):
    # lobster-trace: HSMCPP.SWR_HSM_200
    text = tool.puml(RICH)
    assert re.search(r"^\s*B --> A: BACK$", text, re.M)


def test_200_entry_points_drawn_from_initial_pseudostate(tool):
    # lobster-trace: HSMCPP.SWR_HSM_200
    text = tool.puml('<state id="P"><initial><transition target="C1" event="EV" cond="ok is true"/>'
                     '<transition target="C2"/></initial><state id="C1"/><state id="C2"/></state>')
    assert "[*] --> C1 : EV [ok is true]" in text
    assert re.search(r"\[\*\] --> C2\s*$", text, re.M)


def test_202_parallel_regions_are_concurrent(tool):
    # lobster-trace: HSMCPP.SWR_HSM_202
    text = tool.puml('<parallel id="P"><state id="R1"><state id="R1a"/></state><state id="R2"/>'
                     '<state id="R3"/></parallel>')
    block = re.search(r"state P \{(.*)\n\}", text, re.S).group(1)
    assert len(re.findall(r"^\s*--\s*$", block, re.M)) == 2


def test_202_non_parallel_composite_has_no_region_separator(tool):
    # lobster-trace: HSMCPP.SWR_HSM_202
    text = tool.puml('<state id="S"><state id="S1"/><state id="S2"/></state>')
    assert not re.search(r"^\s*--\s*$", text, re.M)


@pytest.mark.skipif(shutil.which("plantuml") is None, reason="plantuml is not installed")
def test_202_parallel_diagram_renders_without_errors(tool):
    # lobster-trace: HSMCPP.SWR_HSM_202
    tool.puml('<parallel id="P"><state id="R1" initial="R1a"><state id="R1a"><transition event="GO" target="R1b"/></state>'
              '<state id="R1b"/></state><state id="R2"><transition event="X" target="R2"/></state></parallel>')
    proc = subprocess.run(["plantuml", "-checkonly", str(tool.out / "d.puml")], capture_output=True, text=True)
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert "error" not in (proc.stdout + proc.stderr).lower()
