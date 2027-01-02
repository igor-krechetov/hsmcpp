"""Model validation and diagnostics: SWR_HSM_091, 171..179, 209."""
import pytest

from conftest import TEMPLATE_CPP, TEMPLATE_HPP, scxml_doc


def fails(tool, body, attrs="", needle=None):
    """Generate code for ``body`` and assert a reported error and no output."""
    res = tool.code(tool.scxml(body, attrs))
    assert res.returncode != 0, res.output
    assert "ERROR" in res.output
    assert "Traceback" not in res.output
    assert not list(tool.out.iterdir())
    if needle:
        assert needle in res.output
    return res


def test_91_error_in_included_file_blocks_all_output(tool):
    # lobster-trace: HSMCPP.SWR_HSM_091
    tool.write("sub.scxml", scxml_doc('<state id="bad-name"/>'))
    fails(tool, '<state id="Outer" src="sub.scxml"/>')


@pytest.mark.xfail(strict=True, reason="SWR_HSM_091: tool stops at the first violation instead of reporting every one")
def test_91_every_violation_reported(tool):
    # lobster-trace: HSMCPP.SWR_HSM_091
    res = fails(tool, '<state id="bad-one"/><state id="bad-two"/>')
    assert "bad-one" in res.output and "bad-two" in res.output


@pytest.mark.parametrize("ident", ["1abc", "a-b", "a b", "a.b"])
def test_171_invalid_state_identifier(tool, ident):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, f'<state id="{ident}"/>', needle=ident)


def test_171_invalid_event_name(tool):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, '<state id="A"><transition event="bad-event" target="A"/></state>', needle="bad-event")


def test_171_invalid_callback_name(tool):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, '<state id="A"><onentry><script>bad-cb</script></onentry></state>', needle="bad-cb")


@pytest.mark.parametrize("body", [
    '<state id="A"><initial><transition target="A1" event="bad-ev"/></initial><state id="A1"/></state>',
    '<state id="A"/><final id="Z" event="bad-ev"/>',
    '<state id="A"><onentry><script>transition(bad-ev, 1)</script></onentry></state>',
    '<state id="\u00e9tat"/>',
])
def test_171_other_invalid_names(tool, body):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, body)


def test_171_valid_identifiers_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_171
    tool.generate('<state id="_a1"><transition event="E_1" target="_a1"/></state>')


@pytest.mark.parametrize("body", [
    '<state id="class"/>',
    '<state id="A"><transition event="delete" target="A"/></state>',
    '<state id="A"><onentry><script>while</script></onentry></state>',
])
def test_171_keyword_rejected(tool, body):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, body)


def test_171_invalid_timer_name(tool):
    # lobster-trace: HSMCPP.SWR_HSM_171
    fails(tool, '<state id="A"><onentry><script>start_timer(bad-timer, 10, true)</script></onentry></state>')


@pytest.mark.parametrize("body,attrs", [
    ('<state id="A"><transition event="GO" target="Nowhere"/></state>', ""),
    ('<state id="A"><initial><transition target="Nowhere"/></initial><state id="A1"/></state>', ""),
    ('<state id="A"><history id="H" type="shallow"><transition target="Nowhere"/></history><state id="A1"/></state>', ""),
])
def test_172_undefined_target(tool, body, attrs):
    # lobster-trace: HSMCPP.SWR_HSM_172
    fails(tool, body, attrs, needle="Nowhere")


def test_172_defined_target_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_172
    tool.generate('<state id="A"><transition event="GO" target="B"/></state><state id="B"/>')


def test_173_duplicate_state_identifier(tool):
    # lobster-trace: HSMCPP.SWR_HSM_173
    fails(tool, '<state id="A"/><state id="B"><state id="A"/></state>', needle="A")


def test_173_duplicate_after_prefixing(tool):
    # lobster-trace: HSMCPP.SWR_HSM_173
    tool.write("sub.scxml", scxml_doc('<state id="X"/>'))
    fails(tool, '<state id="P" src="sub.scxml"/><state id="P__X"/>', needle="P__X")


def test_174_invalid_root_initial_attribute(tool):
    # lobster-trace: HSMCPP.SWR_HSM_174
    fails(tool, '<state id="A"/>', 'initial="Nope"', needle="Nope")


