import contextlib
import io
import sys
import tempfile
from pathlib import Path

from ci_tests import plan, report, run_all, select, skipped, table_problems
from ci_tests_run import Targets, execute, expand, parse_targets
from ci_tests_table import CASES, EXTRA, OPTIONAL, SERIAL, SKIP, Case

LISTING = """\
all: phony
alpha_test: CXX_EXECUTABLE_LINKER__alpha_test_Release
sub\\beta_test.exe: CXX_EXECUTABLE_LINKER__beta_test_Release
assetc: CXX_EXECUTABLE_LINKER__assetc_Release
plugin_wind.so: CXX_MODULE_LIBRARY_LINKER__plugin_wind_Release
alpha_test.cpp.o: CXX_COMPILER__alpha_test_unscanned_Release
"""


def run_python(body, case=Case(), timeout=30):
    return execute("fixture", [sys.executable, "-c", body], case, timeout, Path.cwd()).problem


def execution_checks():
    yield "исправный тест проходит", run_python("print('PASS')") == ""
    yield "ненулевой код — провал", run_python("print('PASS'); raise SystemExit(3)") == "код возврата 3"
    yield "ноль без вердикта — провал", "PASS" in run_python("print('done')")
    golden = Case(want=("PASS", "0xaa"))
    yield "чужой эталон — провал", "0xaa" in run_python("print('PASS 0xbb')", golden)
    pinned = CASES["framework_golden_test"][0]
    yield "эталон ввода закреплён", "0x416969081dcf230d" in run_python("print('PASS 0x0')", pinned)
    yield "зависший тест — провал", "не завершился" in run_python("import time; time.sleep(30)", timeout=1)
    missing = execute("fixture", ["./no-such-binary"], Case(), 5, Path.cwd()).problem
    yield "несобранный бинарь — провал", missing.startswith("не запустился")
    flagged = Case(want=("on",), env=(("CI_TESTS_FLAG", "on"),))
    yield "окружение случая доходит", run_python("import os; print(os.environ['CI_TESTS_FLAG'])", flagged) == ""


def discovery_checks():
    build = Path("build")
    targets = parse_targets(LISTING, build)
    yield "цели читаются из ninja", targets.executables == {
        "alpha_test": build / "alpha_test", "beta_test": build / "sub/beta_test.exe", "assetc": build / "assetc"}
    yield "модули отделены от программ", targets.modules == {"plugin_wind": build / "plugin_wind.so"}
    yield "берутся только тесты", select(targets.executables) == ["alpha_test", "beta_test"]
    whole = expand("{mod:plugin_wind}|{exe:assetc}|{tmp}|{synthetic}", targets, "S", "T")
    yield "подстановки раскрыты", whole == f"{build / 'plugin_wind.so'}|{build / 'assetc'}|T|S"
    named = {*CASES, *EXTRA, *SERIAL, *SKIP} - set(OPTIONAL)
    yield "полная сборка без замечаний", table_problems(dict.fromkeys(named, "")) == []
    lost = dict.fromkeys(named - {"determinism_test"}, "")
    yield "пропавшая из сборки цель названа", table_problems(lost)[0].startswith("determinism_test:")
    whole = dict.fromkeys(named, "")
    yield "обязательная цель без сборки — провал", len(table_problems(whole, ("plugin_wasm_test",))) == 1
    yield "отсутствие необязательной цели названо", "plugin_wasm_test" in skipped(whole)
    yield "собранная необязательная цель не пропущена", "plugin_wasm_test" not in skipped({"plugin_wasm_test": ""})


def verdict_checks():
    with tempfile.TemporaryDirectory() as temp:
        absent = Targets({"alpha_test": Path(temp) / "alpha_test", "perf_test": Path(temp) / "perf_test"}, {})
        results = run_all(list(plan(absent, Path(temp) / "s", Path(temp))), 2, 5)
    yield "очередь не теряет ни общую, ни последовательную группу", [r.label for r in results] == ["alpha_test", "perf_test"]
    yield "провал делает вердикт красным", report(results, []) == 1
    yield "пустой обход — красный", report([], []) == 1
    good = execute("fixture", [sys.executable, "-c", "print('PASS')"], Case(), 30, Path.cwd())
    yield "исправный обход — зелёный", report([good], []) == 0


def selftest():
    with contextlib.redirect_stdout(io.StringIO()):
        checks = [*execution_checks(), *discovery_checks(), *verdict_checks()]
    broken = [name for name, passed in checks if not passed]
    for name in broken:
        print(f"ci-tests selftest: FAIL {name}")
    print(f"ci-tests selftest: {'FAIL' if broken else 'PASS'} — {len(checks) - len(broken)}/{len(checks)}")
    return 1 if broken else 0
