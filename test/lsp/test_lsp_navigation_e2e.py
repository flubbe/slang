"""
End-to-end LSP navigation tests against the slang executable.

Launch the actual ``lsp --server`` executable and validate
``textDocument/definition`` and ``textDocument/references`` responses,
including macro invocations.
"""

from __future__ import annotations

import os
import sys
from collections.abc import Iterator
from pathlib import Path

import pytest

_HERE = Path(__file__).parent.resolve()
sys.path.insert(0, str(_HERE))

import client  # LspClient.

_exe = os.environ.get("SLANG_EXE_PATH")
if _exe:
    client.set_exe_path(_exe)


@pytest.fixture
def lsp() -> Iterator[client.LspClient]:
    exe = client.get_exe_path()
    with client.LspClient.launch_server(Path(exe).absolute()) as server:
        assert server.wait_for_init(), f"Server failed to initialize using '{exe}'."
        server.send_notification(
            "workspace/didChangeConfiguration",
            {
                "settings": {
                    "slang": {
                        "searchPaths": [
                            str(_HERE.parents[1] / "lang"),
                            str(_HERE.parents[1] / "src" / "lang"),
                        ],
                    }
                }
            },
        )
        yield server


def _definition(lsp: client.LspClient, uri: str, line: int, character: int) -> dict:
    response = lsp.send_request(
        "textDocument/definition",
        {
            "textDocument": {"uri": uri},
            "position": {"line": line, "character": character},
        },
    )
    assert response.get("jsonrpc") == "2.0"
    assert "error" not in response
    result = response.get("result")
    assert isinstance(result, dict)
    return result


def test_goto_definition_macro_e2e(lsp: client.LspClient) -> None:
    source = (
        "import std;\n"
        "\n"
        "macro double! {\n"
        "    ($x: expr) => {\n"
        "        $x * 2;\n"
        "    };\n"
        "}\n"
        "\n"
        "fn main(args: str[]) -> i32 {\n"
        '    std::println(std::format!("value: {}", double!(21)));\n'
        "    return 0;\n"
        "}\n"
    )
    uri = "file:///e2e/definition_macro.sl"
    lsp.send_notification(
        "textDocument/didOpen",
        {"textDocument": {"uri": uri, "version": 1, "text": source}},
    )
    lsp.wait_for_diagnostics(timeout=2.0)

    lines = source.splitlines()

    # Go to definition of std::format! -> the declaration in std.sl.
    fmt_line = next(i for i, line in enumerate(lines) if "format!" in line)
    result = _definition(lsp, uri, fmt_line, lines[fmt_line].index("format!") + 3)
    assert result, f"expected a definition for std::format!, got {result!r}"
    loc = result[0] if isinstance(result, list) else result
    assert loc["uri"].endswith("std.sl")
    std_source = (_HERE.parents[1] / "src" / "lang" / "std.sl").read_text(
        encoding="utf-8"
    )
    target_line = std_source.splitlines()[loc["range"]["start"]["line"]]
    assert "macro format!" in target_line

    # Go to definition of the local macro double! -> its declaration.
    dbl_line = next(
        i
        for i, line in enumerate(lines)
        if "double!" in line and not line.strip().startswith("macro")
    )
    result = _definition(lsp, uri, dbl_line, lines[dbl_line].index("double!") + 3)
    assert result, f"expected a definition for double!, got {result!r}"
    loc = result[0] if isinstance(result, list) else result
    assert loc["uri"] == uri
    decl_line = next(
        i for i, line in enumerate(lines) if line.startswith("macro double!")
    )
    assert loc["range"]["start"]["line"] == decl_line