def test_174_invalid_state_initial_attribute(tool):
    # lobster-trace: HSMCPP.SWR_HSM_174
    fails(tool, '<state id="A" initial="Nope"><state id="A1"/></state>', needle="Nope")


def test_174_initial_names_grandchild(tool):
    # lobster-trace: HSMCPP.SWR_HSM_174
    fails(tool, '<state id="A" initial="A11"><state id="A1"><state id="A11"/></state></state>', needle="A11")


def test_174_initial_element_without_target(tool):
    # lobster-trace: HSMCPP.SWR_HSM_174
    fails(tool, '<state id="A"><initial><transition event="E"/></initial><state id="A1"/></state>')


def test_174_valid_initial_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_174
    tool.generate('<state id="A"/><state id="B"/>', attrs='initial="B"')


def test_175_root_default_initial_is_first_child(tool):
    # lobster-trace: HSMCPP.SWR_HSM_175
    _, cpp = tool.generate('<state id="First"/><state id="Second"/>')
    assert "HierarchicalStateMachine(GenStates::First)" in cpp


def test_175_composite_default_initial_is_first_child(tool):
    # lobster-trace: HSMCPP.SWR_HSM_175
    _, cpp = tool.generate('<state id="P"><state id="C1"/><state id="C2"/></state>', attrs='initial="P"')
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::C1)" in cpp
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::C2)" not in cpp


def test_175_final_state_is_never_the_default(tool):
    # lobster-trace: HSMCPP.SWR_HSM_175
    _, cpp = tool.generate('<state id="P"><final id="Fin"/><state id="C1"/></state>', attrs='initial="P"')
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::C1)" in cpp
    assert "registerFinalState<GenBase>(GenStates::Fin," in cpp


def test_175_parallel_has_no_single_default(tool):
    # lobster-trace: HSMCPP.SWR_HSM_175
    _, cpp = tool.generate('<parallel id="P"><state id="C1"/><state id="C2"/></parallel>', attrs='initial="P"')
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::C1)" in cpp
    assert "registerSubstateEntryPoint(GenStates::P, GenStates::C2)" in cpp


ARGS = "const hsmcpp::VariantVector_t& args"


