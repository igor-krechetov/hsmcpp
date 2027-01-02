"""Generated C++ content: SWR_HSM_180..192."""
import re

import pytest


def test_180_all_states_registered_final_as_final(tool):
    # lobster-trace: HSMCPP.SWR_HSM_180
    _, cpp = tool.generate('<state id="A"><state id="A1"/></state><parallel id="P"><state id="P1"/></parallel>'
                           '<final id="Fin"/>', attrs='initial="A"')
    for name in ("A", "A1", "P", "P1"):
        assert f"registerState<GenBase>(GenStates::{name}" in cpp
    assert "registerFinalState<GenBase>(GenStates::Fin," in cpp
    assert "registerState<GenBase>(GenStates::Fin" not in cpp


def test_181_children_registered_as_substates(tool):
    # lobster-trace: HSMCPP.SWR_HSM_181
    _, cpp = tool.generate('<state id="A"><state id="A1"><state id="A11"/></state><state id="A2"/></state>'
                           '<parallel id="P"><state id="P1"/></parallel>', attrs='initial="A"')
    for parent, child in (("A", "A1"), ("A", "A2"), ("A1", "A11"), ("P", "P1")):
        assert re.search(rf"registerSubstate(EntryPoint)?\(GenStates::{parent}, GenStates::{child}\b", cpp), (parent, child)
    assert "registerSubstate(GenStates::A, GenStates::A11" not in cpp


def test_182_initial_state_is_unconditional_entry_point(tool):
    # lobster-trace: HSMCPP.SWR_HSM_182
    _, cpp = tool.generate('<state id="A" initial="A2"><state id="A1"/><state id="A2"/></state>', attrs='initial="A"')
    assert "(void)registerSubstateEntryPoint(GenStates::A, GenStates::A2);" in cpp
    assert "(void)registerSubstate(GenStates::A, GenStates::A1);" in cpp


def test_182_initial_transition_with_event_and_guard(tool):
    # lobster-trace: HSMCPP.SWR_HSM_182
    _, cpp = tool.generate('<state id="A"><initial><transition target="A1" event="EV1" cond="ok is true"/>'
                           '<transition target="A2" event="EV2"/></initial>'
                           '<state id="A1"/><state id="A2"/></state>', attrs='initial="A"')
    assert re.search(r"registerSubstateEntryPoint\(GenStates::A, GenStates::A1, GenEvents::EV1, this, "
                     r"static_cast<GenBaseTransitionConditionCallbackPtr_t>\(&GenBase::ok\), true\)", cpp)
    assert "registerSubstateEntryPoint(GenStates::A, GenStates::A2, GenEvents::EV2)" in cpp


def test_182_parallel_children_are_entry_points(tool):
    # lobster-trace: HSMCPP.SWR_HSM_182
    _, cpp = tool.generate('<parallel id="P"><state id="P1"/><state id="P2"/></parallel>', attrs='initial="P"')
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::P1)" in cpp
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::P2)" in cpp


def test_183_transition_with_guard_and_callback(tool):
    # lobster-trace: HSMCPP.SWR_HSM_183
    _, cpp = tool.generate('<state id="A"><transition event="GO" target="B" cond="ok is false">'
                           '<script>moving</script></transition></state><state id="B"/>')
    assert re.search(r"registerTransition<GenBase>\(GenStates::A, GenStates::B, GenEvents::GO, this, "
                     r"&GenBase::moving, static_cast<GenBaseTransitionConditionCallbackPtr_t>\(&GenBase::ok\), false\);",
                     cpp)


def test_183_plain_transition(tool):
    # lobster-trace: HSMCPP.SWR_HSM_183
    _, cpp = tool.generate('<state id="A"><transition event="GO" target="B"/></state><state id="B"/>')
    assert "registerTransition(GenStates::A, GenStates::B, GenEvents::GO);" in cpp


@pytest.mark.parametrize("attrs,kind", [
    ('target="A"', "EXTERNAL"), ('', "EXTERNAL"), ('type="internal"', "INTERNAL"),
    ('target="A" type="internal"', "INTERNAL"), ('type="external"', "EXTERNAL"),
])
def test_183_self_transition_type(tool, attrs, kind):
    # lobster-trace: HSMCPP.SWR_HSM_183
    _, cpp = tool.generate(f'<state id="A"><transition event="GO" {attrs}/></state>')
    assert f"registerSelfTransition(GenStates::A, GenEvents::GO, hsmcpp::TransitionType::{kind}_TRANSITION);" in cpp


def _history(tool, attrs, inner=""):
    _, cpp = tool.generate(f'<state id="P"><history id="H" {attrs}>{inner}</history><state id="C"/></state>',
                           attrs='initial="P"')
    return next(l for l in cpp.splitlines() if "registerHistory" in l)


def test_184_deep_history(tool):
    # lobster-trace: HSMCPP.SWR_HSM_184
    assert "HistoryType::DEEP" in _history(tool, 'type="deep"')


def test_184_shallow_history(tool):
    # lobster-trace: HSMCPP.SWR_HSM_184
    assert "HistoryType::SHALLOW" in _history(tool, 'type="shallow"')


