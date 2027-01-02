"""Shared helpers for the scxml2gen test suite.

The tool is driven the way users drive it (``python3 scxml2gen.py ...`` as a
subprocess) and, where that is simpler, through its Python functions.
"""
import os
import subprocess
import sys
from pathlib import Path

import pytest

TOOL_DIR = Path(__file__).resolve().parent.parent
TOOL = TOOL_DIR / "scxml2gen.py"
TEMPLATE_HPP = TOOL_DIR / "template.hpp"
TEMPLATE_CPP = TOOL_DIR / "template.cpp"

sys.path.insert(0, str(TOOL_DIR))
import scxml2gen  # noqa: E402  (path set above)

NS = 'xmlns="http://www.w3.org/2005/07/scxml" version="1.0"'


def scxml_doc(body, attrs=""):
    """Wrap ``body`` into an scxml root element."""
    return f'<?xml version="1.0" encoding="UTF-8"?>\n<scxml {NS} {attrs}>\n{body}\n</scxml>\n'


class Result:
    """Outcome of one CLI invocation."""

    def __init__(self, proc, out_dir):
        self.returncode = proc.returncode
        self.stdout = proc.stdout
        self.stderr = proc.stderr
        self.output = proc.stdout + proc.stderr
        self.out_dir = out_dir

    def read(self, name):
        return (self.out_dir / name).read_text()


class Tool:
    """Runs scxml2gen.py as a subprocess inside a private temp directory."""

    def __init__(self, tmp_path):
        self.tmp = tmp_path
        self.out = tmp_path / "out"
        self.out.mkdir()

    def write(self, name, content):
        path = self.tmp / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content)
        return path

    def scxml(self, body, attrs="", name="model.scxml"):
        return self.write(name, scxml_doc(body, attrs))

    def run(self, *args, env=None):
        full_env = dict(os.environ)
        if env:
            full_env.update(env)
        proc = subprocess.run([sys.executable, str(TOOL), *map(str, args)],
                              capture_output=True, text=True, env=full_env, cwd=self.tmp)
        return Result(proc, self.out)

    def code(self, scxml, cls="Gen", *extra, env=None):
        """Code generation with the shipped templates into ``out/``."""
        return self.run("-code", "-s", scxml, "-c", cls, "-thpp", TEMPLATE_HPP,
                        "-tcpp", TEMPLATE_CPP, "-d", self.out, *extra, env=env)

    def diagram(self, scxml, *extra):
        return self.run("-plantuml", "-s", scxml, "-o", self.out / "d.puml", *extra)

    def generate(self, body, cls="Gen", attrs=""):
        """Generate code for ``body`` and return (hpp, cpp); fails the test on error."""
        res = self.code(self.scxml(body, attrs), cls)
        assert res.returncode == 0, res.output
        return res.read(f"{cls}Base.hpp"), res.read(f"{cls}Base.cpp")

    def puml(self, body, *extra):
        res = self.diagram(self.scxml(body), *extra)
        assert res.returncode == 0, res.output
        return (self.out / "d.puml").read_text()

    def tree(self):
        """Snapshot of every file written below the temp dir: {path: bytes}."""
        return {str(p): p.read_bytes() for p in sorted(self.tmp.rglob("*")) if p.is_file()}


@pytest.fixture
def tool(tmp_path):
    return Tool(tmp_path)