def test_176_guard_and_transition_callback_share_one_bool_method(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, cpp = tool.generate('<state id="A"><transition event="E" target="A" cond="dup is true"><script>dup</script></transition></state>')
    assert hpp.count(f"dup({ARGS})") == 1
    assert f"virtual bool dup({ARGS}) = 0;" in hpp
    # the transition slot takes a void callback, so the bool method is wrapped
    assert "[this](const hsmcpp::VariantVector_t& args) { dup(args); }" in cpp
    assert "[this](const hsmcpp::VariantVector_t& args) { return dup(args); }" in cpp


def test_176_guard_and_entering_callback_declared_once(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, _ = tool.generate('<state id="A"><onentry><script>dup</script></onentry>'
                           '<transition event="E" target="A" cond="dup is true"/></state>')
    assert hpp.count("dup(") == 1


def test_176_void_roles_share_one_void_method(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, cpp = tool.generate('<state id="A"><invoke srcexpr="dup"/><transition event="E" target="A"><script>dup</script></transition></state>')
    assert f"virtual void dup({ARGS}) = 0;" in hpp and hpp.count("dup(") == 1
    assert "[this]" not in cpp


def test_176_exiting_and_entering_use_two_overloads(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, cpp = tool.generate('<state id="A"><onentry><script>dup</script></onentry><onexit><script>dup</script></onexit></state>')
    assert f"virtual bool dup({ARGS}) = 0;" in hpp
    assert "virtual bool dup() = 0;" in hpp
    assert "static_cast<GenBaseStateEnterCallbackPtr_t>(&GenBase::dup)" in cpp
    assert "static_cast<GenBaseStateExitCallbackPtr_t>(&GenBase::dup)" in cpp


def test_176_exiting_and_void_role_overloads(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, cpp = tool.generate('<state id="A"><onexit><script>dup</script></onexit>'
                             '<transition event="E" target="A"><script>dup</script></transition></state>')
    assert f"virtual void dup({ARGS}) = 0;" in hpp and "virtual bool dup() = 0;" in hpp
    assert "static_cast<GenBaseTransitionCallbackPtr_t>(&GenBase::dup)" in cpp


def test_176_history_callback_shared_with_guard(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, cpp = tool.generate('<state id="P"><history id="H" type="deep"><transition target="C"><script>dup</script></transition></history>'
                             '<state id="C"><transition event="E" target="C" cond="dup"/></state></state>', attrs='initial="P"')
    assert hpp.count(f"dup({ARGS})") == 1
    assert "{ dup(args); }" in next(l for l in cpp.splitlines() if "registerHistory" in l)


def test_176_same_role_reuse_is_accepted(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    hpp, _ = tool.generate('<state id="A"><onentry><script>cb</script></onentry>'
                           '<transition event="E" target="B"/></state>'
                           '<state id="B"><onentry><script>cb</script></onentry></state>')
    assert hpp.count("virtual bool cb(") == 1


def test_177_missing_src_file(tool):
    # lobster-trace: HSMCPP.SWR_HSM_177
    fails(tool, '<state id="A" src="missing.scxml"/>', needle="missing.scxml")


def test_177_missing_xinclude_file(tool):
    # lobster-trace: HSMCPP.SWR_HSM_177
    fails(tool, '<state id="A"><xi:include xmlns:xi="http://www.w3.org/2001/XInclude" href="missing.scxml"/></state>',
          needle="missing.scxml")


def test_177_xinclude_without_href(tool):
    # lobster-trace: HSMCPP.SWR_HSM_177
    fails(tool, '<state id="A"><xi:include xmlns:xi="http://www.w3.org/2001/XInclude"/></state>', needle="href")


def test_177_self_include(tool):
    # lobster-trace: HSMCPP.SWR_HSM_177
    tool.write("self.scxml", scxml_doc('<state id="A" src="self.scxml"/>'))
    res = tool.code(tool.tmp / "self.scxml")
    assert res.returncode != 0
    assert "Traceback" not in res.output
    assert "ERROR" in res.output


def test_177_indirect_include_cycle(tool):
    # lobster-trace: HSMCPP.SWR_HSM_177
    tool.write("a.scxml", scxml_doc('<state id="A" src="b.scxml"/>'))
    tool.write("b.scxml", scxml_doc('<state id="B" src="a.scxml"/>'))
    res = tool.code(tool.tmp / "a.scxml")
    assert res.returncode != 0
    assert "Traceback" not in res.output


def _template_run(tool, template_text):
    tpl = tool.write("t.tpl", template_text)
    return tool.run("-code", "-s", tool.scxml('<state id="A"/>'), "-c", "Gen", "-thpp", tpl, "-tcpp", TEMPLATE_CPP,
                    "-d", tool.out)


def test_178_unsupported_block_variable(tool):
    # lobster-trace: HSMCPP.SWR_HSM_178
    res = _template_run(tool, "~~~BLOCK:NO_SUCH_VARIABLE~~~\nx\n~~~BLOCK_END~~~\n")
    assert res.returncode != 0
    assert "ERROR" in res.output and "NO_SUCH_VARIABLE" in res.output


def test_178_block_end_without_start(tool):
    # lobster-trace: HSMCPP.SWR_HSM_178
    res = _template_run(tool, "text\n~~~BLOCK_END~~~\n")
    assert res.returncode != 0
    assert "ERROR" in res.output


def test_178_block_start_without_end(tool):
    # lobster-trace: HSMCPP.SWR_HSM_178
    res = _template_run(tool, "~~~BLOCK:ENUM_STATES_ITEM~~~\n@ENUM_STATES_ITEM@\n")
    assert res.returncode != 0
    assert "ERROR" in res.output


def test_178_unclosed_block_before_another_block(tool):
    # lobster-trace: HSMCPP.SWR_HSM_178
    res = _template_run(tool, "~~~BLOCK:ENUM_STATES_ITEM~~~\nx\n~~~BLOCK:ENUM_EVENTS_ITEM~~~\ny\n~~~BLOCK_END~~~\n")
    assert res.returncode != 0
    assert "ERROR" in res.output


def test_178_missing_template_file(tool):
    # lobster-trace: HSMCPP.SWR_HSM_178
    res = tool.run("-code", "-s", tool.scxml('<state id="A"/>'), "-c", "Gen", "-thpp", tool.tmp / "none.tpl",
                   "-tcpp", TEMPLATE_CPP, "-d", tool.out)
    assert res.returncode != 0
    assert "ERROR" in res.output and "none.tpl" in res.output
    assert "Traceback" not in res.output


def test_179_transition_without_event_warns(tool):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml('<state id="A"><transition target="A"/></state>'))
    assert res.returncode == 0
    assert "WARNING" in res.output
    assert (tool.out / "GenBase.cpp").exists()


def test_179_initial_transition_without_event_no_warning(tool):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml('<state id="P"><initial><transition target="C"/></initial><state id="C"/></state>',
                               'initial="P"'))
    assert res.returncode == 0
    assert "WARNING" not in res.output


def test_179_history_default_transition_no_warning(tool):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml('<state id="P"><history id="H"><transition target="C"/></history>'
                               '<state id="C"/></state>', 'initial="P"'))
    assert res.returncode == 0
    assert "WARNING" not in res.output


@pytest.mark.parametrize("hook", ["onentry", "onexit"])
def test_179_hook_without_script_warns(tool, hook):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml(f'<state id="A"><{hook}></{hook}></state>'))
    assert res.returncode == 0
    assert "WARNING" in res.output and hook in res.output


def test_179_invoke_without_srcexpr_warns(tool):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml('<state id="A"><invoke type="x"/></state>'))
    assert res.returncode == 0
    assert "WARNING" in res.output and "invoke" in res.output


@pytest.mark.parametrize("hook", ["onentry", "onexit"])
def test_179_extra_callback_script_warns(tool, hook):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml(f'<state id="A"><{hook}><script>first</script><script>second</script></{hook}></state>'))
    assert res.returncode == 0
    assert "WARNING" in res.output and "second" in res.output


def test_179_one_warning_per_extra_callback_script(tool):
    # lobster-trace: HSMCPP.SWR_HSM_179
    res = tool.code(tool.scxml('<state id="A"><onentry><script>one</script><script>two</script>'
                               '<script>start_timer(T, 1, true)</script><script>three</script></onentry></state>'))
    assert res.returncode == 0
    warned = [l for l in res.output.splitlines() if l.startswith("WARNING")]
    assert len(warned) == 2
    assert "<two>" in warned[0] and "<three>" in warned[1]
    assert "virtual bool one(" in res.read("GenBase.hpp")


@pytest.mark.parametrize("cond,expected", [("chk is true", "true"), ("chk is false", "false"), ("chk", "true")])
def test_209_guard_forms(tool, cond, expected):
    # lobster-trace: HSMCPP.SWR_HSM_209
    hpp, cpp = tool.generate(f'<state id="A"><transition event="E" target="A" cond="{cond}"/></state>')
    assert "virtual bool chk(const hsmcpp::VariantVector_t& args) = 0;" in hpp
    assert f"TransitionConditionCallbackPtr_t>(&GenBase::chk), {expected})" in cpp


@pytest.mark.parametrize("cond", ["a == b", "chk is maybe", "chk is true is false", "!chk", "chk is"])
def test_209_other_cond_values_rejected(tool, cond):
    # lobster-trace: HSMCPP.SWR_HSM_209
    fails(tool, f'<state id="A"><transition event="E" target="A" cond="{cond}"/></state>')


def test_176_shared_callbacks_compile(tool):
    # lobster-trace: HSMCPP.SWR_HSM_176
    import shutil
    import subprocess
    from conftest import TOOL_DIR
    gxx = shutil.which("g++")
    if gxx is None:
        pytest.skip("g++ not available")
    hpp, cpp = tool.generate(
        '<state id="A"><invoke srcexpr="s"/><onentry><script>s</script></onentry><onexit><script>s</script></onexit>'
        '<transition event="E" target="B" cond="s is true"><script>s</script></transition></state>'
        '<state id="B"><history id="H"><transition target="C"><script>s</script></transition></history>'
        '<state id="C"><onexit><script>t</script></onexit><transition event="F" target="C"><script>t</script></transition></state></state>',
        attrs='initial="A"')
    proc = subprocess.run([gxx, "-std=c++11", "-fsyntax-only", f"-I{TOOL_DIR.parent.parent / 'include'}", f"-I{tool.out}",
                           str(tool.out / "GenBase.cpp")], capture_output=True, text=True)
    assert proc.returncode == 0, proc.stderr