@pytest.mark.xfail(strict=True, reason="SWR_HSM_184: history without type attribute raises KeyError")
def test_184_history_without_type_is_shallow(tool):
    # lobster-trace: HSMCPP.SWR_HSM_184
    assert "HistoryType::SHALLOW" in _history(tool, "")


@pytest.mark.xfail(strict=True, reason="SWR_HSM_184: history default transition is skipped as event-less")
def test_184_history_default_target_and_callback(tool):
    # lobster-trace: HSMCPP.SWR_HSM_184
    line = _history(tool, 'type="deep"', '<transition target="C"><script>histCb</script></transition>')
    assert "HistoryType::DEEP, GenStates::C, &GenBase::histCb);" in line
    assert line.count("(") == line.count(")")


@pytest.mark.xfail(strict=True, reason="SWR_HSM_184: history default transition is skipped as event-less")
def test_184_history_default_target_without_callback(tool):
    # lobster-trace: HSMCPP.SWR_HSM_184
    line = _history(tool, 'type="shallow"', '<transition target="C"/>')
    assert "HistoryType::SHALLOW, GenStates::C);" in line


def test_185_state_callbacks_bound(tool):
    # lobster-trace: HSMCPP.SWR_HSM_185
    _, cpp = tool.generate('<state id="A"><invoke srcexpr="changed"/>'
                           '<onentry><script>entering</script><script>ignoredEntry</script></onentry>'
                           '<onexit><script>exiting</script><script>ignoredExit</script></onexit></state>')
    assert ("registerState<GenBase>(GenStates::A, this, static_cast<GenBaseStateChangedCallbackPtr_t>(&GenBase::changed), "
            "static_cast<GenBaseStateEnterCallbackPtr_t>(&GenBase::entering), "
            "static_cast<GenBaseStateExitCallbackPtr_t>(&GenBase::exiting));") in cpp
    assert "ignoredEntry" not in cpp and "ignoredExit" not in cpp


def test_185_state_without_callbacks_registered_plain(tool):
    # lobster-trace: HSMCPP.SWR_HSM_185
    _, cpp = tool.generate('<state id="A"/>')
    assert "registerState<GenBase>(GenStates::A);" in cpp


def test_186_entry_and_exit_actions(tool):
    # lobster-trace: HSMCPP.SWR_HSM_186
    _, cpp = tool.generate('<state id="A"><onentry><script>start_timer(T1, 1000, true)</script>'
                           '<script>restart_timer(T1)</script></onentry>'
                           '<onexit><script>stop_timer(T1)</script><script>transition(EV_X, 5)</script></onexit></state>')
    assert "registerStateAction(GenStates::A, hsmcpp::StateActionTrigger::ON_STATE_ENTRY, " \
           "hsmcpp::StateAction::START_TIMER, static_cast<hsmcpp::TimerID_t>(GenTimers::T1)" in cpp
    assert "ON_STATE_ENTRY, hsmcpp::StateAction::RESTART_TIMER" in cpp
    assert "ON_STATE_EXIT, hsmcpp::StateAction::STOP_TIMER" in cpp
    assert "ON_STATE_EXIT, hsmcpp::StateAction::TRANSITION, GenEvents::EV_X,  5" in cpp
    assert "1000" in cpp and "true" in cpp


def test_187_three_scopes_with_distinct_values(tool):
    # lobster-trace: HSMCPP.SWR_HSM_187
    hpp, _ = tool.generate('<state id="A"><onentry><script>start_timer(T1, 1, true)</script>'
                           '<script>start_timer(T2, 1, true)</script></onentry>'
                           '<transition event="E1" target="B"/><transition event="E2" target="A"/></state>'
                           '<state id="B"/>', cls="Mdl")
    for scope, names in (("MdlStates", ["A", "B"]), ("MdlEvents", ["E1", "E2", "ON_TIMER_T1", "ON_TIMER_T2"]),
                         ("MdlTimers", ["T1", "T2"])):
        body = re.search(rf"namespace {scope} \{{(.*?)\n\}}", hpp, re.S).group(1)
        items = dict(re.findall(r"constexpr hsmcpp::\w+ (\w+) = (\d+);", body))
        assert set(items) == set(names)
        assert len(set(items.values())) == len(items)


def _events(hpp):
    body = re.search(r"namespace GenEvents \{(.*?)\n\}", hpp, re.S).group(1)
    return set(re.findall(r"constexpr hsmcpp::EventID_t (\w+) =", body))


def test_187_entry_point_and_timer_events_defined(tool):
    # lobster-trace: HSMCPP.SWR_HSM_187
    hpp, _ = tool.generate('<state id="A"><initial><transition target="A1" event="EV_EP"/></initial>'
                           '<state id="A1"><transition event="ON_TIMER_X" target="A1"/></state></state>', attrs='initial="A"')
    assert {"EV_EP", "ON_TIMER_X"} <= _events(hpp)


