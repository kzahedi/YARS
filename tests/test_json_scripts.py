#!/usr/bin/env python3
"""Tests of the scripts that rewrite configs and generate the schema.

Usage: python3 tests/test_json_scripts.py
       (the schema tests need the jsonschema package)
"""

import glob
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

try:
    from jsonschema import Draft7Validator
except ImportError:
    Draft7Validator = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def load_script(name):
    path = os.path.join(ROOT, "scripts", name + ".py")
    spec = importlib.util.spec_from_file_location(name.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


canonicalize = load_script("json-canonicalize").canonicalize


def simulator(value):
    return canonicalize({"yars": {"simulator": value}})["yars"]["simulator"]


class CanonicalSolver(unittest.TestCase):
    explicit = {"frequency": 200, "solver": {"iterations": 250}}

    def test_explicit_form_stays(self):
        self.assertEqual(simulator(self.explicit), self.explicit)

    def test_shorthand_becomes_explicit_in_its_place(self):
        result = simulator({"solver_iterations": 250, "frequency": 200})
        self.assertEqual(result, self.explicit)
        self.assertEqual(list(result), ["solver", "frequency"])

    def test_legacy_arrays_of_strings_become_explicit(self):
        legacy = [{"frequency": "200", "solver": [{"iterations": "250"}]}]
        self.assertEqual(simulator(legacy), self.explicit)

    def test_wrong_values_are_not_repaired(self):
        for value in (12.5, "many", True, None):
            with self.subTest(value=value):
                self.assertEqual(simulator({"solver": {"iterations": value}}),
                                 {"solver": {"iterations": value}})

    def test_both_forms_stay_for_yars_to_reject(self):
        both = {"solver": {"iterations": 250}, "solver_iterations": 10}
        self.assertEqual(simulator(both), both)
        included = {"$include": "simulator.json", **both}
        self.assertEqual(simulator(included), included)

    def test_shorthand_beside_an_include(self):
        self.assertEqual(
            simulator({"$include": "simulator.json", "solver_iterations": 5}),
            {"$include": "simulator.json", "solver": {"iterations": 5}})

    def test_other_elements_still_collapse(self):
        self.assertEqual(canonicalize({"object": {"name": "main body"}}),
                         {"object_name": "main body"})


class Corpus(unittest.TestCase):
    def test_configs_are_canonical_and_explicit(self):
        files = glob.glob(os.path.join(ROOT, "xml", "**", "*.json"),
                          recursive=True)
        self.assertTrue(files)
        for path in files:
            with self.subTest(path=os.path.relpath(path, ROOT)):
                with open(path) as handle:
                    document = json.load(handle)
                self.assertEqual(canonicalize(document), document)
                if "yars" in document:
                    self.assertIn("iterations",
                                  document["yars"]["simulator"]["solver"])


class Schema(unittest.TestCase):
    def test_generator_reproduces_the_schema(self):
        with tempfile.TemporaryDirectory() as folder:
            shutil.copytree(os.path.join(ROOT, "xml"),
                            os.path.join(folder, "xml"))
            for name in ("scripts", "schema"):
                os.mkdir(os.path.join(folder, name))
            script = shutil.copy(
                os.path.join(ROOT, "scripts", "json-schema-generate.py"),
                os.path.join(folder, "scripts"))
            subprocess.run([sys.executable, script], check=True,
                           stdout=subprocess.DEVNULL)
            name = os.path.join("schema", "yars-config.schema.json")
            with open(os.path.join(folder, name)) as generated, \
                    open(os.path.join(ROOT, name)) as committed:
                self.assertEqual(generated.read(), committed.read())

    @unittest.skipIf(Draft7Validator is None, "jsonschema package missing")
    def test_solver(self):
        with open(os.path.join(ROOT, "schema",
                               "yars-config.schema.json")) as handle:
            validator = Draft7Validator(json.load(handle))

        def valid(**values):
            return validator.is_valid({"yars": {
                "version": "0.8.41",
                "simulator": {"frequency": 200, **values}}})

        self.assertTrue(valid())
        for value in (1, 250, 10000):
            self.assertTrue(valid(solver={"iterations": value}), value)
            self.assertTrue(valid(solver_iterations=value), value)
        for value in (0, -1, 10001, 12.5, "many", True, None):
            self.assertFalse(valid(solver={"iterations": value}), value)
            self.assertFalse(valid(solver_iterations=value), value)
        self.assertFalse(valid(solver=250))
        self.assertFalse(valid(solver=[{"iterations": 250}, {"iterations": 10}]))
        self.assertFalse(valid(solver={"iteration": 250}))
        self.assertFalse(valid(solver={"iterations": 250},
                               solver_iterations=250))


if __name__ == "__main__":
    unittest.main()