@pytest.mark.xfail(strict=True, reason="SWR_HSM_187: events of transition() actions are not defined")
def test_187_action_event_defined(tool):
    # lobster-trace: HSMCPP.SWR_HSM_187
    hpp, cpp = tool.generate('<state id="A"><onentry><script>transition(EV_ACT, 1)</script></onentry></state>')
    assert "EV_ACT" in _events(hpp)


@pytest.mark.xfail(strict=True, reason="SWR_HSM_187: final state event is not defined")
def test_187_final_event_defined(tool):
    # lobster-trace: HSMCPP.SWR_HSM_187
    hpp, _ = tool.generate('<state id="A"/><final id="Done" event="FINISHED"/>')
    assert "FINISHED" in _events(hpp)


def test_188_timers_from_actions_and_events(tool):
    # lobster-trace: HSMCPP.SWR_HSM_188
    hpp, cpp = tool.generate('<state id="A"><onentry><script>start_timer(T_ACT, 10, true)</script></onentry>'
                             '<onexit><script>stop_timer(T_STOP)</script></onexit>'
                             '<transition event="ON_TIMER_T_EV" target="A"/></state>')
    for timer in ("T_ACT", "T_STOP", "T_EV"):
        assert f"constexpr hsmcpp::TimerID_t {timer} =" in hpp
        assert f"constexpr hsmcpp::EventID_t ON_TIMER_{timer} =" in hpp
        assert (f"registerTimer(static_cast<hsmcpp::TimerID_t>(GenTimers::{timer}), "
                f"GenEvents::ON_TIMER_{timer});") in cpp


def test_189_class_structure_and_initial_state(tool):
    # lobster-trace: HSMCPP.SWR_HSM_189
    hpp, cpp = tool.generate('<state id="A"/><state id="B"/>', attrs='initial="B"')
    assert "class GenBase: public hsmcpp::HierarchicalStateMachine" in hpp
    assert "bool initialize(const std::weak_ptr<hsmcpp::IHsmEventDispatcher>& dispatcher) override;" in hpp
    assert "hsmcpp::HierarchicalStateMachine(GenStates::B)" in cpp
    body = re.search(r"bool GenBase::initialize\(.*?\{(.*?)\n\}", cpp, re.S).group(1)
    assert body.index("configureHsm();") < body.index("hsmcpp::HierarchicalStateMachine::initialize(dispatcher)")
    for step in ("configureStates", "configureSubstates", "configureTransitions", "configureTimers", "configureActions"):
        assert f"{step}();" in cpp


def test_190_callback_declarations(tool):
    # lobster-trace: HSMCPP.SWR_HSM_190
    hpp, _ = tool.generate('<state id="A"><invoke srcexpr="onChanged"/>'
                           '<onentry><script>onEnter</script></onentry><onexit><script>onLeave</script></onexit>'
                           '<transition event="E" target="A" cond="isOk is true"><script>onMove</script></transition></state>')
    args = "const hsmcpp::VariantVector_t& args"
    assert f"virtual void onChanged({args}) = 0;" in hpp
    assert f"virtual bool onEnter({args}) = 0;" in hpp
    assert "virtual bool onLeave() = 0;" in hpp
    assert f"virtual void onMove({args}) = 0;" in hpp
    assert f"virtual bool isOk({args}) = 0;" in hpp


def test_190_one_declaration_per_distinct_name(tool):
    # lobster-trace: HSMCPP.SWR_HSM_190
    hpp, _ = tool.generate('<state id="A"><transition event="E1" target="B" cond="isOk is true"><script>mv</script></transition>'
                           '<transition event="E2" target="B" cond="isOk is false"><script>mv</script></transition></state>'
                           '<state id="B"/>')
    assert hpp.count("virtual bool isOk(") == 1
    assert hpp.count("virtual void mv(") == 1


def test_191_failed_transition_handler(tool):
    # lobster-trace: HSMCPP.SWR_HSM_191
    hpp, cpp = tool.generate('<state id="A"/>')
    assert "virtual void onTransitionFailed(" in hpp
    assert "registerFailedTransitionCallback<GenBase>(this, &GenBase::onTransitionFailed);" in cpp
    body = re.search(r"void GenBase::onTransitionFailed\(.*?\{(.*?)\n\}", cpp, re.S).group(1)
    assert all(line.strip().startswith(("(void)", "//")) or not line.strip() for line in body.splitlines())


def test_192_names_reported_in_diagnostics(tool):
    # lobster-trace: HSMCPP.SWR_HSM_192
    _, cpp = tool.generate('<state id="Alpha"><transition event="EV_GO" target="Beta"/></state><state id="Beta"/>')
    traced = cpp[cpp.index("#ifndef HSM_DISABLE_TRACES"):cpp.index("#else")]
    assert 'case GenStates::Alpha:' in cpp and 'stateName.assign("Alpha")' in cpp
    assert 'stateName.assign("Beta")' in cpp
    assert 'case GenEvents::EV_GO:' in cpp and 'eventName.assign("EV_GO")' in cpp
    assert "HSM_DISABLE_TRACES" in traced or "#ifndef HSM_DISABLE_TRACES" in cpp
